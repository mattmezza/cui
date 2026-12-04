/* SPDX-License-Identifier: MIT */
#include "cui/cui.h"
#include "cui/cui_bridge.h"
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { PAGE_GAP = 8, SAVE_STATUS_WIDTH = 112, SAVE_ROW_GAP = 12 };

static const struct {
    cui_bridge_design_size size;
    const char *label;
} sizes[] = {{CUI_BRIDGE_SIZE_XS, "Size: xs"},
             {CUI_BRIDGE_SIZE_BASE, "Size: base"},
             {CUI_BRIDGE_SIZE_LG, "Size: lg"},
             {CUI_BRIDGE_SIZE_2XL, "Size: 2xl"}};

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node toolbar, size_button, form, email, alerts, apply, status, summary, digest,
        progress, frequency, format, plain_format, preview, save_row;
    size_t size_index;
    bool applied;
} preferences;

static void require(cui_bridge_status status) {
    if (status != CUI_BRIDGE_OK) {
        fprintf(stderr, "%s\n", cui_bridge_status_message(status));
        exit(EXIT_FAILURE);
    }
}

static cui_bridge_node child(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                             const char *key, const char *text) {
    cui_bridge_node node;
    require(cui_bridge_node_create(app, parent, kind, key, &node));
    if (text)
        require(cui_bridge_set_text(app, node, text));
    return node;
}

static cui_bridge_status apply_size(preferences *view) {
    const cui_bridge_design_size size = sizes[view->size_index].size;
    const cui_bridge_node nodes[] = {view->toolbar, view->form,     view->email,   view->alerts,
                                     view->apply,   view->status,   view->summary, view->progress,
                                     view->format,  view->frequency};
    for (size_t i = 0; i < sizeof nodes / sizeof *nodes; i++) {
        cui_bridge_status status = cui_bridge_set_design_size(view->app, nodes[i], size);
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    return cui_bridge_set_text(view->app, view->size_button, sizes[view->size_index].label);
}

static cui_bridge_status update_summary(preferences *view) {
    uint32_t digest;
    cui_bridge_status status = cui_bridge_get_checked(view->app, view->alerts, &digest);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_detail_text(view->app, view->digest, digest ? "Email" : "Off");
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_text(view->app, view->status, view->applied ? "Saved" : "Draft");
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_value(view->app, view->progress, view->applied ? 1 : .5);
    double reports;
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_get_value(view->app, view->frequency, &reports);
    cui_bridge_node format;
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_get_selected(view->app, view->format, &format);
    if (status == CUI_BRIDGE_OK) {
        char preview[256];
        snprintf(preview, sizeof preview,
                 "## Delivery preview\n\n%s\n\n**Reports per week**  %.0f\n\n**Format**  %s",
                 digest ? "A weekly digest will arrive at your workspace email address."
                        : "Weekly digest emails are turned off.",
                 reports, format.slot == view->plain_format.slot ? "Plain text" : "Rich text");
        status = cui_bridge_set_text(view->app, view->preview, preview);
    }
    return status;
}

static void style_save_progress(cui_bridge_app *app, cui_bridge_node progress) {
    cui_bridge_shadow_target_v1 target = {sizeof target, 1, CUI_BRIDGE_SHADOW_MAIN, 0};
    cui_bridge_shadow_target_info_v1 info;
    require(cui_bridge_shadow_target_query_v1(app, progress, sizeof target, &target, sizeof info,
                                              &info));
    if (!(info.flags & CUI_BRIDGE_SHADOW_SUPPORTED))
        return;
    cui_bridge_box_shadows_v1 shadow = {.struct_size = sizeof shadow,
                                        .schema_version = 1,
                                        .count = 1,
                                        .top_left = 4,
                                        .top_right = 4,
                                        .bottom_left = 4,
                                        .bottom_right = 4};
    require(cui_bridge_box_shadow_from_css_v1(0, 1, 4, 0, 0x07183350, CUI_BOX_SHADOW_INSET,
                                              sizeof shadow.layers[0], &shadow.layers[0]));
    require(cui_bridge_set_target_box_shadows_v1(app, progress, sizeof target, &target,
                                                 sizeof shadow, &shadow));
    target.role = CUI_BRIDGE_SHADOW_FILL;
    require(cui_bridge_box_shadow_from_css_v1(1, 0, 4, 0, 0x15294d80, CUI_BOX_SHADOW_DROP,
                                              sizeof shadow.layers[0], &shadow.layers[0]));
    require(cui_bridge_set_target_box_shadows_v1(app, progress, sizeof target, &target,
                                                 sizeof shadow, &shadow));
}

static void build_preferences(preferences *view) {
    cui_bridge_app *app = view->app;
    cui_bridge_node root = child(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    require(cui_bridge_set_gap(app, root, PAGE_GAP));
    cui_bridge_node heading = child(app, root, CUI_BRIDGE_ROW, "heading", NULL);
    require(cui_bridge_set_visual_size(app, heading, -1, 0));
    require(cui_bridge_set_gap(app, heading, 12));
    const cui_bridge_container_layout_v1 header_layout = {
        .struct_size = sizeof header_layout,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .align_y = CUI_BRIDGE_CONTAINER_ALIGN_CENTER_V1,
    };
    require(cui_bridge_set_container_layout_v1(app, heading, &header_layout));
    require(cui_bridge_set_text_defaults_v1(app, heading, 24, 0, 0));
    cui_bridge_node avatar = child(app, heading, CUI_BRIDGE_AVATAR, "account", "Alex Morgan");
    require(cui_bridge_set_design_size(app, avatar, CUI_BRIDGE_SIZE_BASE));
    require(cui_bridge_set_avatar_identity(app, avatar, 1, 0, 0));
    cui_bridge_node title =
        child(app, heading, CUI_BRIDGE_LABEL, "title", "Notification preferences");
    const cui_bridge_label_layout_v1 title_layout = {.struct_size = sizeof title_layout,
                                                     .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
                                                     .width = -1};
    require(cui_bridge_label_configure_layout_v1(app, title, &title_layout));
    view->toolbar = child(app, root, CUI_BRIDGE_TOOLBAR, "toolbar", "Display settings");
    (void)child(app, view->toolbar, CUI_BRIDGE_ITEM, "display", "Display");
    cui_bridge_node slot = child(app, view->toolbar, CUI_BRIDGE_ITEM, "size-command", NULL);
    view->size_button = child(app, slot, CUI_BRIDGE_BUTTON, "size", NULL);
    view->form = child(app, root, CUI_BRIDGE_FORM, "preferences", "Notification preferences");
    require(cui_bridge_set_visual_size(app, view->form, -1, 0));
    const cui_bridge_form_layout_v1 form_layout = {.struct_size = sizeof form_layout,
                                                   .schema_version = CUI_BRIDGE_FORM_LAYOUT_V1,
                                                   .label_width = 152,
                                                   .inline_min_width = 440};
    require(cui_bridge_form_configure_layout_v1(app, view->form, &form_layout));
    cui_bridge_node row = child(app, view->form, CUI_BRIDGE_ITEM, "email-row", "Email address");
    require(cui_bridge_set_detail_text(app, row, "Workspace notifications arrive here."));
    view->email = child(app, row, CUI_BRIDGE_INPUT, "email", "alex@example.org");
    const cui_bridge_input_layout_v1 input_layout = {.struct_size = sizeof input_layout,
                                                     .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1,
                                                     .width = -1};
    require(cui_bridge_input_configure_layout_v1(app, view->email, &input_layout));
    require(cui_bridge_input_set_placeholder_v1(app, view->email, "name@example.org"));
    row = child(app, view->form, CUI_BRIDGE_ITEM, "digest-row", "Weekly digest");
    view->alerts = child(app, row, CUI_BRIDGE_SWITCH, "digest", "Send by email");
    require(cui_bridge_set_checked(app, view->alerts, 1));
    row = child(app, view->form, CUI_BRIDGE_ITEM, "frequency-row", "Reports per week");
    view->frequency = child(app, row, CUI_BRIDGE_NUMBER_INPUT, "frequency", "Reports per week");
    require(cui_bridge_set_range(app, view->frequency, 1, 7, 1));
    require(cui_bridge_set_value(app, view->frequency, 3));
    require(cui_bridge_set_visual_size(app, view->frequency, -1, 0));
    row = child(app, view->form, CUI_BRIDGE_ITEM, "format-row", "Digest format");
    view->format = child(app, row, CUI_BRIDGE_SELECT, "digest-format", "Digest format");
    const cui_bridge_node rich =
        child(app, view->format, CUI_BRIDGE_ITEM, "rich-text", "Rich text");
    view->plain_format = child(app, view->format, CUI_BRIDGE_ITEM, "plain-text", "Plain text");
    require(cui_bridge_set_selected(app, view->format, rich));
    view->summary = child(app, root, CUI_BRIDGE_DESCRIPTION_LIST, "delivery", NULL);
    view->digest = child(app, view->summary, CUI_BRIDGE_ITEM, "digest-summary", "Digest");
    view->preview = child(app, root, CUI_BRIDGE_TEXT_VIEW, "delivery-preview", NULL);
    require(cui_bridge_set_visual_size(app, view->preview, -1, -1));
    view->apply = child(app, root, CUI_BRIDGE_BUTTON, "apply", "Apply preferences");
    const cui_bridge_node state = child(app, root, CUI_BRIDGE_ROW, "save-state", NULL);
    view->save_row = state;
    require(cui_bridge_set_visual_size(app, state, -1, 0));
    require(cui_bridge_set_gap(app, state, SAVE_ROW_GAP));
    cui_bridge_node badge = child(app, state, CUI_BRIDGE_COLUMN, "status-lane", NULL);
    require(cui_bridge_set_visual_size(app, badge, SAVE_STATUS_WIDTH, 0));
    view->status = child(app, badge, CUI_BRIDGE_TAG, "status", NULL);
    view->progress = child(app, state, CUI_BRIDGE_PROGRESS, "progress", NULL);
    require(cui_bridge_set_visual_size(app, view->progress, -1, 0));
    style_save_progress(app, view->progress);
    require(update_summary(view));
    require(apply_size(view));
}

static cui_bridge_status after_frame(void *user) {
    preferences *view = user;
    cui_bridge_event_ex event;
    char text[4097];
    uint32_t required;
    cui_bridge_status status;
    while ((status = cui_bridge_poll_event_ex(view->app, &event, text, sizeof text, &required)) ==
           CUI_BRIDGE_OK) {
        if (event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == view->size_button.slot) {
            view->size_index = (view->size_index + 1) % (sizeof sizes / sizeof *sizes);
            status = apply_size(view);
        } else if (event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == view->apply.slot) {
            view->applied = true;
            status = update_summary(view);
        } else if (event.type == CUI_BRIDGE_EVENT_CHANGE &&
                   (event.node.slot == view->email.slot || event.node.slot == view->alerts.slot ||
                    event.node.slot == view->frequency.slot ||
                    event.node.slot == view->format.slot)) {
            view->applied = false;
            status = update_summary(view);
        }
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
}

static void click(preferences *view, cui_bridge_node node) {
    cui_bridge_rect box;
    require(cui_bridge_node_bounds(view->app, node, &box));
    float x = box.x + box.width / 2, y = box.y + box.height / 2;
    require(cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_DOWN, x, y));
    require(cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_UP, x, y));
    require(cui_bridge_step(view->app, .016f));
    require(after_frame(view));
}

int main(int argc, char **argv) {
    const char *font = NULL;
    bool narrow = false;
    if (argc == 3 && !strcmp(argv[1], "--native"))
        font = argv[2];
    else if (argc == 2 && !strcmp(argv[1], "--narrow"))
        narrow = true;
    else if (argc != 1) {
        fprintf(stderr, "Usage: %s [--narrow | --native FONT_PATH]\n", argv[0]);
        return EXIT_FAILURE;
    }
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend =
                                            font ? CUI_BRIDGE_BACKEND_SDL : CUI_BRIDGE_BACKEND_NONE,
                                        .title_utf8 = "Notification preferences",
                                        .font_path_utf8 = font,
                                        .width = narrow ? 380 : 560,
                                        .height = 700};
    cui_bridge_status status;
    preferences view = {.app = cui_bridge_create(&options, &status), .size_index = 1};
    require(status);
    build_preferences(&view);
    if (font)
        status = cui_bridge_run(view.app, after_frame, &view);
    else {
        require(cui_bridge_step(view.app, .016f));
        click(&view, view.email);
        require(cui_bridge_queue_key(view.app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_END, 0, 0));
        require(cui_bridge_queue_text(view.app, ".uk"));
        require(cui_bridge_step(view.app, .016f));
        require(after_frame(&view));
        click(&view, view.size_button);
        require(cui_bridge_step(view.app, .016f));
        click(&view, view.frequency);
        require(cui_bridge_queue_key(view.app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_UP_ARROW, 0, 0));
        require(cui_bridge_step(view.app, .016f));
        require(after_frame(&view));
        click(&view, view.format);
        click(&view, view.plain_format);
        cui_bridge_rect form, field, progress, frequency, preview, apply, save_row;
        require(cui_bridge_node_bounds(view.app, view.form, &form));
        require(cui_bridge_node_bounds(view.app, view.email, &field));
        require(cui_bridge_node_bounds(view.app, view.progress, &progress));
        require(cui_bridge_node_bounds(view.app, view.frequency, &frequency));
        require(cui_bridge_node_bounds(view.app, view.preview, &preview));
        require(cui_bridge_node_bounds(view.app, view.apply, &apply));
        require(cui_bridge_node_bounds(view.app, view.save_row, &save_row));
        click(&view, view.apply);
        char email[64], label[16], preview_text[256];
        uint32_t required;
        double completion, reports;
        require(cui_bridge_get_text(view.app, view.email, email, sizeof email, &required));
        require(cui_bridge_get_text(view.app, view.status, label, sizeof label, &required));
        require(cui_bridge_get_text(view.app, view.preview, preview_text, sizeof preview_text,
                                    &required));
        require(cui_bridge_get_value(view.app, view.progress, &completion));
        require(cui_bridge_get_value(view.app, view.frequency, &reports));
        if (reports != 4 || preview.height < 80 ||
            fabsf(preview.y + preview.height + PAGE_GAP - apply.y) > .01f ||
            fabsf(save_row.y + save_row.height - (options.height - 16)) > .01f ||
            frequency.x <= field.x || frequency.x + frequency.width >= field.x + field.width ||
            field.height != 40 || progress.height != 10 || !view.applied ||
            progress.x != form.x + SAVE_STATUS_WIDTH + SAVE_ROW_GAP ||
            progress.width != form.width - SAVE_STATUS_WIDTH - SAVE_ROW_GAP ||
            (narrow ? field.x != form.x || field.width != form.width
                    : field.x <= form.x || field.width >= form.width) ||
            strcmp(email, "alex@example.org.uk") || strcmp(label, "Saved") ||
            !strstr(preview_text, "Plain text") || completion != 1)
            status = CUI_BRIDGE_INVALID_STATE;
    }
    cui_bridge_destroy(view.app);
    if (status != CUI_BRIDGE_CLOSED)
        require(status);
    return EXIT_SUCCESS;
}
