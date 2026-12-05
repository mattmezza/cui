/* SPDX-License-Identifier: MIT */
#define CUI_BRIDGE_BUILD 1
#include "../../src/bridge/cui_bridge.c"
#include <assert.h>

static cui_bridge_node add(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                           const char *key) {
    cui_bridge_node node;
    const cui_bridge_status status = cui_bridge_node_create(app, parent, kind, key, &node);
    if (status != CUI_BRIDGE_OK)
        fprintf(stderr, "Could not create %s: %s\n", key, cui_bridge_status_message(status));
    assert(status == CUI_BRIDGE_OK);
    return node;
}

static cui_bridge_rect bounds(cui_bridge_app *app, cui_bridge_node node) {
    cui_bridge_rect result;
    cui_bridge_status status = cui_bridge_node_bounds(app, node, &result);
    if (status != CUI_BRIDGE_OK)
        fprintf(stderr, "Bounds for node %u at width %.2f: %s\n", node.slot, app->width,
                cui_bridge_status_message(status));
    assert(status == CUI_BRIDGE_OK);
    return result;
}

static void step_width(cui_bridge_app *app, float width) {
    app->width = width;
    const cui_bridge_status status = cui_bridge_step(app, .016f);
    if (status != CUI_BRIDGE_OK) {
        cui_diagnostic diagnostic;
        fprintf(stderr, "Step at width %.2f: %s (Core %d)\n", width,
                cui_bridge_status_message(status), cui_last_error(app->ui));
        if (cui_first_diagnostic(app->ui, &diagnostic))
            fprintf(stderr, "Core operation %s, detail %d, ID %llu, frame %llu\n",
                    diagnostic.operation, diagnostic.detail, (unsigned long long)diagnostic.id,
                    (unsigned long long)diagnostic.frame_sequence);
    }
    assert(status == CUI_BRIDGE_OK);
}

static void empty(cui_bridge_app *app) {
    cui_bridge_event_ex event;
    char text[128];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_EMPTY);
}

static void workspace(bool root_is_group) {
    cui_bridge_status status;
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 644,
                                        .height = 440,
                                        .max_nodes = 64};
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root");
    cui_bridge_node group = root_is_group ? root : add(app, root, CUI_BRIDGE_ROW, "Workspace");
    cui_bridge_node nav = add(app, group, CUI_BRIDGE_COLUMN, "Navigation");
    cui_bridge_node home = add(app, nav, CUI_BRIDGE_BUTTON, "Home");
    assert(cui_bridge_set_text(app, home, "Home") == CUI_BRIDGE_OK);
    cui_bridge_node content = add(app, group, CUI_BRIDGE_COLUMN, "Content");
    cui_bridge_node edit = add(app, content, CUI_BRIDGE_COLUMN, "Editor");
    cui_bridge_node notes = add(app, edit, CUI_BRIDGE_TEXTAREA, "Notes");
    cui_bridge_node meta = add(app, content, CUI_BRIDGE_COLUMN, "Metadata");
    cui_bridge_node label = add(app, meta, CUI_BRIDGE_LABEL, "Hint");
    assert(cui_bridge_set_text(app, label, "Draft") == CUI_BRIDGE_OK);

    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .width = -1,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
                                                  .min_rows = 1,
                                                  .max_rows = 12};
    assert(cui_bridge_textarea_configure_layout_v1(app, notes, &layout) == CUI_BRIDGE_OK);
    char draft[101];
    memset(draft, 'W', sizeof draft - 1);
    draft[sizeof draft - 1] = '\0';
    assert(cui_bridge_set_text(app, notes, draft) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, group, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, content, 8) == CUI_BRIDGE_OK);
    cui_bridge_responsive_pane_v1 panes[] = {
        {.pane = content, .minimum = 260, .grow = 1},
        {.pane = nav, .minimum = 180},
    };
    const cui_bridge_responsive_pane_v1 inner[] = {
        {.pane = edit, .minimum = 160, .grow = 2},
        {.pane = meta, .minimum = 124, .grow = 1},
    };
    assert(cui_bridge_set_responsive_panes_v1(app, group, panes, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_responsive_panes_v1(app, content, inner, 2) == CUI_BRIDGE_OK);
    panes[1].minimum = 1000; /* The active policy owns a copy. */
    const cui_bridge_responsive_pane_v1 duplicate[] = {panes[0], panes[0]};
    assert(cui_bridge_set_responsive_panes_v1(app, group, duplicate, 2) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_responsive_panes_v1(app, group, inner, 2) == CUI_BRIDGE_INVALID_STATE);
    cui_bridge_responsive_pane_v1 invalid = {.pane = nav, .minimum = NAN};
    assert(cui_bridge_set_responsive_panes_v1(app, group, &invalid, 1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_responsive_panes_v1(app, group, panes, 33) == CUI_BRIDGE_CAPACITY);
    assert(cui_bridge_node_create(app, group, CUI_BRIDGE_BUTTON, "wrong", &home) ==
           CUI_BRIDGE_INVALID_STATE);

    /* The padded root has 612px. The inner row gets 420px and divides its
       extra 128px in the ratio 2:1. The editor uses that width immediately. */
    step_width(app, 644);
    cui_bridge_rect n = bounds(app, nav), c = bounds(app, content);
    assert(n.width == 180 && c.width == 420 && c.x == n.x + n.width + 12 && c.y == n.y);
    assert(fabsf(bounds(app, edit).width - (160 + 256.f / 3)) < .02f);
    assert(fabsf(bounds(app, meta).width - (124 + 128.f / 3)) < .02f);
    float initial = bounds(app, notes).height;
    assert(fabsf(bounds(app, notes).width - bounds(app, edit).width) < .02f);

    const cui_id field = app->nodes[notes.slot].id;
    cui_focus(app->ui, field);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_END, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, "!") == CUI_BRIDGE_OK);
    step_width(app, 484);
    n = bounds(app, nav);
    c = bounds(app, content);
    assert(n.width == 180 && c.width == 260 && c.y == n.y);
    assert(bounds(app, edit).width == 260 && bounds(app, meta).y > bounds(app, edit).y);
    assert(cui_focused(app->ui) == field);
    cui_bridge_event_ex event;
    char current[104];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, current, sizeof current, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == notes.slot);
    assert(strlen(current) == sizeof draft && strchr(current, '!'));
    assert(cui_bridge_get_text(app, notes, current, sizeof current, &needed) == CUI_BRIDGE_OK);
    assert(strlen(current) == sizeof draft && strchr(current, '!'));
    empty(app);

    step_width(app, 483);
    n = bounds(app, nav);
    c = bounds(app, content);
    assert(n.width == 451 && c.width == 451 && c.x == n.x && c.y > n.y);
    assert(bounds(app, edit).y == bounds(app, meta).y && cui_focused(app->ui) == field);
    step_width(app, 332);
    assert(bounds(app, edit).width > 0 && bounds(app, notes).height > initial);
    step_width(app, 644);
    assert(bounds(app, notes).height == initial && cui_focused(app->ui) == field);
    empty(app);

    assert(cui_bridge_node_remove(app, nav) == CUI_BRIDGE_OK);
    cui_bridge_node replacement = add(app, group, CUI_BRIDGE_COLUMN, "Replacement");
    assert(nav.slot == replacement.slot && nav.generation != replacement.generation);
    label = add(app, replacement, CUI_BRIDGE_LABEL, "Replacement label");
    assert(cui_bridge_set_text(app, label, "New navigation") == CUI_BRIDGE_OK);
    step_width(app, 644);
    /* The new pane uses its default grow weight. It cannot inherit the old
       generation's fixed width. */
    assert(bounds(app, replacement).width == 170 && bounds(app, content).width == 430);
    assert(cui_bridge_set_responsive_panes_v1(app, group, panes + 1, 1) == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_set_responsive_panes_v1(app, group, NULL, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, group, CUI_BRIDGE_LABEL, "Legacy", &label) == CUI_BRIDGE_OK);
    step_width(app, 644);
    empty(app);
    cui_bridge_destroy(app);
}

static void panes_fit_current_content(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 480,
                                        .height = 540,
                                        .max_nodes = 24};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root");
    const cui_bridge_node group = add(app, root, CUI_BRIDGE_ROW, "Workspace");
    const cui_bridge_node nav = add(app, group, CUI_BRIDGE_COLUMN, "Navigation");
    const cui_bridge_node account = add(app, nav, CUI_BRIDGE_BUTTON, "Account");
    const cui_bridge_node content = add(app, group, CUI_BRIDGE_COLUMN, "Content");
    const cui_bridge_node heading = add(app, content, CUI_BRIDGE_LABEL, "Heading");
    assert(cui_bridge_set_text(app, heading, "Workspace settings") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, account, "Account") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, account, CUI_BRIDGE_SIZE_INHERIT) == CUI_BRIDGE_OK);
    const cui_bridge_container_layout_v1 padding = {
        .struct_size = sizeof padding,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_left = 7,
        .padding_right = 11,
    };
    assert(cui_bridge_set_container_layout_v1(app, nav, &padding) == CUI_BRIDGE_OK);
    const float gap = 12, page_minimum = 224;
    assert(cui_bridge_set_gap(app, group, gap) == CUI_BRIDGE_OK);
    cui_bridge_responsive_pane_v2 panes[] = {
        {.pane = nav, .minimum = 112, .flags = CUI_BRIDGE_RESPONSIVE_FIT_CONTENT_V2},
        {.pane = content, .minimum = page_minimum, .grow = 1},
    };
    assert(cui_bridge_set_responsive_panes_v2(app, group, panes, 2) == CUI_BRIDGE_OK);
    panes[0].minimum = 900;
    panes[0].flags |= 2;
    assert(cui_bridge_set_responsive_panes_v2(app, group, panes, 2) == CUI_BRIDGE_INVALID_ARGUMENT);

    step_width(app, options.width);
    assert(bounds(app, nav).width == 112 && bounds(app, content).y == bounds(app, nav).y);
    empty(app);
    assert(cui_bridge_set_text(app, account, "Account settings and workspace permissions") ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(bounds(app, nav).width == bounds(app, group).width);
    assert(bounds(app, content).y > bounds(app, nav).y);
    empty(app);

    step_width(app, 1200);
    const float preferred = bounds(app, nav).width;
    assert(preferred > 112 && preferred == bounds(app, account).width + 18);
    const float breakpoint = 2 * BRIDGE_ROOT_PADDING + preferred + gap + page_minimum;
    step_width(app, breakpoint);
    assert(bounds(app, content).width == page_minimum);
    assert(bounds(app, content).y == bounds(app, nav).y);
    step_width(app, breakpoint - 1);
    assert(bounds(app, content).width == bounds(app, nav).width);
    assert(bounds(app, content).y > bounds(app, nav).y);
    empty(app);

    step_width(app, breakpoint);
    const cui_id action = app->nodes[account.slot].id;
    cui_focus(app->ui, action);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text_defaults_v1(app, group, 28, 0, 0) == CUI_BRIDGE_OK);
    step_width(app, breakpoint);
    assert(bounds(app, content).y > bounds(app, nav).y);
    assert(cui_focused(app->ui) == action);
    cui_bridge_event_ex event;
    char payload[128];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == account.slot);
    empty(app);

    step_width(app, 1200);
    assert(bounds(app, nav).width > preferred && bounds(app, content).y == bounds(app, nav).y);
    const cui_bridge_node extra = add(app, nav, CUI_BRIDGE_COLUMN, "Flexible group");
    assert(cui_bridge_set_visual_size(app, extra, -1, 24) == CUI_BRIDGE_OK);
    step_width(app, 1200);
    assert(bounds(app, content).y > bounds(app, nav).y);
    assert(bounds(app, extra).width > 0);
    assert(cui_bridge_node_remove(app, extra) == CUI_BRIDGE_OK);
    step_width(app, 1200);
    assert(bounds(app, content).y == bounds(app, nav).y);
    empty(app);
    cui_bridge_destroy(app);
}

static void capacity_and_empty_pane(void) {
    cui_bridge_status status;
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 232,
                                        .height = 300,
                                        .max_nodes = 64};
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "root");
    assert(cui_bridge_set_gap(app, root, 0) == CUI_BRIDGE_OK);
    cui_bridge_node fixed = add(app, root, CUI_BRIDGE_COLUMN, "fixed");
    const cui_bridge_node label = add(app, fixed, CUI_BRIDGE_LABEL, "fixed-title");
    assert(cui_bridge_set_text(app, label, "Settings") == CUI_BRIDGE_OK);
    const cui_bridge_node tip = add(app, root, CUI_BRIDGE_TOOLTIP, "hint");
    cui_bridge_node remaining = add(app, root, CUI_BRIDGE_COLUMN, "remaining");
    cui_bridge_node button = add(app, remaining, CUI_BRIDGE_BUTTON, "action");
    assert(cui_bridge_set_text(app, button, "Open") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, tip, "Open settings") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_anchor(app, tip, button) == CUI_BRIDGE_OK);
    const cui_bridge_responsive_pane_v1 hint = {.pane = fixed, .minimum = 200};
    assert(cui_bridge_set_responsive_panes_v1(app, root, &hint, 1) == CUI_BRIDGE_OK);
    const cui_bridge_responsive_pane_v1 floating_hint = {.pane = tip, .minimum = 40};
    assert(cui_bridge_set_responsive_panes_v1(app, root, &floating_hint, 1) ==
           CUI_BRIDGE_INVALID_STATE);
    step_width(app, 233);
    assert(bounds(app, remaining).width == 1);
    step_width(app, 232);
    assert(cui_bounds(app->ui, app->nodes[button.slot].id).w == 0);
    step_width(app, 231);
    assert(bounds(app, remaining).width == 199 && bounds(app, button).width > 0);
    empty(app);
    cui_focus(app->ui, app->nodes[button.slot].id);
    step_width(app, 231);
    assert(cui_bounds(app->ui, app->nodes[tip.slot].id).w > 0);
    assert(bounds(app, remaining).width == 199 && bounds(app, remaining).y > bounds(app, fixed).y);
    cui_bridge_event_ex event;
    char text[32];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == tip.slot && event.checked);
    empty(app);

    for (unsigned i = 2; i < CUI_BRIDGE_RESPONSIVE_MAX_PANES_V1; ++i) {
        char key[16];
        snprintf(key, sizeof key, "pane-%u", i);
        (void)add(app, root, CUI_BRIDGE_COLUMN, key);
    }
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_COLUMN, "extra", &remaining) ==
           CUI_BRIDGE_CAPACITY);
    (void)add(app, root, CUI_BRIDGE_DIALOG, "preferences");
    assert(cui_bridge_set_responsive_panes_v1(app, root, &hint, 1) == CUI_BRIDGE_OK);
    step_width(app, 231);
    assert(cui_bridge_set_responsive_panes_v1(app, root, NULL, 0) == CUI_BRIDGE_OK);
    (void)add(app, root, CUI_BRIDGE_COLUMN, "extra");
    assert(cui_bridge_set_responsive_panes_v1(app, root, &hint, 1) == CUI_BRIDGE_CAPACITY);
    cui_bridge_destroy(app);
}

static void reading_text_view_changes_format(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 400,
                                        .height = 240,
                                        .max_nodes = 16};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Reading");
    cui_bridge_node view = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Document");
    const char source[] = "**h\xc3\xa9llo** &amp;";
    assert(cui_bridge_set_text(app, view, source) == CUI_BRIDGE_OK);
    step_width(app, 400);
    const cui_id id = bridge_node(app, view)->id;
    cui_focus(app->ui, id);
    assert(cui_bridge_text_view_select(app, view, 6, 0) == CUI_BRIDGE_OK);
    step_width(app, 400);
    char copied[32];
    uint32_t needed;
    assert(cui_bridge_text_view_copy_selection(app, view, copied, sizeof copied, &needed) ==
           CUI_BRIDGE_OK);
    assert(!strcmp(copied, "h\xc3\xa9llo"));

    assert(!cui_get_redraw_schedule(app->ui).immediate);
    assert(cui_bridge_set_text_view_format(app, view, CUI_TEXT_VIEW_PLAIN) == CUI_BRIDGE_OK);
    const cui_text_view_state *state = &bridge_node(app, view)->text_view->state;
    assert(!strcmp(cui_text_view_rendered_text(state).data, source));
    assert(state->anchor == 8 && state->cursor == 2);
    assert(cui_get_redraw_schedule(app->ui).immediate);
    step_width(app, 352);
    assert(cui_focused(app->ui) == id && state->glyph_count > 0);
    assert(cui_bridge_text_view_copy_selection(app, view, copied, sizeof copied, &needed) ==
           CUI_BRIDGE_OK);
    assert(!strcmp(copied, "h\xc3\xa9llo"));

    assert(cui_bridge_set_text_view_format(app, view, CUI_TEXT_VIEW_PLAIN + 1u) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_text_view_format(app, view, CUI_TEXT_VIEW_PLAIN) == CUI_BRIDGE_OK);
    assert(state->anchor == 8 && state->cursor == 2);
    assert(cui_bridge_set_text_view_format(app, view, CUI_TEXT_VIEW_HTML) == CUI_BRIDGE_OK);
    assert(state->anchor == state->cursor);
    const size_t entity_offset = sizeof "**h\xc3\xa9llo** " - 1;
    assert(cui_bridge_text_view_select(app, view, entity_offset, entity_offset + 1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_text_view_copy_selection(app, view, copied, sizeof copied, &needed) ==
           CUI_BRIDGE_OK);
    assert(!strcmp(copied, "&"));
    assert(cui_bridge_set_text_view_format(app, view, CUI_TEXT_VIEW_MARKDOWN) == CUI_BRIDGE_OK);
    assert(state->anchor == state->cursor &&
           (state->workspace.spans[0].flags & CUI_TEXT_VIEW_BOLD));
    assert(cui_bridge_get_text(app, view, copied, sizeof copied, &needed) == CUI_BRIDGE_OK);
    assert(!strcmp(copied, source));
    step_width(app, 400);
    assert(cui_focused(app->ui) == id);
    empty(app);
    cui_bridge_destroy(app);
}

static void reading_text_view_code_family(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 400,
                                        .height = 240};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Reading");
    const cui_bridge_node view = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Document");
    assert(cui_bridge_text_view_set_code_family_v1(app, root, 19) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_text_view_set_code_family_v1(app, view, 19) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, view, "Run `sample` now.") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, view, -1, 100) == CUI_BRIDGE_OK);
    const cui_frame_v2_options frame = {
        .size = sizeof frame,
        .support = {.size = sizeof(cui_draw_v2_support),
                    .abi_version = CUI_DRAW_ABI_V2,
                    .background_output = CUI_BACKGROUND_OUTPUT_SRGBA8_CENTER_V1,
                    .max_commands = 512}};
    for (unsigned i = 0; i < 3; ++i) {
        if (i) {
            const uint32_t requested = i == 1 ? UINT32_MAX : 0;
            for (unsigned settle = 0; settle < 3 && cui_get_redraw_schedule(app->ui).immediate;
                 ++settle)
                step_width(app, app->width);
            assert(!cui_get_redraw_schedule(app->ui).immediate);
            assert(cui_bridge_text_view_set_code_family_v1(app, view, requested) == CUI_BRIDGE_OK);
            assert(cui_get_redraw_schedule(app->ui).immediate);
            app->width -= 48;
        }
        cui_draw_list_v2 draw;
        assert(cui_bridge_step_draw_v2(app, .016f, &frame, &draw) == CUI_BRIDGE_OK);
        assert(bounds(app, view).width == app->width - 32);
        uint32_t family = i == 0 ? 19 : i == 1 ? UINT32_MAX : 0;
        unsigned code_runs = 0;
        for (size_t j = 0; j < draw.count; ++j) {
            if (draw.commands[j].kind != CUI_DRAW_TEXT)
                continue;
            const cui_draw_command *command = &draw.commands[j].payload.legacy;
            if (command->text.length == 6 && !memcmp(command->text.data, "sample", 6)) {
                assert(command->text_style.monospace && command->text_style.family == family);
                ++code_runs;
            }
        }
        assert(code_runs == 1);
        empty(app);
    }
    assert(cui_bridge_node_remove(app, view) == CUI_BRIDGE_OK);
    assert(cui_bridge_text_view_set_code_family_v1(app, view, 19) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void reading_text_view_reflow_policy(bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 560,
                                        .height = 360};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Reading");
    const cui_bridge_node pane = nested ? add(app, root, CUI_BRIDGE_COLUMN, "Reading pane") : root;
    const cui_bridge_node view = add(app, pane, CUI_BRIDGE_TEXT_VIEW, "Report");
    const cui_bridge_node_record *record = bridge_node(app, view);
    if (nested)
        assert(cui_bridge_set_visual_size(app, pane, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_text_view_set_reflow_policy_v1(
               app, root, CUI_BRIDGE_TEXT_VIEW_REFLOW_KEEP_LINE_V1) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_text_view_set_reflow_policy_v1(
               app, view, CUI_BRIDGE_TEXT_VIEW_REFLOW_DEFAULT_V1) == CUI_BRIDGE_OK);
    assert(!record->text_view);
    assert(cui_bridge_text_view_set_reflow_policy_v1(app, view, UINT32_MAX) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(!record->text_view);
    char markdown[2600] = "Release report\n\n";
    for (unsigned section = 0; section < 12; ++section)
        strcat(markdown, "The project changed access settings this week. The report explains "
                         "the impact on owners and lists the remaining review tasks.\n\n");
    assert(cui_bridge_set_text(app, view, markdown) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, view, -1, 144) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const cui_bridge_rect wide = bounds(app, view);
    const cui_text_view_state *state = &record->text_view->state;
    const cui_text_view_scroll_anchor_v1 *anchor = &record->text_view->scroll_anchor;
    assert(cui_bridge_text_view_select(app, view, 0, 7) == CUI_BRIDGE_OK);
    cui_focus(app->ui, record->id);
    assert(cui_bridge_queue_scroll(app, wide.x + 24, wide.y + 24, 0, -7) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const float before = state->scroll.y;
    assert(before > 0 && before < state->height - state->viewport.h);
    empty(app);

    const struct {
        uint32_t policy;
        float height;
        bool keep_line;
    } cases[] = {
        {CUI_BRIDGE_TEXT_VIEW_REFLOW_DEFAULT_V1, 144, false},
        {CUI_BRIDGE_TEXT_VIEW_REFLOW_KEEP_LINE_V1, 144, true},
        {CUI_BRIDGE_TEXT_VIEW_REFLOW_KEEP_OFFSET_V1, -1, false},
        {CUI_BRIDGE_TEXT_VIEW_REFLOW_DEFAULT_V1, -1, true},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        cui_focus(app->ui, record->id);
        assert(cui_bridge_set_visual_size(app, view, -1, cases[i].height) == CUI_BRIDGE_OK);
        for (unsigned settle = 0; settle < 3 && cui_get_redraw_schedule(app->ui).immediate;
             ++settle)
            step_width(app, options.width);
        assert(!cui_get_redraw_schedule(app->ui).immediate);
        assert(cui_bridge_text_view_set_reflow_policy_v1(app, view, cases[i].policy) ==
               CUI_BRIDGE_OK);
        assert(cui_get_redraw_schedule(app->ui).immediate == (i > 0));
        assert(cui_bridge_text_view_set_reflow_policy_v1(app, view, UINT32_MAX) ==
               CUI_BRIDGE_INVALID_ARGUMENT);
        step_width(app, options.width);
        assert(!cui_get_redraw_schedule(app->ui).immediate);
        assert(cui_bridge_text_view_set_reflow_policy_v1(app, view, cases[i].policy) ==
               CUI_BRIDGE_OK);
        assert(!cui_get_redraw_schedule(app->ui).immediate && state->scroll.y == before);

        const float prior_height = state->height;
        step_width(app, 260);
        assert(bounds(app, view).width == 228 && state->height > prior_height);
        assert(state->viewport.h == (cases[i].height > 0 ? cases[i].height : options.height - 32));
        assert(cui_focused(app->ui) == record->id && state->anchor == 0 && state->cursor == 7);
        assert(anchor->valid == cases[i].keep_line);
        if (cases[i].keep_line) {
            assert(state->scroll.y > before);
            const cui_text_view_glyph *line = NULL;
            for (size_t j = 0; j < state->glyph_count; ++j) {
                const cui_text_view_glyph *glyph = &state->workspace.glyphs[j];
                if (glyph->text.begin <= anchor->rendered_byte &&
                    glyph->text.end > anchor->rendered_byte) {
                    line = glyph;
                    break;
                }
            }
            assert(line && line->line_top - state->scroll.y == -anchor->line_offset);
        } else
            assert(state->scroll.y == before);
        const float narrow_offset = state->scroll.y;
        const size_t reading_byte = anchor->rendered_byte;
        step_width(app, 28);
        cui_bridge_rect omitted;
        assert(cui_bridge_node_bounds(app, view, &omitted) == CUI_BRIDGE_INVALID_STATE);
        assert(!cui_core_previous_pointer_region(app->ui, record->id));
        assert(state->scroll.y == narrow_offset && state->anchor == 0 && state->cursor == 7);
        step_width(app, options.width);
        assert(bounds(app, view).width == wide.width && state->scroll.y == before &&
               state->height == prior_height && state->anchor == 0 && state->cursor == 7);
        if (cases[i].keep_line)
            assert(anchor->valid && anchor->rendered_byte == reading_byte);
        empty(app);
    }
    assert(cui_bridge_node_remove(app, view) == CUI_BRIDGE_OK);
    assert(cui_bridge_text_view_set_reflow_policy_v1(
               app, view, CUI_BRIDGE_TEXT_VIEW_REFLOW_KEEP_LINE_V1) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void reading_workspace(void) {
    cui_bridge_status status;
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 652,
                                        .height = 400,
                                        .max_nodes = 32};
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Workspace");
    cui_bridge_node nav = add(app, root, CUI_BRIDGE_COLUMN, "Navigation");
    cui_bridge_node link = add(app, nav, CUI_BRIDGE_BUTTON, "Account");
    assert(cui_bridge_set_text(app, link, "Account") == CUI_BRIDGE_OK);
    cui_bridge_node page = add(app, root, CUI_BRIDGE_COLUMN, "Reading pane");
    cui_bridge_node reading = add(app, page, CUI_BRIDGE_COLUMN, "Reading typography");
    cui_bridge_node view = add(app, reading, CUI_BRIDGE_TEXT_VIEW, "Document");
    assert(cui_bridge_set_gap(app, root, 12) == CUI_BRIDGE_OK);
    const cui_bridge_responsive_pane_v1 panes[] = {
        {.pane = nav, .minimum = 150},
        {.pane = page, .minimum = 270, .grow = 1},
    };
    assert(cui_bridge_set_responsive_panes_v1(app, root, panes, 2) == CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 18,
        .line_height = 26,
    };
    assert(cui_bridge_set_text_defaults_v2(app, reading, &type) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, view,
                               "Workspace notes make it easy to continue a project. "
                               "Keep the document beside the navigation when there is "
                               "room and stack it underneath on smaller screens. "
                               "The same document remains mounted during resize.") ==
           CUI_BRIDGE_OK);

    step_width(app, 652);
    assert(bounds(app, view).width == 360);
    assert(cui_bridge_set_visual_size(app, root, -1, 0) == CUI_BRIDGE_INVALID_STATE);
    /* The responsive owner still allocates a width for its direct pane. */
    assert(cui_bridge_set_visual_size(app, page, 200, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, reading, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, view, -1, 120) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, view, -2, 120) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_visual_size(app, view, -1, -2) == CUI_BRIDGE_INVALID_ARGUMENT);
    step_width(app, 652);
    const cui_text_view_state *state = &app->nodes[view.slot].text_view->state;
    const float wide_height = state->height;
    assert(bounds(app, view).width == 458 && bounds(app, view).height == 120);
    assert(bounds(app, page).width == 458 && bounds(app, reading).width == 458);
    assert(state->viewport.w == 458);
    assert(state->glyph_count > 0 && state->workspace.glyphs[0].line_height == 26);
    assert(cui_bridge_text_view_select(app, view, 0, 9) == CUI_BRIDGE_OK);
    cui_id document = app->nodes[view.slot].id;
    cui_focus(app->ui, document);

    step_width(app, 464);
    assert(bounds(app, view).width == 270 && bounds(app, page).y == bounds(app, nav).y);
    assert(bounds(app, reading).width == 270);
    const float side_height = state->height;
    assert(side_height > wide_height && state->viewport.w == 270);

    step_width(app, 252);
    assert(bounds(app, view).width == 220 && bounds(app, page).y > bounds(app, nav).y);
    assert(bounds(app, reading).width == 220);
    assert(state->height > side_height && state->viewport.w == 220);
    assert(cui_focused(app->ui) == document);
    char copied[16];
    uint32_t needed;
    assert(cui_bridge_text_view_copy_selection(app, view, copied, sizeof copied, &needed) ==
           CUI_BRIDGE_OK);
    assert(needed == sizeof "Workspace" && !strcmp(copied, "Workspace"));
    empty(app);

    step_width(app, 652);
    assert(bounds(app, view).width == 458 && state->height == wide_height);
    assert(cui_bridge_set_visual_size(app, reading, 210, 152) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, reading, -2, 152) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_visual_size(app, reading, NAN, 152) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_visual_size(app, reading, 210, 4097) == CUI_BRIDGE_INVALID_ARGUMENT);
    step_width(app, 252);
    assert(bounds(app, reading).width == 210 && bounds(app, reading).height == 152);
    assert(bounds(app, view).width == 210 && state->viewport.w == 210);
    assert(cui_focused(app->ui) == document);
    empty(app);

    assert(cui_bridge_set_visual_size(app, reading, 0, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, view, 0, 0) == CUI_BRIDGE_OK);
    step_width(app, 652);
    assert(bounds(app, view).width == 360 && bounds(app, view).height == 200);
    assert(bounds(app, reading).width == 360 && bounds(app, reading).height == 200);
    cui_bridge_destroy(app);
}

static void reading_reflows_beside_fixed_pane(bool nested, bool direct) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 680,
                                        .height = 400,
                                        .max_nodes = 24};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root =
        add(app, (cui_bridge_node){0}, nested ? CUI_BRIDGE_COLUMN : CUI_BRIDGE_ROW, "Root");
    const cui_bridge_node row = nested ? add(app, root, CUI_BRIDGE_ROW, "Reading row") : root;
    if (nested)
        assert(cui_bridge_set_visual_size(app, row, -1, 0) == CUI_BRIDGE_OK);
    const cui_bridge_container_layout_v1 gutters = {
        .struct_size = sizeof gutters,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_left = 11.5f,
        .padding_right = 15.25f,
    };
    assert(cui_bridge_set_container_layout_v1(app, row, &gutters) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 13.75f) == CUI_BRIDGE_OK);
    const cui_bridge_node reading = direct ? row : add(app, row, CUI_BRIDGE_COLUMN, "Reading pane");
    const cui_bridge_node view = add(app, reading, CUI_BRIDGE_TEXT_VIEW, "Guide");
    const cui_bridge_node details = add(app, row, CUI_BRIDGE_COLUMN, "Details pane");
    if (!direct)
        assert(cui_bridge_set_visual_size(app, reading, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, view, -1, 140) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, details, 180, 100) == CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 typography = {
        .struct_size = sizeof typography,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 18,
        .line_height = 26,
    };
    assert(cui_bridge_set_text_defaults_v2(app, reading, &typography) == CUI_BRIDGE_OK);
    assert(
        cui_bridge_set_text(app, view,
                            "**Workspace** notes fit beside the details pane. A change in the "
                            "details width rewraps the current document even when its reading "
                            "pane was submitted first.\n\n"
                            "Resize the window to see the same document pack to its new width.") ==
        CUI_BRIDGE_OK);
    const float root_padding = nested ? 32 : 0;
    step_width(app, options.width);
    const cui_text_view_state *state = &bridge_node(app, view)->text_view->state;
    const float wide_width = options.width - root_padding - 26 - 13 - 180;
    assert(bounds(app, view).width == wide_width && state->viewport.w == wide_width);
    assert(state->width > wide_width - 16 && state->width <= wide_width);
    assert(state->workspace.glyphs[0].flags & CUI_TEXT_VIEW_BOLD);
    assert(state->workspace.glyphs[0].line_height == 26);
    float wide_height = state->height;
    assert(cui_bridge_text_view_select(app, view, 0, 9) == CUI_BRIDGE_OK);
    cui_id view_id = bridge_node(app, view)->id;
    cui_focus(app->ui, view_id);

    /* Change the later sibling with no host resize and step exactly once. */
    assert(cui_bridge_set_visual_size(app, details, 400, 100) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const float narrow_width = wide_width - 220;
    cui_bridge_rect narrow = bounds(app, view);
    assert(narrow.width == narrow_width && state->viewport.w == narrow_width);
    assert(state->width > narrow_width - 16 && state->width <= narrow_width);
    assert(bounds(app, details).x == narrow.x + narrow.width + 13);
    assert(state->height > wide_height && cui_focused(app->ui) == view_id);
    empty(app);

    step_width(app, root_padding + 26 + 13 + 400);
    assert(cui_bridge_node_bounds(app, view, &narrow) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_focused(app->ui) != view_id);
    assert(cui_bridge_set_visual_size(app, details, 180, 100) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(bounds(app, view).width == wide_width && state->height == wide_height);
    char copied[16];
    uint32_t needed;
    assert(cui_bridge_text_view_copy_selection(app, view, copied, sizeof copied, &needed) ==
           CUI_BRIDGE_OK);
    assert(needed == sizeof "Workspace" && !strcmp(copied, "Workspace"));
    empty(app);
    cui_bridge_destroy(app);
}

static void reading_reflows_beside_fixed_document(bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 850,
                                        .height = 440,
                                        .max_nodes = 24};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node row = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Compare revisions");
    const cui_bridge_node draft = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Draft");
    const cui_bridge_node lane = nested ? add(app, row, CUI_BRIDGE_COLUMN, "Reference lane") : row;
    const cui_bridge_node reference = add(app, lane, CUI_BRIDGE_TEXT_VIEW, "Published");
    assert(cui_bridge_set_visual_size(app, draft, -1, 160) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 10) == CUI_BRIDGE_OK);
    if (nested) {
        const cui_bridge_container_layout_v1 insets = {.struct_size = sizeof insets,
                                                       .schema_version =
                                                           CUI_BRIDGE_CONTAINER_LAYOUT_V1,
                                                       .padding_left = 7,
                                                       .padding_right = 9};
        assert(cui_bridge_set_container_layout_v1(app, lane, &insets) == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_set_text(
               app, draft,
               "Release notes and a proposed update for our workspace. Review all of the draft "
               "changes alongside the published notes before sharing the new document.") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, reference, "Published release notes.") == CUI_BRIDGE_OK);
    const float padding = nested ? 16 : 0;
    const float reserved = 32 + 10 + padding;
    const cui_bridge_node sibling = nested ? lane : reference;
    step_width(app, options.width);
    const cui_bridge_node_record *draft_node = bridge_node(app, draft);
    const cui_text_view_state *state = &draft_node->text_view->state;
    const cui_bridge_rect wide = bounds(app, draft);
    assert(wide.width == options.width - reserved - 360 && state->viewport.w == wide.width);
    assert(bounds(app, sibling).x == wide.x + wide.width + 10);
    assert(bounds(app, reference).width == 360);
    const float wide_height = state->height;

    assert(cui_bridge_set_visual_size(app, reference, 270, 180) == CUI_BRIDGE_OK);
    step_width(app, reserved + 270 + 140);
    const cui_bridge_rect narrow = bounds(app, draft);
    assert(narrow.width == 140 && state->viewport.w == 140 && state->height > wide_height);
    assert(bounds(app, sibling).x == narrow.x + 140 + 10);
    assert(bounds(app, reference).width == 270);

    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, narrow.x + 1, narrow.y + 12) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, narrow.x + 54, narrow.y + 12) ==
           CUI_BRIDGE_OK);
    step_width(app, reserved + 270 + 140);
    assert(state->selecting && state->dragged && state->anchor != state->cursor);
    assert(cui_focused(app->ui) == draft_node->id);
    const size_t anchor = state->anchor, cursor = state->cursor;
    cui_bridge_event_ex event;
    char copied[128];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, copied, sizeof copied, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == draft.slot);
    empty(app);

    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, narrow.x + 110, narrow.y + 12) ==
           CUI_BRIDGE_OK);
    step_width(app, reserved + 270);
    cui_bridge_rect omitted;
    assert(cui_bridge_node_bounds(app, draft, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(state->glyph_count == 0 && state->viewport.w == 0 && !state->selecting &&
           !state->dragged);
    assert(state->anchor == anchor && state->cursor == cursor &&
           cui_focused(app->ui) != draft_node->id);
    assert(bounds(app, reference).width == 270);
    empty(app);

    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, narrow.x + 110, narrow.y + 12) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, reference, 0, 0) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(bounds(app, draft).width == wide.width && state->height == wide_height);
    assert(bounds(app, reference).width == 360 && state->anchor == anchor &&
           state->cursor == cursor);
    empty(app);
    cui_bridge_destroy(app);
}

static void reading_reflows_in_shared_row(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 744,
                                        .height = 440,
                                        .max_nodes = 24};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root");
    const cui_bridge_node row = add(app, root, CUI_BRIDGE_ROW, "Compare documents");
    const cui_bridge_node draft = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Draft");
    const cui_bridge_node toolbar = add(app, row, CUI_BRIDGE_COLUMN, "Toolbar");
    const cui_bridge_node published_pane = add(app, row, CUI_BRIDGE_COLUMN, "Published pane");
    const cui_bridge_node published = add(app, published_pane, CUI_BRIDGE_TEXT_VIEW, "Published");
    assert(cui_bridge_set_visual_size(app, row, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, draft, -1, 170) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, toolbar, 84, 40) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, published_pane, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, published, -1, 190) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 10.75f) == CUI_BRIDGE_OK);
    const cui_bridge_container_layout_v1 insets = {.struct_size = sizeof insets,
                                                   .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
                                                   .padding_left = 7,
                                                   .padding_right = 9};
    assert(cui_bridge_set_container_layout_v1(app, published_pane, &insets) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(
               app, draft,
               "**Workspace** draft. Scroll through the growing document to inspect the next "
               "revision before publishing. Keep selected text while both panes resize in real "
               "time.") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(
               app, published,
               "Current release notes. The complete account and team activity report is "
               "available in the workspace. The toolbar stays between the two reading panes "
               "when compared side by side.") == CUI_BRIDGE_OK);

    const float deductions = 32 + 84 + 2 * 10;
    const float wide_share = (options.width - deductions) / 2;
    step_width(app, options.width);
    const cui_text_view_state *first = &bridge_node(app, draft)->text_view->state;
    const cui_text_view_state *second = &bridge_node(app, published)->text_view->state;
    assert(bounds(app, draft).width == wide_share && first->viewport.w == wide_share);
    assert(bounds(app, published_pane).width == wide_share);
    assert(bounds(app, published).width == wide_share - 16 &&
           second->viewport.w == wide_share - 16);
    const float first_height = first->height, second_height = second->height;
    assert(cui_bridge_text_view_select(app, draft, 0, 9) == CUI_BRIDGE_OK);
    cui_id draft_id = bridge_node(app, draft)->id;
    cui_focus(app->ui, draft_id);

    const float window_width = 480;
    const float narrow_share = (window_width - deductions) / 2;
    step_width(app, window_width);
    cui_bridge_rect left = bounds(app, draft), middle = bounds(app, toolbar);
    cui_bridge_rect right = bounds(app, published_pane);
    assert(left.width == narrow_share && first->viewport.w == narrow_share);
    assert(middle.x == left.x + left.width + 10 && middle.width == 84);
    assert(right.x == middle.x + middle.width + 10 && right.width == narrow_share);
    assert(bounds(app, published).width == narrow_share - 16 &&
           second->viewport.w == narrow_share - 16);
    assert(first->height > first_height && second->height > second_height);
    assert(cui_focused(app->ui) == draft_id);
    empty(app);

    step_width(app, deductions);
    assert(cui_bridge_node_bounds(app, draft, &left) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_bounds(app, published, &right) == CUI_BRIDGE_INVALID_STATE);
    assert(bounds(app, toolbar).width == 84);
    step_width(app, options.width);
    assert(bounds(app, draft).width == wide_share && first->height == first_height);
    assert(bounds(app, published).width == wide_share - 16 && second->height == second_height);
    char copied[16];
    uint32_t needed;
    assert(cui_bridge_text_view_copy_selection(app, draft, copied, sizeof copied, &needed) ==
           CUI_BRIDGE_OK);
    assert(needed == sizeof "Workspace" && !strcmp(copied, "Workspace"));
    empty(app);
    cui_bridge_destroy(app);
}

typedef enum {
    PLAIN_LABEL,
    ALIGNED_LABEL,
    GRADIENT_LABEL,
} fitted_label_style;

static void reading_reflows_beside_intrinsic_labels(bool nested, fitted_label_style style) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 610,
                                        .height = 440,
                                        .max_nodes = 24};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Reader");
    const cui_bridge_node document = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Draft");
    const cui_bridge_node sidebar =
        nested ? add(app, root, CUI_BRIDGE_COLUMN, "Document details") : root;
    const cui_bridge_node status_label = add(app, sidebar, CUI_BRIDGE_LABEL, "Index state");
    const cui_bridge_node sibling = nested ? sidebar : status_label;
    cui_bridge_text_defaults_v2 type = {.struct_size = sizeof type,
                                        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                                                  CUI_BRIDGE_TEXT_DEFAULT_WEIGHT,
                                        .font_size = 17.5f,
                                        .weight = CUI_BRIDGE_FONT_WEIGHT_BOLD};
    assert(cui_bridge_set_text_defaults_v2(app, sidebar, &type) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 12) == CUI_BRIDGE_OK);
    if (nested) {
        const cui_bridge_container_layout_v1 insets = {.struct_size = sizeof insets,
                                                       .schema_version =
                                                           CUI_BRIDGE_CONTAINER_LAYOUT_V1,
                                                       .padding_left = 8,
                                                       .padding_right = 12};
        assert(cui_bridge_set_container_layout_v1(app, sidebar, &insets) == CUI_BRIDGE_OK);
        const cui_bridge_node revision = add(app, sidebar, CUI_BRIDGE_ROW, "Revision");
        assert(cui_bridge_set_gap(app, revision, 6.25f) == CUI_BRIDGE_OK);
        const cui_bridge_node version = add(app, revision, CUI_BRIDGE_LABEL, "Version");
        const cui_bridge_node number = add(app, revision, CUI_BRIDGE_LABEL, "Number");
        assert(cui_bridge_set_text(app, version, "Version") == CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, number, "2") == CUI_BRIDGE_OK);
    }
    if (style != PLAIN_LABEL) {
        const cui_bridge_label_layout_v1 fit = {
            .struct_size = sizeof fit,
            .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
            .alignment = CUI_BRIDGE_LABEL_ALIGN_RIGHT_V1,
            .flags = style == ALIGNED_LABEL ? CUI_BRIDGE_LABEL_NO_WRAP_V1 : 0,
        };
        assert(cui_bridge_label_configure_layout_v1(app, status_label, &fit) == CUI_BRIDGE_OK);
    }
    if (style == GRADIENT_LABEL) {
        const cui_bridge_text_gradient_v1 gradient = {
            .struct_size = sizeof gradient,
            .schema_version = CUI_BRIDGE_TEXT_GRADIENT_V1,
            .anchor = CUI_BRIDGE_TEXT_GRADIENT_LINE_V1,
            .x1 = 1,
            .stop_count = 2,
            .stops = {{0, 0x2457c5ff}, {1, 0x9a2d9bff}},
        };
        assert(cui_bridge_label_set_text_gradient_v1(app, status_label, &gradient) ==
               CUI_BRIDGE_OK);
    }
    assert(cui_bridge_set_visual_size(app, document, -1, 170) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, status_label, "Ready") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document,
                               "**Workspace** notes describe the publish checklist. Check that "
                               "the organization name and new settings appear correctly in the "
                               "export, then share the revised guide with the whole team and "
                               "record the release number.") == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const cui_text_view_state *state = &bridge_node(app, document)->text_view->state;
    const float initial_width = options.width - 32 - 12 - bounds(app, sibling).width;
    assert(fabsf(state->viewport.w - initial_width) < .02f);
    const float initial_height = state->height;
    assert(cui_bridge_text_view_select(app, document, 0, 9) == CUI_BRIDGE_OK);
    const cui_id document_id = bridge_node(app, document)->id;
    cui_focus(app->ui, document_id);

    type.font_size = 23.5f;
    assert(cui_bridge_set_text_defaults_v2(app, sidebar, &type) == CUI_BRIDGE_OK);
    const char *status_text = style == PLAIN_LABEL ? "Updating search index"
                                                   : "Index\r\nUpdating search index\xe2\x80\xa8"
                                                     "Queued";
    assert(cui_bridge_set_text(app, status_label, status_text) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const cui_bridge_rect current = bounds(app, document), adjacent = bounds(app, sibling);
    const float current_width = options.width - 32 - 12 - adjacent.width;
    assert(current_width < initial_width && fabsf(current.width - current_width) < .02f);
    assert(fabsf(adjacent.x - current.x - current.width - 12) < .02f);
    assert(fabsf(state->viewport.w - current_width) < .02f);
    assert(state->height > initial_height && cui_focused(app->ui) == document_id);
    empty(app);

    const float before_resize = state->height;
    step_width(app, 470);
    assert(fabsf(bounds(app, document).width - (current_width - 140)) < .02f);
    assert(state->height > before_resize && cui_focused(app->ui) == document_id);
    empty(app);

    const cui_bridge_label_layout_v1 fixed = {
        .struct_size = sizeof fixed, .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1, .width = 122};
    assert(cui_bridge_label_configure_layout_v1(app, status_label, &fixed) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(bounds(app, status_label).width == fixed.width);
    assert(fabsf(bounds(app, document).width -
                 (options.width - 32 - 12 - bounds(app, sibling).width)) < .02f);
    assert(state->height < before_resize && cui_focused(app->ui) == document_id);
    empty(app);

    char copied[16];
    uint32_t needed;
    assert(cui_bridge_text_view_copy_selection(app, document, copied, sizeof copied, &needed) ==
           CUI_BRIDGE_OK);
    assert(needed == sizeof "Workspace" && !strcmp(copied, "Workspace"));
    cui_bridge_destroy(app);
}

static void reading_reflows_beside_button(bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .width = 624,
                                        .height = 440};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Reader");
    const cui_bridge_node document = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Draft");
    const cui_bridge_node actions = nested ? add(app, root, CUI_BRIDGE_COLUMN, "Review") : root;
    const cui_bridge_node button = add(app, actions, CUI_BRIDGE_BUTTON, "Review action");
    const cui_bridge_node sibling = nested ? actions : button;
    if (nested) {
        const cui_bridge_container_layout_v1 insets = {
            .struct_size = sizeof insets,
            .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
            .padding_left = 7,
            .padding_right = 13,
        };
        assert(cui_bridge_set_container_layout_v1(app, actions, &insets) == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_set_gap(app, root, 11) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, 180) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document,
                               "**Workspace** reports describe the publish checklist. Confirm "
                               "the organization name and new settings in the export, then "
                               "share the revised guide with the team and record the latest "
                               "release number.") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, button, "Review") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_button_variant(app, button, CUI_BRIDGE_BUTTON_OUTLINE) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const cui_text_view_state *state = &bridge_node(app, document)->text_view->state;
    const float available = options.width - 32 - 11;
    const float initial_width = bounds(app, document).width, initial_height = state->height;
    assert(fabsf(initial_width + bounds(app, sibling).width - available) < .02f);
    const cui_id doc_id = bridge_node(app, document)->id;
    cui_focus(app->ui, doc_id);
    assert(cui_bridge_text_view_select(app, document, 0, 9) == CUI_BRIDGE_OK);

    const cui_bridge_text_defaults_v2 type = {.struct_size = sizeof type,
                                              .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                              .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE,
                                              .font_size = 21.5f};
    assert(cui_bridge_set_text_defaults_v2(app, actions, &type) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, button, "Review pending document") == CUI_BRIDGE_OK);
    step_width(app, options.width - 57);
    const cui_bridge_rect draft = bounds(app, document), aside = bounds(app, sibling);
    assert(fabsf(draft.width + aside.width - (available - 57)) < .02f);
    assert(fabsf(aside.x - (draft.x + draft.width + 11)) < .02f);
    assert(draft.width < initial_width);
    assert(fabsf(state->viewport.w - draft.width) < .02f);
    assert(state->height > initial_height && cui_focused(app->ui) == doc_id);
    empty(app);

    assert(cui_bridge_set_design_size(app, button, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
    step_width(app, options.width - 57);
    const cui_bridge_rect action = bounds(app, button);
    const float widened = bounds(app, document).width;
    assert(widened > draft.width &&
           fabsf(widened + bounds(app, sibling).width - (available - 57)) < .02f);
    empty(app);
    const float x = action.x + action.width / 2, y = action.y + action.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step_width(app, options.width - 57);
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == button.slot);
    empty(app);
    char copied[16];
    uint32_t needed;
    assert(cui_bridge_text_view_copy_selection(app, document, copied, sizeof copied, &needed) ==
           CUI_BRIDGE_OK);
    assert(needed == sizeof "Workspace" && !strcmp(copied, "Workspace"));
    cui_bridge_destroy(app);
}

static void reading_reflows_beside_button_group(bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 640,
                                        .height = 400};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Reader");
    const cui_bridge_node document = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Draft");
    const cui_bridge_node tools = nested ? add(app, root, CUI_BRIDGE_COLUMN, "Tools") : root;
    const cui_bridge_node group = add(app, tools, CUI_BRIDGE_BUTTON_GROUP, "Review actions");
    const cui_bridge_node amend = add(app, group, CUI_BRIDGE_BUTTON, "Amend");
    const cui_bridge_node publish = add(app, group, CUI_BRIDGE_BUTTON, "Publish");
    const cui_bridge_node sibling = nested ? tools : group;
    if (nested) {
        const cui_bridge_container_layout_v1 insets = {
            .struct_size = sizeof insets,
            .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
            .padding_left = 7,
            .padding_right = 13,
        };
        assert(cui_bridge_set_container_layout_v1(app, tools, &insets) == CUI_BRIDGE_OK);
    }
    const cui_bridge_button_group_shell_v1 shell = {
        .struct_size = sizeof shell,
        .schema_version = 1,
        .padding = 7.5f,
    };
    assert(cui_bridge_button_group_set_shell_v1(app, group, &shell) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 11) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, 180) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document,
                               "**Workspace** notes explain how to publish the revised guide. "
                               "Confirm the export settings with the team and record the release "
                               "number in the project notes. Review the preview and attach a short "
                               "summary for the reviewers.") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, amend, "A") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, publish, "Publish") == CUI_BRIDGE_OK);
    const cui_bridge_scrollbar_style_v1 scrollbar = {
        .struct_size = sizeof scrollbar,
        .schema_version = 1,
        .visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1,
    };
    assert(cui_bridge_set_scrollbar_style_v1(app, document, &scrollbar) == CUI_BRIDGE_OK);
    const cui_text_view_state *state = &bridge_node(app, document)->text_view->state;
    const float wide = options.width, narrow = 470;
    step_width(app, wide);
    const float initial_height = state->height;
    const float initial_width = bounds(app, document).width;
    assert(fabsf(state->width - initial_width) < .02f);
    assert(fabsf(initial_width + bounds(app, sibling).width - (wide - 32 - 11)) < .02f);
    assert(fabsf(bounds(app, group).width -
                 (bounds(app, amend).width + bounds(app, publish).width + 14)) < .02f);
    empty(app);

    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 21.5f,
        .line_height = 38,
    };
    const cui_bridge_button_group_style_v1 compact = {
        .struct_size = sizeof compact,
        .schema_version = 1,
        .flags = CUI_BRIDGE_BUTTON_GROUP_COMPACT_V1,
    };
    assert(cui_bridge_set_text_defaults_v2(app, tools, &type) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, publish, "Publish draft") == CUI_BRIDGE_OK);
    assert(cui_bridge_button_group_set_style_v1(app, group, &compact) == CUI_BRIDGE_OK);
    step_width(app, narrow);
    const cui_bridge_rect draft = bounds(app, document), aside = bounds(app, sibling);
    const cui_bridge_rect a = bounds(app, amend), p = bounds(app, publish);
    assert(a.width == 38 && a.height == 38 && p.y == a.y);
    assert(fabsf(draft.width + aside.width - (narrow - 32 - 11)) < .02f);
    assert(fabsf(aside.x - (draft.x + draft.width + 11)) < .02f);
    assert(fabsf(state->width - draft.width) < .02f);
    assert(draft.width < initial_width && state->height > initial_height);
    empty(app);

    /* Activate using the previously presented bounds while the group changes
     * from a horizontal row to a vertical stack. */
    const float x = p.x + p.width / 2, y = p.y + p.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_button_group_configure_v1(app, group, CUI_BRIDGE_BUTTON_GROUP_VERTICAL_V1,
                                                CUI_BRIDGE_BUTTON_FOCUS_LEGACY_V1) ==
           CUI_BRIDGE_OK);
    step_width(app, narrow);
    assert(bounds(app, publish).y > bounds(app, amend).y);
    const float reopened_width = bounds(app, document).width;
    assert(reopened_width > draft.width);
    assert(fabsf(reopened_width + bounds(app, sibling).width - (narrow - 32 - 11)) < .02f);
    assert(fabsf(state->width - reopened_width) < .02f);
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == publish.slot);
    empty(app);
    cui_bridge_destroy(app);
}

static void reading_reflows_beside_clipboard(bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 480,
                                        .height = 300};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node row = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "reader");
    const cui_bridge_node document = add(app, row, CUI_BRIDGE_TEXT_VIEW, "document");
    const cui_bridge_node tools = nested ? add(app, row, CUI_BRIDGE_COLUMN, "tools") : row;
    const cui_bridge_node copy = add(app, tools, CUI_BRIDGE_CLIPBOARD, "copy-link");
    const cui_bridge_node sibling = nested ? tools : copy;
    float tools_padding = 0;
    if (nested) {
        const cui_bridge_container_layout_v1 layout = {
            .struct_size = sizeof layout,
            .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
            .padding_left = 7,
            .padding_right = 13,
        };
        assert(cui_bridge_set_container_layout_v1(app, tools, &layout) == CUI_BRIDGE_OK);
        tools_padding = 20;
    }
    assert(cui_bridge_set_gap(app, row, 11) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, 200) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document,
                               "Preview the revised guide and save a link for the project team. "
                               "Review the export settings and include a short summary with "
                               "the release notes after the next review.") == CUI_BRIDGE_OK);
    const cui_bridge_scrollbar_style_v1 scrollbar = {
        .struct_size = sizeof scrollbar,
        .schema_version = 1,
        .visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1,
    };
    assert(cui_bridge_set_scrollbar_style_v1(app, document, &scrollbar) == CUI_BRIDGE_OK);
    assert(cui_bridge_clipboard_set_value_v1(app, copy, "ABC-42") == CUI_BRIDGE_OK);
    assert(cui_bridge_clipboard_set_capture_v1(app, copy, 1) == CUI_BRIDGE_OK);
    step_width(app, options.width);

    const cui_text_view_state *text = &app->nodes[document.slot].text_view->state;
    const cui_bridge_rect wide = bounds(app, document);
    const float wide_height = text->height;
    const float default_width = bounds(app, copy).width;
    assert(fabsf(text->width - wide.width) < .02f);
    assert(fabsf(wide.width + bounds(app, sibling).width + 11 - (app->width - 32)) < .02f);
    empty(app);

    const cui_bridge_rect target = bounds(app, copy);
    const float x = target.x + target.width / 2, y = target.y + target.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, copy, CUI_BRIDGE_SIZE_2XL) == CUI_BRIDGE_OK);
    step_width(app, 280);
    const cui_bridge_rect narrow = bounds(app, document);
    const cui_bridge_rect aside = bounds(app, sibling);
    const float named_width = bounds(app, copy).width;
    assert(named_width > default_width && aside.width == named_width + tools_padding);
    assert(fabsf(aside.x - (narrow.x + narrow.width + 11)) < .02f);
    assert(fabsf(narrow.width + aside.width + 11 - (app->width - 32)) < .02f);
    assert(fabsf(text->width - narrow.width) < .02f && text->height > wide_height);
    cui_bridge_collection_notification_v1 event;
    char text_buffer[1];
    uint32_t bytes, count;
    assert(cui_bridge_poll_collection_notification_v2(
               app, sizeof event, CUI_BRIDGE_COLLECTION_CLIPBOARD_V2, &event, text_buffer,
               sizeof text_buffer, &bytes, NULL, 0, &count, NULL) == CUI_BRIDGE_OK);
    assert(event.notification.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE &&
           event.notification.payload_kind == CUI_BRIDGE_PAYLOAD_CLIPBOARD &&
           event.notification.node.slot == copy.slot &&
           event.notification.payload.clipboard.status == CUI_BRIDGE_CLIPBOARD_UNAVAILABLE_V1 &&
           event.notification.payload.clipboard.source == CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1);
    empty(app);
    cui_bridge_destroy(app);
}

static void reading_reflows_beside_shortcut_and_spinner(bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 540,
                                        .height = 300};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node row = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Reader");
    const cui_bridge_node doc = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Instructions");
    const cui_bridge_node tools = nested ? add(app, row, CUI_BRIDGE_COLUMN, "Status") : row;
    const cui_bridge_node keys = add(app, tools, CUI_BRIDGE_KBD, "Shortcut");
    const cui_bridge_node spinner = add(app, tools, CUI_BRIDGE_SPINNER, "Working");
    assert(cui_bridge_set_visual_size(app, doc, -1, 160) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, doc,
                               "Review the workspace notes and share the guide with the team. "
                               "You can continue reading while the index is being updated.") ==
           CUI_BRIDGE_OK);
    const cui_bridge_scrollbar_style_v1 scrollbar = {
        .struct_size = sizeof scrollbar,
        .schema_version = 1,
        .visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1,
    };
    assert(cui_bridge_set_scrollbar_style_v1(app, doc, &scrollbar) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, keys, "F1") == CUI_BRIDGE_OK);
    const cui_text_view_state *text = &bridge_node(app, doc)->text_view->state;
    step_width(app, options.width);
    const float legacy_width = bounds(app, keys).width;
    assert(legacy_width > 8 && bounds(app, spinner).width == 16);
    assert(fabsf(text->width - bounds(app, doc).width) < .02f);

    assert(cui_bridge_set_kbd_stroke_v1(app, keys, CUI_BRIDGE_MOD_CTRL | CUI_BRIDGE_MOD_SHIFT,
                                        CUI_BRIDGE_KBD_OUTLINE_V1, "K", 1, "Search",
                                        6) == CUI_BRIDGE_OK);
    cui_bridge_spinner_config_v1 loading = {.struct_size = sizeof loading,
                                            .schema_version = CUI_BRIDGE_SPINNER_V1,
                                            .size = CUI_BRIDGE_SPINNER_LARGE,
                                            .rem_size = 24,
                                            .easing = CUI_BRIDGE_SPINNER_LINEAR};
    assert(cui_bridge_spinner_configure_v1(app, spinner, &loading) == CUI_BRIDGE_OK);
    step_width(app, 440);
    assert(bounds(app, keys).width > legacy_width && bounds(app, spinner).width == 36);
    assert(fabsf(text->width - bounds(app, doc).width) < .02f);

    cui_bridge_spinner_presentation_v1 sample = {.struct_size = sizeof sample,
                                                 .schema_version = CUI_BRIDGE_SPINNER_V1};
    assert(cui_bridge_spinner_get_presentation_v1(app, spinner, &sample) == CUI_BRIDGE_OK);
    const double started = sample.core_time;
    assert(sample.phase == 0);

    cui_bridge_kbd_style_v1 cap = {
        .struct_size = sizeof cap,
        .schema_version = 1,
        .fields = CUI_BRIDGE_KBD_STYLE_MAX_WIDTH | CUI_BRIDGE_KBD_STYLE_WRAP |
                  CUI_BRIDGE_KBD_STYLE_PADDING | CUI_BRIDGE_KBD_STYLE_FONT_SIZE,
        .max_width = 52,
        .padding_x = 5.5f,
        .padding_y = 3,
        .font_size = 24,
    };
    assert(cui_bridge_set_kbd_style_v1(app, keys, &cap) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, spinner, CUI_BRIDGE_SIZE_2XL) == CUI_BRIDGE_OK);
    step_width(app, 375);
    assert(bounds(app, keys).width == cap.max_width);
    const float named_width = bounds(app, spinner).width;
    assert(named_width > 0 && named_width != 36);
    assert(fabsf(text->width - bounds(app, doc).width) < .02f);

    cap.fields |= CUI_BRIDGE_KBD_STYLE_FILL;
    assert(cui_bridge_set_kbd_style_v1(app, keys, &cap) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_kbd_stroke_v1(app, keys, CUI_BRIDGE_MOD_CTRL | CUI_BRIDGE_MOD_SHIFT,
                                        CUI_BRIDGE_KBD_PLAIN_V1, "K", 1, "Search",
                                        6) == CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 28,
        .line_height = 35,
    };
    assert(cui_bridge_set_text_defaults_v2(app, tools, &type) == CUI_BRIDGE_OK);
    step_width(app, 370);
    const cui_bridge_rect reading = bounds(app, doc);
    const float hint_width = bounds(app, keys).width;
    const float reserved = nested ? bounds(app, tools).width + 12 : hint_width + named_width + 24;
    assert(hint_width > cap.max_width);
    assert(fabsf(reading.width + reserved - (app->width - 32)) < .02f);
    assert(fabsf(text->width - reading.width) < .02f);
    assert(cui_bridge_spinner_get_presentation_v1(app, spinner, &sample) == CUI_BRIDGE_OK);
    assert(sample.frame_sequence == app->last_core_frame);
    assert(fabsf(sample.phase - (float)((sample.core_time - started) / .8f)) < .0001f);
    empty(app);
    cui_bridge_destroy(app);
}

static void reading_reflows_beside_status_labels(bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 620,
                                        .height = 440};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    /* Named insets are fractional at this scale. Reserve the same extent that paints. */
    app->theme.font_size = 18.5f;
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Reader");
    const cui_bridge_node document = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Draft");
    const cui_bridge_node sidebar = nested ? add(app, root, CUI_BRIDGE_COLUMN, "Review") : root;
    const cui_bridge_node badge = add(app, sidebar, CUI_BRIDGE_BADGE, "Review status");
    const cui_bridge_node tag = add(app, sidebar, CUI_BRIDGE_TAG, "Index status");
    assert(cui_bridge_set_gap(app, root, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, tag, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, 170) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document,
                               "**Workspace** notes explain how to publish the revised guide. "
                               "Confirm the export metadata, share the document with the team, "
                               "and record the release number in the project notes.") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, badge, "Draft") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, tag, "Ready") == CUI_BRIDGE_OK);
    const cui_text_view_state *state = &bridge_node(app, document)->text_view->state;
    const cui_id document_id = bridge_node(app, document)->id;
    const float gaps = nested ? 12 : 24;
    float first_height = 0;
    for (unsigned pass = 0; pass < 3; ++pass) {
        const float window_width = options.width - (pass == 1 ? 100 : 0);
        step_width(app, window_width);
        const cui_bridge_rect doc = bounds(app, document);
        const cui_bridge_rect badge_rect = bounds(app, badge), tag_rect = bounds(app, tag);
        const float occupied =
            nested ? bounds(app, sidebar).width : badge_rect.width + tag_rect.width;
        assert(fabsf(doc.width + gaps + occupied - (window_width - 32)) < .02f);
        assert(fabsf(state->viewport.w - doc.width) < .02f);
        assert(fabsf(badge_rect.x - (doc.x + doc.width + 12)) < .02f);
        if (pass == 0) {
            first_height = state->height;
            assert(cui_bridge_text_view_select(app, document, 0, 9) == CUI_BRIDGE_OK);
            cui_focus(app->ui, document_id);
            const cui_bridge_text_defaults_v2 style = {
                .struct_size = sizeof style,
                .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_WEIGHT,
                .font_size = 22.5f,
                .weight = CUI_BRIDGE_FONT_WEIGHT_SEMIBOLD};
            assert(cui_bridge_set_text_defaults_v2(app, sidebar, &style) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_text(app, badge, "Review pending") == CUI_BRIDGE_OK);
            assert(cui_bridge_set_text(app, tag, "Verifying index") == CUI_BRIDGE_OK);
            assert(cui_bridge_set_design_size(app, tag, CUI_BRIDGE_SIZE_LG) == CUI_BRIDGE_OK);
            if (nested)
                assert(cui_bridge_set_design_size(app, badge, CUI_BRIDGE_SIZE_LG) == CUI_BRIDGE_OK);
        } else {
            assert(cui_focused(app->ui) == document_id);
            if (pass == 1) {
                assert(state->height > first_height);
                assert(cui_bridge_set_text_defaults_v2(app, sidebar, NULL) == CUI_BRIDGE_OK);
                assert(cui_bridge_set_text(app, tag, "Ready") == CUI_BRIDGE_OK);
                assert(cui_bridge_set_text(app, badge, "Draft") == CUI_BRIDGE_OK);
                assert(cui_bridge_set_design_size(app, tag, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
                if (nested)
                    assert(cui_bridge_set_design_size(app, badge, CUI_BRIDGE_SIZE_INHERIT) ==
                           CUI_BRIDGE_OK);
            } else {
                assert(state->height == first_height);
            }
        }
        empty(app);
    }
    char copied[16];
    uint32_t needed;
    assert(cui_bridge_text_view_copy_selection(app, document, copied, sizeof copied, &needed) ==
           CUI_BRIDGE_OK);
    assert(needed == sizeof "Workspace" && !strcmp(copied, "Workspace"));
    cui_bridge_destroy(app);
}

static void reading_reflows_beside_form_controls(bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 780,
                                        .height = 380};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    /* A fractional density exercises indicator widths and layout gap rounding. */
    app->theme.font_size = 18.5f;
    const cui_bridge_node reader = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Reader");
    const cui_bridge_node document = add(app, reader, CUI_BRIDGE_TEXT_VIEW, "Draft");
    const cui_bridge_node settings =
        nested ? add(app, reader, CUI_BRIDGE_COLUMN, "Review options") : reader;
    const cui_bridge_node checkbox = add(app, settings, CUI_BRIDGE_CHECKBOX, "Confirm");
    const cui_bridge_node toggle = add(app, settings, CUI_BRIDGE_TOGGLE, "Outline");
    const cui_bridge_node radio = add(app, settings, CUI_BRIDGE_RADIO, "Approved");
    const cui_bridge_node email = add(app, settings, CUI_BRIDGE_SWITCH, "Email");
    assert(cui_bridge_set_gap(app, reader, 11) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, checkbox, "Confirm") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, toggle, "") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, radio, "Approved") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, email, "Email") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, 160) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document,
                               "**Workspace** notes explain how to publish a revised guide. "
                               "Confirm the export metadata, send the review to the team, "
                               "and record the release number in the project notes.") ==
           CUI_BRIDGE_OK);
    const cui_text_view_state *state = &bridge_node(app, document)->text_view->state;
    step_width(app, options.width);
    const float first_height = state->height;
    const cui_bridge_rect old_toggle = bounds(app, toggle);
    empty(app);

    const cui_bridge_text_defaults_v2 type = {.struct_size = sizeof type,
                                              .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                              .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE,
                                              .font_size = 22.5f};
    assert(cui_bridge_set_text_defaults_v2(app, settings, &type) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, checkbox, "Confirm the draft") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, radio, "Ready to send") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, radio, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, toggle, "Outline") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, email, CUI_BRIDGE_SIZE_LG) == CUI_BRIDGE_OK);
    /* Activate from the last painted geometry while resizing this frame. */
    const float x = old_toggle.x + old_toggle.width / 2, y = old_toggle.y + old_toggle.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    const float narrow_width = options.width - 140;
    step_width(app, narrow_width);
    const cui_bridge_rect doc = bounds(app, document), check = bounds(app, checkbox);
    const float occupied = nested ? bounds(app, settings).width
                                  : check.width + bounds(app, toggle).width +
                                        bounds(app, radio).width + bounds(app, email).width;
    assert(fabsf(doc.width + (nested ? 11 : 44) + occupied - (narrow_width - 32)) < .02f);
    assert(fabsf(state->viewport.w - doc.width) < .02f && state->height > first_height);
    assert(fabsf(check.x - (doc.x + doc.width + 11)) < .02f);
    cui_bridge_event_ex event;
    uint32_t needed;
    char payload[16];
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == toggle.slot &&
           event.checked);
    empty(app);

    const cui_bridge_rect old_radio = bounds(app, radio);
    const cui_bridge_radio_paint_v1 paint = {
        .struct_size = sizeof paint,
        .schema_version = 1,
        .fields = CUI_BRIDGE_RADIO_ROOT_PADDING | CUI_BRIDGE_RADIO_ROOT_GAP |
                  CUI_BRIDGE_RADIO_INDICATOR_EXTENT | CUI_BRIDGE_RADIO_LABEL_SIZE |
                  CUI_BRIDGE_RADIO_LABEL_WEIGHT,
        .root_padding = 7.75f,
        .root_gap = 13.5f,
        .indicator_extent = 31.5f,
        .label_size = 19.75f,
        .label_weight = CUI_BRIDGE_FONT_WEIGHT_BLACK,
    };
    assert(cui_bridge_radio_set_paint_v1(app, radio, CUI_BRIDGE_RADIO_PAINT_BASE, &paint) ==
           CUI_BRIDGE_OK);
    const float rx = old_radio.x + old_radio.width / 2, ry = old_radio.y + old_radio.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, rx, ry) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, rx, ry) == CUI_BRIDGE_OK);
    const float styled_width = 756;
    step_width(app, styled_width);
    const cui_bridge_rect styled_doc = bounds(app, document), styled_radio = bounds(app, radio);
    const float styled_occupied = nested ? bounds(app, settings).width
                                         : bounds(app, checkbox).width + bounds(app, toggle).width +
                                               styled_radio.width + bounds(app, email).width;
    const float label_width =
        cui_measure_text_ex(app->ui, cui_string("Ready to send"), paint.label_size,
                            (cui_text_style){.weight = CUI_TEXT_WEIGHT_BLACK})
            .width;
    const float expected_radio = paint.indicator_extent + 2 * truncf(paint.root_padding) +
                                 truncf(paint.root_gap) + label_width;
    assert(fabsf(styled_radio.width - expected_radio) < .02f);
    assert(fabsf(styled_doc.width + (nested ? 11 : 44) + styled_occupied - (styled_width - 32)) <
           .02f);
    assert(fabsf(state->viewport.w - styled_doc.width) < .02f);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == radio.slot && event.checked);
    empty(app);
    cui_bridge_destroy(app);
}

static void reading_reflows_beside_sliders(bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 860,
                                        .height = 380};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node reader = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Reader");
    const cui_bridge_node document = add(app, reader, CUI_BRIDGE_TEXT_VIEW, "Draft");
    const cui_bridge_node settings = nested ? add(app, reader, CUI_BRIDGE_COLUMN, "Mix") : reader;
    const cui_bridge_node volume = add(app, settings, CUI_BRIDGE_SLIDER, "Volume");
    const cui_bridge_slider_queue_options_v1 queue = {sizeof queue, 1, 64, 0};
    assert(cui_bridge_slider_queue_enable_v1(app, sizeof queue, &queue) == CUI_BRIDGE_OK);
    cui_bridge_slider_config_v1 level = {
        .struct_size = sizeof level,
        .schema_version = 1,
        .flags = CUI_BRIDGE_SLIDER_REDUCED_MOTION,
        .source_generation = 1,
        .domain = {0, 100, 5, CUI_BRIDGE_SLIDER_LINEAR, 0},
        .layout = CUI_BRIDGE_SLIDER_FIXED,
        .rem = 17.5f,
        .length = 151.5f,
    };
    const cui_bridge_slider_value_v1 interval = {CUI_BRIDGE_SLIDER_RANGE, 0, 20, 70};
    cui_bridge_node horizontal, vertical;
    assert(cui_bridge_slider_model_create_v1(app, settings, "Range", sizeof level, &level,
                                             sizeof interval, &interval,
                                             &horizontal) == CUI_BRIDGE_OK);
    cui_bridge_slider_config_v1 fader = level;
    fader.orientation = CUI_BRIDGE_SLIDER_VERTICAL;
    assert(cui_bridge_slider_model_create_v1(app, settings, "Fader", sizeof fader, &fader,
                                             sizeof interval, &interval,
                                             &vertical) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, reader, 11) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_range(app, volume, 0, 100, 5) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, volume, 20) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, 160) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document,
                               "**Workspace** notes explain how to publish the revised guide. "
                               "Confirm the export settings with the team and record the release "
                               "number in the project notes. Review the previous mix, compare the "
                               "audio levels, and attach a short sample for the reviewers.") ==
           CUI_BRIDGE_OK);
    const cui_text_view_state *state = &bridge_node(app, document)->text_view->state;
    step_width(app, options.width);
    assert(bounds(app, volume).width == 260);
    assert(bounds(app, horizontal).width == level.length);
    assert(bounds(app, vertical).width == 1.5f * fader.rem);
    const float gaps = nested ? 11 : 33;
    const float before = nested ? 260 : 260 + level.length + 1.5f * fader.rem;
    assert(fabsf(state->viewport.w - (options.width - 32 - gaps - before)) < .02f);
    const float initial_height = state->height;
    empty(app);

    assert(cui_bridge_set_visual_size(app, volume, 208.5f, 0) == CUI_BRIDGE_OK);
    level.length = 196.5f;
    assert(cui_bridge_slider_model_configure_v1(app, horizontal, sizeof level, &level,
                                                sizeof interval, &interval) == CUI_BRIDGE_OK);
    fader.rem = 22.5f;
    assert(cui_bridge_slider_model_configure_v1(app, vertical, sizeof fader, &fader,
                                                sizeof interval, &interval) == CUI_BRIDGE_OK);
    cui_focus(app->ui, bridge_node(app, volume)->id);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_RIGHT, 0, 0) ==
           CUI_BRIDGE_OK);
    const float narrow = 704;
    step_width(app, narrow);
    assert(bounds(app, volume).width == 208.5f);
    assert(bounds(app, horizontal).width == level.length);
    assert(bounds(app, vertical).width == 1.5f * fader.rem);
    const float after = nested ? 208.5f : 208.5f + level.length + 1.5f * fader.rem;
    const cui_bridge_rect doc = bounds(app, document);
    assert(fabsf(doc.width - (narrow - 32 - gaps - after)) < .02f);
    assert(fabsf(state->viewport.w - doc.width) < .02f && state->height > initial_height);
    cui_bridge_event_ex event;
    char payload[1];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == volume.slot &&
           event.value == 25);
    empty(app);
    cui_bridge_destroy(app);
}

static void reading_shares_width_with_slider_model(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 780.5f,
                                        .height = 380};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node row = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Audio review");
    const cui_bridge_node notes = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Review notes");
    const cui_bridge_slider_queue_options_v1 queue = {sizeof queue, 1, 64, 0};
    assert(cui_bridge_slider_queue_enable_v1(app, sizeof queue, &queue) == CUI_BRIDGE_OK);
    const cui_bridge_slider_config_v1 config = {
        .struct_size = sizeof config,
        .schema_version = CUI_BRIDGE_SLIDER_MODEL_V1,
        .flags = CUI_BRIDGE_SLIDER_REQUESTS | CUI_BRIDGE_SLIDER_REDUCED_MOTION,
        .source_generation = 1,
        .domain = {0, 100, 5, CUI_BRIDGE_SLIDER_LINEAR, 0},
        .layout = CUI_BRIDGE_SLIDER_PARENT,
        .rem = 16,
    };
    const cui_bridge_slider_value_v1 selected = {CUI_BRIDGE_SLIDER_RANGE, 0, 20, 70};
    cui_bridge_node range;
    assert(cui_bridge_slider_model_create_v1(app, row, "Review interval", sizeof config, &config,
                                             sizeof selected, &selected, &range) == CUI_BRIDGE_OK);
    const cui_bridge_node status_label = add(app, row, CUI_BRIDGE_LABEL, "Status");
    const cui_bridge_label_layout_v1 label_layout = {
        .struct_size = sizeof label_layout,
        .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
        .width = 120,
    };
    assert(cui_bridge_label_configure_layout_v1(app, status_label, &label_layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, status_label, "Ready for review") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 11) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, notes, -1, 160) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, notes,
                               "Compare the opening and closing mixes before cutting the preview. "
                               "Note any changes in volume and confirm the interval for export.") ==
           CUI_BRIDGE_OK);
    const cui_text_view_state *state = &bridge_node(app, notes)->text_view->state;
    step_width(app, options.width);
    assert(fabsf(bounds(app, range).width - 303.25f) < .02f);
    assert(fabsf(bounds(app, notes).width - 303.25f) < .02f);
    const float initial_height = state->height;

    step_width(app, 474.5f);
    const cui_bridge_rect track = bounds(app, range);
    const cui_bridge_rect text = bounds(app, notes);
    assert(fabsf(track.width - 150.25f) < .02f && fabsf(text.width - track.width) < .02f);
    assert(fabsf(track.x - (text.x + text.width + 11)) < .02f);
    assert(fabsf(bounds(app, status_label).x - (track.x + track.width + 11)) < .02f);
    const cui_scroll_options scroll = cui_scroll_resolve(
        &app->theme, (cui_scroll_options){.width = text.width, .height = 160, .vertical = true});
    assert(fabsf(state->width - cui_scroll_layout(scroll).viewport.width) < .02f);
    assert(state->height > initial_height);
    cui_bridge_slider_request_v1 request;
    assert(cui_bridge_poll_slider_request_v1(app, sizeof request, &request) == CUI_BRIDGE_EMPTY);

    cui_bridge_rect thumb;
    assert(cui_bridge_slider_model_part_bounds_v1(app, range, CUI_BRIDGE_SLIDER_END_THUMB,
                                                  &thumb) == CUI_BRIDGE_OK);
    const float x = thumb.x + thumb.width / 2, y = thumb.y + thumb.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    step_width(app, 474.5f);
    assert(cui_bridge_poll_slider_request_v1(app, sizeof request, &request) == CUI_BRIDGE_OK);
    assert(request.phase == CUI_BRIDGE_SLIDER_BEGIN && request.receipt.node.slot == range.slot);
    const cui_bridge_slider_receipt_v1 receipt = request.receipt;
    const cui_id end =
        cui_base_slider_model_part_id_v1(bridge_node(app, range)->id, CUI_SLIDER_MODEL_END_THUMB);
    assert(cui_focused(app->ui) == end);
    while (cui_bridge_poll_slider_request_v1(app, sizeof request, &request) == CUI_BRIDGE_OK)
        assert(request.phase == CUI_BRIDGE_SLIDER_UPDATE);

    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step_width(app, 174);
    assert(cui_bridge_slider_model_part_bounds_v1(app, range, CUI_BRIDGE_SLIDER_END_THUMB,
                                                  &thumb) == CUI_BRIDGE_EMPTY);
    assert(cui_focused(app->ui) != end);
    assert(cui_bridge_accept_slider_request_v1(app, sizeof receipt, &receipt, sizeof selected,
                                               &selected) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_poll_slider_request_v1(app, sizeof request, &request) == CUI_BRIDGE_EMPTY);

    step_width(app, options.width);
    assert(fabsf(bounds(app, range).width - 303.25f) < .02f);
    assert(cui_bridge_poll_slider_request_v1(app, sizeof request, &request) == CUI_BRIDGE_OK);
    assert(request.phase == CUI_BRIDGE_SLIDER_CANCEL &&
           request.reason == CUI_BRIDGE_SLIDER_REASON_OMITTED &&
           request.receipt.node.slot == range.slot);
    assert(cui_bridge_poll_slider_request_v1(app, sizeof request, &request) == CUI_BRIDGE_EMPTY);
    cui_bridge_slider_value_v1 current;
    assert(cui_bridge_slider_model_get_value_v1(app, range, sizeof current, &current) ==
           CUI_BRIDGE_OK);
    assert(current.start == selected.start && current.end == selected.end);
    empty(app);
    cui_bridge_destroy(app);
}

static void reading_reflows_beside_view(cui_bridge_kind kind, bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 854,
                                        .height = 440};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Workspace");
    const cui_bridge_node doc = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Guide");
    const cui_bridge_node pane = nested ? add(app, root, CUI_BRIDGE_COLUMN, "Panel") : root;
    const cui_bridge_node view = add(app, pane, kind, "Summary");
    const cui_bridge_container_layout_v1 pad = {.struct_size = sizeof pad,
                                                .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
                                                .padding_left = 6.5f,
                                                .padding_right = 8.5f};
    if (nested)
        assert(cui_bridge_set_container_layout_v1(app, pane, &pad) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 13) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, doc, -1, 168) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, doc,
                               "**Workspace** notes explain how to publish the revised guide. "
                               "Confirm the project settings with the team, share the review "
                               "summary, and record the next release in the project notes.") ==
           CUI_BRIDGE_OK);

    const cui_text_view_state *state = &bridge_node(app, doc)->text_view->state;
    if (nested && (kind == CUI_BRIDGE_CHART || kind == CUI_BRIDGE_DATA_TABLE)) {
        const cui_bridge_text_defaults_v2 type = {
            .struct_size = sizeof type,
            .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
            .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_WEIGHT,
            .font_size = 24.5f,
            .weight = CUI_BRIDGE_FONT_WEIGHT_SEMIBOLD,
        };
        assert(cui_bridge_set_text_defaults_v2(app, pane, &type) == CUI_BRIDGE_OK);
        step_width(app, options.width);
        const cui_bridge_rect placeholder = bounds(app, pane), text = bounds(app, doc);
        assert(placeholder.width > 14 && placeholder.width < 144);
        assert(fabsf(text.width + placeholder.width + 32 + 13 - options.width) < .02f);
        const cui_scroll_options scroll = cui_scroll_resolve(
            &app->theme,
            (cui_scroll_options){.width = text.width, .height = 168, .vertical = true});
        assert(fabsf(state->width - cui_scroll_layout(scroll).viewport.width) < .02f);
        empty(app);
    }

    float initial = 480, requested = 286.5f, resized = requested;
    if (kind == CUI_BRIDGE_TABLE) {
        const cui_bridge_node row = add(app, view, CUI_BRIDGE_ITEM, "Summary row");
        (void)add(app, row, CUI_BRIDGE_ITEM, "Left");
        (void)add(app, row, CUI_BRIDGE_ITEM, "Right");
        const cui_bridge_table_column_style_v1 columns[] = {{.minimum = 131.5f, .grow = 1},
                                                            {.minimum = 171, .grow = 1}};
        assert(cui_bridge_table_configure_grid_v1(app, view, columns, 2, sizeof columns[0],
                                                  CUI_BRIDGE_TABLE_GRID_PROPORTIONAL_OVERFLOW_V1) ==
               CUI_BRIDGE_OK);
        resized = 302.5f;
    } else if (kind == CUI_BRIDGE_DATA_TABLE) {
        const char *headers[] = {"State"}, *cells[] = {"Ready"};
        assert(cui_bridge_data_table_set(app, view, headers, 1, cells, 1) == CUI_BRIDGE_OK);
    } else if (kind == CUI_BRIDGE_FORM) {
        const cui_bridge_node field = add(app, view, CUI_BRIDGE_ITEM, "State");
        (void)add(app, field, CUI_BRIDGE_INPUT, "Name");
    } else if (kind == CUI_BRIDGE_TREE) {
        const cui_bridge_node item = add(app, view, CUI_BRIDGE_ITEM, "Guide section");
        assert(cui_bridge_set_text(app, item, "Guide section") == CUI_BRIDGE_OK);
        initial = 240;
    } else if (kind == CUI_BRIDGE_CHART) {
        const cui_bridge_chart_datum data[] = {{"Draft", 3}, {"Review", 5}};
        assert(cui_bridge_chart_set_data(app, view, data, 2) == CUI_BRIDGE_OK);
        initial = 320;
        resized = 286;
    } else {
        assert(kind == CUI_BRIDGE_DESCRIPTION_LIST);
        const cui_bridge_node item = add(app, view, CUI_BRIDGE_ITEM, "Team");
        assert(cui_bridge_set_text(app, item, "Team") == CUI_BRIDGE_OK);
        assert(cui_bridge_set_detail_text(app, item, "Workspace reviewers") == CUI_BRIDGE_OK);
        initial = 354.25f;
        assert(cui_bridge_set_visual_size(app, view, initial, 0) == CUI_BRIDGE_OK);
    }
    const float inset = nested ? 14 : 0;
    step_width(app, options.width);
    assert(fabsf(bounds(app, view).width - initial) < .02f);
    assert(fabsf(state->viewport.w - (options.width - 32 - 13 - inset - initial)) < .02f);
    const cui_scroll_options wide_scroll = cui_scroll_resolve(
        &app->theme,
        (cui_scroll_options){.width = state->viewport.w, .height = 168, .vertical = true});
    assert(fabsf(state->width - cui_scroll_layout(wide_scroll).viewport.width) < .02f);
    assert(cui_bridge_text_view_select(app, doc, 0, 9) == CUI_BRIDGE_OK);
    const cui_id focused = bridge_node(app, doc)->id;
    cui_focus(app->ui, focused);

    assert(cui_bridge_set_visual_size(app, view, requested, 0) == CUI_BRIDGE_OK);
    const float narrow = 670;
    step_width(app, narrow);
    const cui_bridge_rect text = bounds(app, doc), fixed = bounds(app, view);
    assert(fabsf(fixed.width - resized) < .02f);
    assert(fabsf(text.width + fixed.width + inset + 13 - (narrow - 32)) < .02f);
    assert(fabsf(state->viewport.w - text.width) < .02f);
    const cui_scroll_options narrow_scroll = cui_scroll_resolve(
        &app->theme, (cui_scroll_options){.width = text.width, .height = 168, .vertical = true});
    assert(fabsf(state->width - cui_scroll_layout(narrow_scroll).viewport.width) < .02f);
    assert(fabsf(fixed.x - text.x - text.width - 13 - (nested ? 6 : 0)) < .02f);
    assert(cui_focused(app->ui) == focused);
    char copied[16];
    uint32_t needed;
    assert(cui_bridge_text_view_copy_selection(app, doc, copied, sizeof copied, &needed) ==
           CUI_BRIDGE_OK);
    assert(needed == sizeof "Workspace" && !strcmp(copied, "Workspace"));
    empty(app);
    cui_bridge_destroy(app);
}

static void reading_reflows_beside_popup_controls(bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 920,
                                        .height = 410};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    app->theme.font_size = 18.5f;
    const cui_bridge_node reader = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Reader");
    const cui_bridge_node document = add(app, reader, CUI_BRIDGE_TEXT_VIEW, "Draft");
    const cui_bridge_node tools = nested ? add(app, reader, CUI_BRIDGE_COLUMN, "Tools") : reader;
    const cui_bridge_node select = add(app, tools, CUI_BRIDGE_SELECT, "Format");
    const cui_bridge_node markdown = add(app, select, CUI_BRIDGE_ITEM, "Markdown");
    const cui_bridge_node pdf = add(app, select, CUI_BRIDGE_ITEM, "PDF");
    const cui_bridge_node combo = add(app, tools, CUI_BRIDGE_COMBOBOX, "Reviewer");
    const cui_bridge_node menu = add(app, tools, CUI_BRIDGE_MENU, "Actions");
    const cui_bridge_node split = add(app, tools, CUI_BRIDGE_DROPDOWN_BUTTON, "Export");
    assert(cui_bridge_set_text(app, markdown, "Markdown") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, pdf, "PDF") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, select, "Format") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, menu, "Actions") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, split, "Export") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, reader, 10) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, 160) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document,
                               "**Workspace** notes explain how to publish a revised guide. "
                               "Confirm the export metadata, send the review to the team, "
                               "and record the release number in the project notes.") ==
           CUI_BRIDGE_OK);
    const cui_text_view_state *state = &bridge_node(app, document)->text_view->state;
    const cui_id document_id = bridge_node(app, document)->id;
    const cui_bridge_text_defaults_v2 style = {.struct_size = sizeof style,
                                               .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                               .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE,
                                               .font_size = 22.5f};
    for (unsigned pass = 0; pass < 2; ++pass) {
        const float width = options.width - (pass ? 130 : 0);
        step_width(app, width);
        const cui_bridge_rect doc = bounds(app, document), choice = bounds(app, select);
        const cui_bridge_rect field = bounds(app, combo);
        const float occupied = nested ? bounds(app, tools).width
                                      : choice.width + field.width + bounds(app, menu).width +
                                            bounds(app, split).width;
        assert(fabsf(doc.width + (nested ? 10 : 40) + occupied - (width - 32)) < .02f);
        assert(fabsf(state->viewport.w - doc.width) < .02f);
        const cui_scroll_options scroll = cui_scroll_resolve(
            &app->theme,
            (cui_scroll_options){.width = doc.width, .height = doc.height, .vertical = true});
        const float content_width = cui_scroll_layout(scroll).viewport.width;
        if (fabsf(state->width - content_width) >= .02f)
            fprintf(stderr,
                    "Document width %.2f, text width %.2f, expected %.2f (nested %d, pass %u)\n",
                    doc.width, state->width, content_width, nested, pass);
        assert(fabsf(state->width - content_width) < .02f);
        assert(fabsf(choice.x - (doc.x + doc.width + 10)) < .02f);
        assert(field.width == (pass ? 150 : 280));
        const cui_dropdown_button_metrics metrics =
            cui_dropdown_button_size_metrics(CUI_DROPDOWN_BUTTON_MEDIUM, app->theme.font_size / 16);
        const float split_label_width =
            cui_measure_text_ex(app->ui, cui_string("Export"),
                                pass ? style.font_size : metrics.font_size, (cui_text_style){0})
                .width;
        assert(fabsf(bounds(app, split).width -
                     (split_label_width + 2 * metrics.padding_x + metrics.height)) < .02f);
        empty(app);
        if (pass) {
            assert(cui_focused(app->ui) == document_id);
        } else {
            cui_focus(app->ui, document_id);
            assert(cui_bridge_text_view_select(app, document, 0, 9) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_text_defaults_v2(app, tools, &style) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_text(app, markdown, "Markdown document") == CUI_BRIDGE_OK);
            assert(cui_bridge_set_selected(app, select, markdown) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_text(app, menu, "More actions") == CUI_BRIDGE_OK);
            assert(cui_bridge_set_visual_size(app, combo, 150, 0) == CUI_BRIDGE_OK);
        }
    }
    char copied[16];
    uint32_t needed;
    assert(cui_bridge_text_view_copy_selection(app, document, copied, sizeof copied, &needed) ==
           CUI_BRIDGE_OK);
    assert(needed == sizeof "Workspace" && !strcmp(copied, "Workspace"));

    const float previous_width = state->width;
    const cui_bridge_rect trigger = bounds(app, select);
    const float trigger_x = trigger.x + trigger.width / 2,
                trigger_y = trigger.y + trigger.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, trigger_x, trigger_y) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, trigger_x, trigger_y) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(bridge_node(app, select)->choice_popup.overlay.open);
    empty(app);
    const cui_bridge_rect option = bounds(app, pdf);
    const float option_x = option.x + option.width / 2, option_y = option.y + option.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, option_x, option_y) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, option_x, option_y) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_event_ex notice;
    assert(cui_bridge_poll_event_ex(app, &notice, copied, sizeof copied, &needed) == CUI_BRIDGE_OK);
    assert(notice.type == CUI_BRIDGE_EVENT_CHANGE && notice.node.slot == select.slot &&
           notice.selected.slot == pdf.slot);
    assert(!bridge_node(app, select)->choice_popup.overlay.open);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(state->width > previous_width && cui_focused(app->ui) == bridge_node(app, select)->id);
    empty(app);
    cui_bridge_destroy(app);
}

static void reading_reflows_beside_calendar(cui_bridge_kind kind, bool nested, bool entry) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 900,
                                        .height = 495};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    app->theme.padding = 9.5f;
    const cui_bridge_node row = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Schedule");
    const cui_bridge_node document = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Notes");
    const cui_bridge_node pane = nested ? add(app, row, CUI_BRIDGE_COLUMN, "Dates") : row;
    const cui_bridge_node calendar = add(app, pane, kind, "Publish date");
    assert(cui_bridge_set_gap(app, row, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, 144) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document,
                               "**Schedule** the review for all contributors and confirm the "
                               "publication date. Send a reminder with the agenda and add the "
                               "decision to the release notes for the next monthly update.") ==
           CUI_BRIDGE_OK);
    if (entry) {
        const cui_bridge_date_picker_entry_config_v1 config = {
            .struct_size = sizeof config,
            .schema_version = CUI_BRIDGE_DATE_PICKER_ENTRY_VERSION_V1};
        assert(cui_bridge_date_picker_set_entry_v1(app, calendar, &config) == CUI_BRIDGE_OK);
        const cui_bridge_date_picker_actions_config_v1 actions = {
            .struct_size = sizeof actions,
            .schema_version = CUI_BRIDGE_DATE_PICKER_ACTIONS_VERSION_V1,
            .cleanable = 1};
        assert(cui_bridge_date_picker_set_actions_v1(app, calendar, &actions, NULL) ==
               CUI_BRIDGE_OK);
    }
    if (nested) {
        const cui_bridge_container_layout_v1 layout = {.struct_size = sizeof layout,
                                                       .schema_version =
                                                           CUI_BRIDGE_CONTAINER_LAYOUT_V1,
                                                       .padding_left = 9.5f,
                                                       .padding_right = 6.5f};
        assert(cui_bridge_set_container_layout_v1(app, pane, &layout) == CUI_BRIDGE_OK);
    }

    const bool grid = kind == CUI_BRIDGE_CALENDAR;
    const cui_text_view_state *state = &bridge_node(app, document)->text_view->state;
    const cui_id document_id = bridge_node(app, document)->id;
    float initial_height = 0;
    for (unsigned pass = 0; pass < 2; ++pass) {
        const float viewport = pass ? 630 : options.width;
        const float requested = grid ? 254 : pass ? 276.5f : 240;
        if (pass) {
            if (!grid)
                assert(cui_bridge_set_visual_size(app, calendar, requested, 0) == CUI_BRIDGE_OK);
            const cui_bridge_text_defaults_v2 type = {.struct_size = sizeof type,
                                                      .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                                      .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE,
                                                      .font_size = 24};
            assert(cui_bridge_set_text_defaults_v2(app, pane, &type) == CUI_BRIDGE_OK);
        }
        step_width(app, viewport);
        const cui_bridge_rect text = bounds(app, document), control = bounds(app, calendar);
        const float inset = nested ? 15 : 0;
        assert(fabsf(control.width - requested) < .02f);
        assert(fabsf(text.width + control.width + inset + 12 - (viewport - 32)) < .02f);
        assert(fabsf(control.x - (text.x + text.width + 12 + (nested ? 9 : 0))) < .02f);
        assert(fabsf(state->viewport.w - text.width) < .02f);
        if (entry) {
            const cui_id clear_id = bridge_node(app, calendar)->date_actions->clear_id;
            const cui_rect clear = cui_bounds(app->ui, clear_id);
            assert(clear.w > 0 && clear.x >= control.x &&
                   clear.x + clear.w <= control.x + control.width);
        }
        const cui_scroll_options scroll = cui_scroll_resolve(
            &app->theme,
            (cui_scroll_options){.width = text.width, .height = 144, .vertical = true});
        assert(fabsf(state->width - cui_scroll_layout(scroll).viewport.width) < .02f);
        empty(app);
        if (!pass) {
            initial_height = state->height;
            cui_focus(app->ui, document_id);
            assert(cui_bridge_text_view_select(app, document, 0, 8) == CUI_BRIDGE_OK);
        } else {
            assert(state->height > initial_height);
            assert(cui_focused(app->ui) == document_id);
        }
    }
    char copied[24];
    uint32_t needed;
    assert(cui_bridge_text_view_copy_selection(app, document, copied, sizeof copied, &needed) ==
           CUI_BRIDGE_OK);
    assert(needed == sizeof "Schedule" && !strcmp(copied, "Schedule"));
    if (grid) {
        const cui_id day =
            cui_calendar_day_id(bridge_node(app, calendar)->id, (cui_date){2000, 1, 12});
        const cui_rect cell = cui_bounds(app->ui, day);
        assert(cell.w > 0 && cell.h > 0);
        const float x = cell.x + cell.w / 2, y = cell.y + cell.h / 2;
        assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
        assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
        step_width(app, 724);
        cui_bridge_event_ex event;
        assert(cui_bridge_poll_event_ex(app, &event, copied, sizeof copied, &needed) ==
               CUI_BRIDGE_OK);
        assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == calendar.slot);
        assert(bridge_node(app, calendar)->date_selection.start.day == 12);
        assert(cui_focused(app->ui) == day);
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void reading_reflows_beside_clearable_picker(cui_bridge_kind kind, bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 920,
                                        .height = 490};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node row = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Schedule");
    const cui_bridge_node document = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Release notes");
    const cui_bridge_node pane = nested ? add(app, row, CUI_BRIDGE_COLUMN, "Dates") : row;
    const cui_bridge_node picker = add(app, pane, kind, "Publication");
    const cui_bridge_node tail = add(app, row, CUI_BRIDGE_COLUMN, "Status");
    assert(cui_bridge_set_gap(app, row, 12.5f) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, pane, 12.5f) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, 144) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, picker, 150, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, tail, 48, 32) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document,
                               "Coordinate the review with all contributors. Add the release date "
                               "and describe how partners can preview the upcoming changes.") ==
           CUI_BRIDGE_OK);
    if (nested) {
        const cui_bridge_container_layout_v1 layout = {
            .struct_size = sizeof layout,
            .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
            .padding_left = 9.5f,
            .padding_right = 6.5f,
        };
        assert(cui_bridge_set_container_layout_v1(app, pane, &layout) == CUI_BRIDGE_OK);
    }
    const bool date_time = kind == CUI_BRIDGE_DATE_TIME_PICKER;
    const cui_bridge_node_record *node = bridge_node(app, picker);
    cui_id clear_id;
    if (date_time) {
        const cui_bridge_date_time_picker_config_v1 config = {
            .struct_size = sizeof config,
            .schema_version = CUI_BRIDGE_DATE_TIME_PICKER_CONFIG_VERSION_V1,
            .flags = CUI_BRIDGE_DATE_TIME_CLEANABLE_V1,
            .clear_label = "Clear the planned publication date",
            .clear_label_length = sizeof "Clear the planned publication date" - 1,
        };
        assert(cui_bridge_date_time_picker_configure_v1(app, picker, &config, NULL) ==
               CUI_BRIDGE_OK);
        const cui_bridge_date_time_v1 value = {.date = {2026, 12, 15}, .time = {9, 30, 0}};
        assert(cui_bridge_date_time_picker_set_value_v1(app, picker, &value) == CUI_BRIDGE_OK);
        clear_id = node->date_time->clear_id;
    } else {
        const cui_bridge_date_picker_actions_config_v1 config = {
            .struct_size = sizeof config,
            .schema_version = CUI_BRIDGE_DATE_PICKER_ACTIONS_VERSION_V1,
            .cleanable = 1,
            .clear_label = "Clear the planned publication date",
            .clear_label_length = sizeof "Clear the planned publication date" - 1,
        };
        assert(cui_bridge_date_picker_set_actions_v1(app, picker, &config, NULL) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_date(app, picker, (cui_bridge_date){2026, 12, 15}) == CUI_BRIDGE_OK);
        clear_id = node->date_actions->clear_id;
    }

    const cui_text_view_state *state = &bridge_node(app, document)->text_view->state;
    float clear_width = 0, previous_width = 0;
    for (unsigned pass = 0; pass < 3; ++pass) {
        if (pass == 1) {
            const cui_bridge_text_defaults_v2 typography = {
                .struct_size = sizeof typography,
                .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE,
                .font_size = 22,
            };
            assert(cui_bridge_set_text_defaults_v2(app, pane, &typography) == CUI_BRIDGE_OK);
        } else if (pass == 2) {
            const cui_rect clear = cui_bounds(app->ui, clear_id);
            const float x = clear.x + clear.w * .5f, y = clear.y + clear.h * .5f;
            assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
            assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
        }
        const float width = 920 - 95 * pass;
        step_width(app, width);
        const cui_bridge_rect notes = bounds(app, document), trigger = bounds(app, picker);
        const cui_bridge_rect next = bounds(app, tail);
        const cui_rect clear = cui_bounds(app->ui, clear_id);
        if (pass < 2) {
            assert(clear.w > clear_width && clear.w > trigger.width);
            clear_width = clear.w;
            assert(nested ? clear.y >= trigger.y + trigger.height + 12
                          : fabsf(clear.x - (trigger.x + trigger.width + 12)) < .02f);
        } else {
            assert(clear.w == 0 && cui_focused(app->ui) != clear_id);
            cui_bridge_notification_v1 notice;
            char text[128];
            uint32_t needed;
            const uint32_t mask =
                date_time ? CUI_BRIDGE_VALUE_DATE_TIME_V1 : CUI_BRIDGE_VALUE_DATE_V1;
            assert(cui_bridge_poll_value_notification_v1(app, sizeof notice, mask, &notice, text,
                                                         sizeof text, &needed) == CUI_BRIDGE_OK);
            assert(notice.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
                   notice.legacy.node.slot == picker.slot);
            if (date_time)
                assert(notice.payload_kind == CUI_BRIDGE_PAYLOAD_DATE_TIME &&
                       !notice.payload.date_time.date.year);
            else
                assert(notice.payload_kind == CUI_BRIDGE_PAYLOAD_DATE && !notice.payload.date.year);
            assert(fabsf(notes.width - (previous_width - 95)) < .02f);
        }
        const float occupied = nested ? clear_width + 15 : trigger.width + 12 + clear_width;
        assert(trigger.width == 150 && fabsf(state->viewport.w - notes.width) < .02f);
        const cui_scroll_options scroll = cui_scroll_resolve(
            &app->theme,
            (cui_scroll_options){.width = notes.width, .height = 144, .vertical = true});
        assert(fabsf(state->width - cui_scroll_layout(scroll).viewport.width) < .02f);
        assert(fabsf(notes.width - (width - 32 - 24 - 48 - occupied)) < .02f);
        assert(fabsf(next.x - (notes.x + notes.width + 24 + occupied)) < .02f);
        assert(fabsf(trigger.x - (notes.x + notes.width + 12 + (nested ? 9 : 0))) < .02f);
        previous_width = notes.width;
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void workspace_document_follows_sidebar_width(bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 810,
                                        .height = 420};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node row = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Workspace");
    const cui_bridge_node pane = nested ? add(app, row, CUI_BRIDGE_COLUMN, "Navigation") : row;
    const cui_bridge_node sidebar = add(app, pane, CUI_BRIDGE_SIDEBAR, "Workspace pages");
    const cui_bridge_node projects = add(app, sidebar, CUI_BRIDGE_ITEM, "Projects");
    const cui_bridge_node icon = add(app, projects, CUI_BRIDGE_ICON, "Projects icon");
    const cui_bridge_node notes = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Project notes");
    assert(cui_bridge_set_text(app, projects, "Projects") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, icon, "folder") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 10) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, notes, -1, 160) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, notes,
                               "**Project notes** cover the changes we plan to make this week. "
                               "Review the deployment checklist and update the owners under each "
                               "milestone so team members can find the current status and add "
                               "their comments before Monday's review.") == CUI_BRIDGE_OK);
    if (nested) {
        const cui_bridge_container_layout_v1 layout = {.struct_size = sizeof layout,
                                                       .schema_version =
                                                           CUI_BRIDGE_CONTAINER_LAYOUT_V1,
                                                       .padding_left = 8,
                                                       .padding_right = 11};
        assert(cui_bridge_set_container_layout_v1(app, pane, &layout) == CUI_BRIDGE_OK);
    }

    const cui_id projects_id = bridge_node(app, projects)->id;
    const cui_text_view_state *state = &bridge_node(app, notes)->text_view->state;
    const float viewports[] = {810, 610, 540, 725};
    const float rails[] = {255, 286.5f, 48, 286.5f};
    float previous_height = 0;
    for (unsigned pass = 0; pass < sizeof rails / sizeof rails[0]; ++pass) {
        if (pass == 1) {
            assert(cui_bridge_set_visual_size(app, sidebar, rails[pass], 330) == CUI_BRIDGE_OK);
        } else if (pass == 2) {
            cui_focus(app->ui, projects_id);
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
                   CUI_BRIDGE_OK);
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
                   CUI_BRIDGE_OK);
            assert(cui_bridge_set_open(app, sidebar, 0) == CUI_BRIDGE_OK);
        } else if (pass == 3) {
            assert(cui_bridge_set_open(app, sidebar, 1) == CUI_BRIDGE_OK);
        }
        step_width(app, viewports[pass]);
        const cui_bridge_rect rail = bounds(app, sidebar), text = bounds(app, notes);
        assert(rail.width == rails[pass]);
        assert(text.x == rail.x + rail.width + 10 + (nested ? 11 : 0));
        assert(text.width + rail.width + 10 + (nested ? 19 : 0) == viewports[pass] - 32);
        assert(state->viewport.w == text.width);
        const cui_scroll_options scroll = cui_scroll_resolve(
            &app->theme,
            (cui_scroll_options){.width = text.width, .height = 160, .vertical = true});
        assert(state->width == cui_scroll_layout(scroll).viewport.width);
        if (pass == 1)
            assert(state->height > previous_height);
        else if (pass == 2)
            assert(state->height < previous_height);
        previous_height = state->height;
        if (pass == 2) {
            cui_bridge_event_ex event;
            char data[32];
            uint32_t needed;
            assert(cui_bridge_poll_event_ex(app, &event, data, sizeof data, &needed) ==
                   CUI_BRIDGE_OK);
            assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == sidebar.slot);
            assert(cui_bridge_poll_event_ex(app, &event, data, sizeof data, &needed) ==
                   CUI_BRIDGE_OK);
            assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == projects.slot);
        }
        if (pass >= 2) {
            cui_bridge_node selected;
            assert(cui_bridge_get_selected(app, sidebar, &selected) == CUI_BRIDGE_OK);
            assert(selected.slot == projects.slot && selected.generation == projects.generation);
            assert(cui_focused(app->ui) == projects_id);
        }
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void reading_reflows_beside_color_picker(bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 850,
                                        .height = 640};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    app->theme.padding = 9.75f;
    const cui_bridge_node row = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Appearance");
    const cui_bridge_node document = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Guide");
    const cui_bridge_node pane = nested ? add(app, row, CUI_BRIDGE_COLUMN, "Colors") : row;
    const cui_bridge_node picker = add(app, pane, CUI_BRIDGE_COLOR_PICKER, "Accent");
    assert(cui_bridge_set_gap(app, row, 10) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, 150) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document,
                               "**Review** the workspace color palette with your team. Use accent "
                               "colors to identify important controls in workspace settings. "
                               "Keep the rest of the palette muted so that actionable items "
                               "remain easy to recognize in both light and dark themes.") ==
           CUI_BRIDGE_OK);
    const uint32_t initial_color = UINT32_C(0x158a72ff);
    const uint32_t changed_color = UINT32_C(0x168a72ff);
    assert(cui_bridge_set_color_rgba(app, picker, initial_color) == CUI_BRIDGE_OK);
    if (nested) {
        const cui_bridge_container_layout_v1 layout = {.struct_size = sizeof layout,
                                                       .schema_version =
                                                           CUI_BRIDGE_CONTAINER_LAYOUT_V1,
                                                       .padding_left = 7,
                                                       .padding_right = 9};
        assert(cui_bridge_set_container_layout_v1(app, pane, &layout) == CUI_BRIDGE_OK);
    }

    const cui_id red = cui_color_part_id(bridge_node(app, picker)->id, 20);
    const cui_text_view_state *state = &bridge_node(app, document)->text_view->state;
    const float viewports[] = {850, 650, 715, 685, 735};
    const float expected[] = {258, 205.5f, 187.5f, 187.5f, 258};
    float initial_height = 0;
    for (unsigned pass = 0; pass < sizeof viewports / sizeof viewports[0]; ++pass) {
        if (pass == 1) {
            cui_focus(app->ui, red);
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_RIGHT, 0, 0) ==
                   CUI_BRIDGE_OK);
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_RIGHT, 0, 0) ==
                   CUI_BRIDGE_OK);
            assert(cui_bridge_set_visual_size(app, picker, 187.5f, 0) == CUI_BRIDGE_OK);
        } else if (pass == 2) {
            const cui_bridge_color_picker_popup_config_v1 popup = {
                .struct_size = sizeof popup, .flags = CUI_BRIDGE_COLOR_PICKER_POPUP_CAPTURE_V1};
            assert(cui_bridge_color_picker_set_popup_v1(app, picker, &popup) == CUI_BRIDGE_OK);
        } else if (pass == 3) {
            const cui_bridge_rect trigger = bounds(app, picker);
            const float x = trigger.x + trigger.width / 2, y = trigger.y + trigger.height / 2;
            assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
            assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
        } else if (pass == 4) {
            assert(cui_bridge_color_picker_set_popup_v1(app, picker, NULL) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_visual_size(app, picker, 90, 0) == CUI_BRIDGE_OK);
            app->theme.font_size = 96;
        }
        step_width(app, viewports[pass]);
        const cui_bridge_rect text = bounds(app, document), control = bounds(app, picker);
        assert(fabsf(control.width - expected[pass]) < .02f);
        assert(fabsf(text.width + control.width + 10 + (nested ? 16 : 0) - (viewports[pass] - 32)) <
               .02f);
        assert(fabsf(control.x - (text.x + text.width + 10 + (nested ? 7 : 0))) < .02f);
        assert(fabsf(state->viewport.w - text.width) < .02f);
        const cui_scroll_options scroll = cui_scroll_resolve(
            &app->theme,
            (cui_scroll_options){.width = text.width, .height = 150, .vertical = true});
        assert(fabsf(state->width - cui_scroll_layout(scroll).viewport.width) < .02f);
        if (!pass)
            initial_height = state->height;
        if (pass == 1 || pass == 3) {
            cui_bridge_notification_v1 notice;
            char data[32];
            uint32_t needed;
            const uint32_t mask =
                CUI_BRIDGE_VALUE_COLOR_RGBA_V1 | CUI_BRIDGE_VALUE_COLOR_PICKER_POPUP_V1;
            assert(cui_bridge_poll_value_notification_v1(app, sizeof notice, mask, &notice, data,
                                                         sizeof data, &needed) == CUI_BRIDGE_OK);
            assert(notice.node.slot == picker.slot);
            if (pass == 1) {
                assert(state->height > initial_height && cui_focused(app->ui) == red);
                assert(notice.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
                       notice.payload_kind == CUI_BRIDGE_PAYLOAD_COLOR_RGBA &&
                       notice.payload.color_rgba == changed_color);
            } else {
                assert(notice.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE &&
                       notice.payload_kind == CUI_BRIDGE_PAYLOAD_COLOR_PICKER_POPUP);
                assert(notice.payload.color_picker_popup.open &&
                       notice.payload.color_picker_popup.reason ==
                           CUI_BRIDGE_COLOR_PICKER_POPUP_TRIGGER_V1);
            }
        }
        uint32_t value;
        assert(cui_bridge_get_color_rgba(app, picker, &value) == CUI_BRIDGE_OK);
        assert(value == (pass ? changed_color : initial_color));
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void reading_reflows_beside_otp(bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 880,
                                        .height = 430};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    app->theme.font_size = 15;
    const cui_bridge_node row = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Account setup");
    const cui_bridge_node document = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Instructions");
    const cui_bridge_node pane = nested ? add(app, row, CUI_BRIDGE_COLUMN, "Code entry") : row;
    const cui_bridge_node code = add(app, pane, CUI_BRIDGE_OTP_INPUT, "Verification code");
    assert(cui_bridge_set_gap(app, row, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, 128) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document,
                               "Open your authenticator and enter the latest verification code. "
                               "Keep this window open until your account has been verified.") ==
           CUI_BRIDGE_OK);
    if (nested) {
        const cui_bridge_container_layout_v1 layout = {.struct_size = sizeof layout,
                                                       .schema_version =
                                                           CUI_BRIDGE_CONTAINER_LAYOUT_V1,
                                                       .padding_left = 9.5f,
                                                       .padding_right = 6.5f};
        assert(cui_bridge_set_container_layout_v1(app, pane, &layout) == CUI_BRIDGE_OK);
    }
    const cui_id code_id = bridge_node(app, code)->id;
    const cui_text_view_state *state = &bridge_node(app, document)->text_view->state;
    const float widths[] = {880, 620, 675};
    const float control_widths[] = {228, 392, 328.5f};
    float initial_height = 0;
    for (unsigned pass = 0; pass < 3; ++pass) {
        if (pass == 1) {
            cui_focus(app->ui, code_id);
            assert(cui_bridge_set_design_size(app, code, CUI_BRIDGE_SIZE_2XL) == CUI_BRIDGE_OK);
            assert(cui_bridge_queue_text(app, "7") == CUI_BRIDGE_OK);
        }
        if (pass == 2)
            assert(cui_bridge_set_total(app, code, 5) == CUI_BRIDGE_OK);
        step_width(app, widths[pass]);
        const cui_bridge_rect text = bounds(app, document), control = bounds(app, code);
        assert(control.width == control_widths[pass]);
        assert(text.width == widths[pass] - 32 - 12 - (nested ? 15 : 0) - control.width);
        assert(control.x == text.x + text.width + 12 + (nested ? 9 : 0));
        assert(state->viewport.w == text.width);
        if (!pass)
            initial_height = state->height;
        if (pass == 1) {
            assert(state->height > initial_height && cui_focused(app->ui) == code_id);
            cui_bridge_event_ex event;
            char copied[24];
            uint32_t needed;
            assert(cui_bridge_poll_event_ex(app, &event, copied, sizeof copied, &needed) ==
                   CUI_BRIDGE_OK);
            assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == code.slot);
            assert(needed == sizeof "7" && !strcmp(copied, "7"));
        }
        empty(app);
    }
    assert(!strcmp(cui_otp_value(&bridge_node(app, code)->otp_state).data, "7"));
    cui_bridge_destroy(app);
}

static void reading_reflows_beside_rating(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 720,
                                        .height = 400};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    app->theme.font_size = 15;
    const cui_bridge_node row = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Feedback");
    const cui_bridge_node document = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Instructions");
    const cui_bridge_node rating = add(app, row, CUI_BRIDGE_RATING, "Rate the release");
    assert(cui_bridge_set_gap(app, row, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, 128) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document,
                               "Choose a rating after you have reviewed the release notes. "
                               "Add any problems you noticed to the feedback form before you "
                               "close this window.") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, rating, 3) == CUI_BRIDGE_OK);
    const cui_id rating_id = bridge_node(app, rating)->id;
    const cui_id strip = cui_numeric_part_id(rating_id, 0);
    const cui_id clear = cui_numeric_part_id(rating_id, 1);
    const cui_text_view_state *state = &bridge_node(app, document)->text_view->state;
    step_width(app, 720);
    const cui_bridge_rect wide = bounds(app, document);
    assert(bounds(app, rating).width == 180 && wide.width == 496);
    assert(state->viewport.w == wide.width);
    const float initial_height = state->height;

    cui_bridge_rating_config_v1 config = {.struct_size = sizeof config,
                                          .schema_version = 1,
                                          .flags = CUI_BRIDGE_RATING_CLEARABLE_V1,
                                          .design_size = CUI_BRIDGE_SIZE_LG,
                                          .width = 236};
    assert(cui_bridge_rating_configure_v1(app, rating, &config) == CUI_BRIDGE_OK);
    step_width(app, 602);
    const cui_rect occupied = cui_bounds(app->ui, strip), button = cui_bounds(app->ui, clear);
    const cui_bridge_rect narrow = bounds(app, document);
    assert(bounds(app, rating).width == 236 && button.w > 0);
    assert(fabsf(button.x + button.w - occupied.x - occupied.w) < .02f);
    assert(fabsf(narrow.width + occupied.w + 12 - (602 - 32)) < .02f);
    assert(fabsf(occupied.x - narrow.x - narrow.width - 12) < .02f);
    assert(fabsf(state->viewport.w - narrow.width) < .02f && state->height > initial_height);
    empty(app);

    cui_focus(app->ui, clear);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, 560);
    const cui_bridge_rect resized = bounds(app, document);
    assert(fabsf(resized.width + occupied.w + 12 - (560 - 32)) < .02f);
    assert(fabsf(state->viewport.w - resized.width) < .02f);
    assert(fabsf(cui_bounds(app->ui, strip).w - occupied.w) < .02f);
    assert(cui_focused(app->ui) == rating_id);
    cui_bridge_event_ex event;
    char payload[16];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == rating.slot &&
           event.value == 0);
    empty(app);

    config.design_size = CUI_BRIDGE_SIZE_BASE;
    config.width = 0;
    assert(cui_bridge_rating_configure_v1(app, rating, &config) == CUI_BRIDGE_OK);
    step_width(app, 560);
    const cui_bridge_rect automatic = bounds(app, document);
    assert(bounds(app, rating).width == 150 && automatic.width > resized.width);
    assert(fabsf(automatic.width + cui_bounds(app->ui, strip).w + 12 - (560 - 32)) < .02f);
    assert(fabsf(state->viewport.w - automatic.width) < .02f && cui_focused(app->ui) == rating_id);
    empty(app);
    cui_bridge_destroy(app);
}

static void numeric_controls_reserve_height(bool rows, bool trailing) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 660,
                                        .height = 595};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    app->theme.padding = 9.75f;
    app->theme.gap = 7.5f;
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Mixer");
    cui_bridge_node notes, sections[4];
    if (trailing)
        notes = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Notes");
    const char *names[] = {"Volume", "Range", "Fader", "Rating"};
    const char *row_names[] = {"Volume row", "Range row", "Fader row", "Rating row"};
    for (unsigned i = 0; i < sizeof sections / sizeof *sections; ++i) {
        sections[i] = rows ? add(app, root, CUI_BRIDGE_ROW, row_names[i]) : root;
        if (rows)
            assert(cui_bridge_set_visual_size(app, sections[i], -1, 0) == CUI_BRIDGE_OK);
    }
    const cui_bridge_node volume = add(app, sections[0], CUI_BRIDGE_SLIDER, names[0]);
    const cui_bridge_slider_queue_options_v1 queue = {sizeof queue, 1, 64, 0};
    assert(cui_bridge_slider_queue_enable_v1(app, sizeof queue, &queue) == CUI_BRIDGE_OK);
    cui_bridge_slider_config_v1 spec = {
        .struct_size = sizeof spec,
        .schema_version = 1,
        .flags = CUI_BRIDGE_SLIDER_REDUCED_MOTION,
        .source_generation = 1,
        .domain = {0, 100, 5, CUI_BRIDGE_SLIDER_LINEAR, 0},
        .layout = rows ? CUI_BRIDGE_SLIDER_PARENT : CUI_BRIDGE_SLIDER_FIXED,
        .rem = 12,
        .length = rows ? 0 : 169,
    };
    const cui_bridge_slider_value_v1 interval = {CUI_BRIDGE_SLIDER_RANGE, 0, 20, 70};
    cui_bridge_node range, fader;
    assert(cui_bridge_slider_model_create_v1(app, sections[1], names[1], sizeof spec, &spec,
                                             sizeof interval, &interval, &range) == CUI_BRIDGE_OK);
    if (rows) {
        const cui_bridge_node meter = add(app, sections[1], CUI_BRIDGE_ROW, "Meter");
        assert(cui_bridge_set_visual_size(app, meter, 104, 12) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, sections[1], 8) == CUI_BRIDGE_OK);
    }
    spec.orientation = CUI_BRIDGE_SLIDER_VERTICAL;
    spec.layout = CUI_BRIDGE_SLIDER_FIXED;
    spec.length = 123;
    assert(cui_bridge_slider_model_create_v1(app, sections[2], names[2], sizeof spec, &spec,
                                             sizeof interval, &interval, &fader) == CUI_BRIDGE_OK);
    const cui_bridge_node rating = add(app, sections[3], CUI_BRIDGE_RATING, names[3]);
    if (!trailing)
        notes = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Notes");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Status");
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, notes, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 28) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, notes, "## Preview") == CUI_BRIDGE_OK);
    assert(
        cui_bridge_set_text(app, volume, "Playback volume for the review mix and monitor feed") ==
        CUI_BRIDGE_OK);
    assert(cui_bridge_set_range(app, volume, 0, 100, 5) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, volume, 20) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, rating, 3) == CUI_BRIDGE_OK);
    const cui_id volume_id = bridge_node(app, volume)->id, rating_id = bridge_node(app, rating)->id;
    const cui_id clear = cui_numeric_part_id(rating_id, 1);
    const cui_id strip = cui_numeric_part_id(rating_id, 0);
    const cui_bridge_node controls[] = {volume, range, fader, rating};
    for (unsigned phase = 0; phase < 3; ++phase) {
        if (phase == 1) {
            const cui_bridge_text_defaults_v2 style = {
                .struct_size = sizeof style,
                .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                .fields = CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
                .line_height = 56};
            assert(cui_bridge_set_text_defaults_v2(app, sections[0], &style) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_design_size(app, range, CUI_BRIDGE_SIZE_XL) == CUI_BRIDGE_OK);
            spec.length = 92.5f;
            assert(cui_bridge_slider_model_configure_v1(app, fader, sizeof spec, &spec,
                                                        sizeof interval,
                                                        &interval) == CUI_BRIDGE_OK);
            const cui_bridge_rating_config_v1 paint = {.struct_size = sizeof paint,
                                                       .schema_version = 1,
                                                       .flags = CUI_BRIDGE_RATING_CLEARABLE_V1,
                                                       .design_size = CUI_BRIDGE_SIZE_SM,
                                                       .width = 24};
            assert(cui_bridge_rating_configure_v1(app, rating, &paint) == CUI_BRIDGE_OK);
            cui_focus(app->ui, volume_id);
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_RIGHT, 0, 0) ==
                   CUI_BRIDGE_OK);
        } else if (phase == 2) {
            assert(cui_bridge_set_visual_size(app, volume, -1, 0) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_design_size(app, volume, CUI_BRIDGE_SIZE_LG) == CUI_BRIDGE_OK);
            cui_focus(app->ui, clear);
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
                   CUI_BRIDGE_OK);
        }
        app->height = options.height - phase * 29;
        step_width(app, 660 - phase * 37);
        float occupied = 0;
        for (unsigned i = 0; i < sizeof controls / sizeof *controls; ++i)
            occupied += rows ? bounds(app, sections[i]).height : bounds(app, controls[i]).height;
        const cui_bridge_rect document = bounds(app, notes), bottom = bounds(app, footer);
        if (fabsf(document.height + occupied + bottom.height + 40 - (app->height - 32)) >= .02f)
            fprintf(stderr,
                    "Numeric controls phase %u, rows %d, trailing %d: controls %.2f, "
                    "document %.2f\n",
                    phase, rows, trailing, occupied, document.height);
        assert(document.height > 0);
        assert(fabsf(document.height + occupied + bottom.height + 40 - (app->height - 32)) < .02f);
        assert(fabsf(bottom.y + bottom.height - (app->height - 16)) < .02f);
        const cui_bridge_rect threshold = bounds(app, volume);
        const cui_rect track = cui_bounds(app->ui, cui_slider_track_id(volume_id));
        const cui_rect stars = cui_bounds(app->ui, strip);
        assert(fabsf(bounds(app, fader).height - spec.length) < .02f);
        assert(fabsf(stars.h - bounds(app, rating).height) < .02f);
        if (!phase) {
            assert(threshold.height > track.h + 2 * 9 + 7 + app->theme.font_size * 1.3f);
            assert(fabsf(bounds(app, range).height - 18) < .02f);
        } else {
            cui_design_metrics design;
            if (phase == 1) {
                const float lines = (threshold.height - track.h - 2 * 9 - 7) / 56;
                assert(threshold.width == 260 && lines > 1);
                assert(fabsf(lines - roundf(lines)) < .02f);
            } else {
                assert(cui_design_measure(CUI_DESIGN_LG, app->theme.font_size / 16, &design));
                const float expected =
                    56 + track.h + truncf(design.gap) + 2 * truncf(design.padding_x);
                assert(fabsf(threshold.height - expected) < .02f);
                assert(fabsf(threshold.width - (app->width - 32)) < .02f);
            }
            assert(cui_design_measure(CUI_DESIGN_XL, app->theme.font_size / 16, &design));
            assert(fabsf(bounds(app, range).height - 1.5f * design.indicator_size) < .02f);
            assert(bounds(app, range).height > 18);
            assert(cui_bounds(app->ui, clear).w > 0);
            cui_bridge_event_ex event;
            char payload[16];
            uint32_t needed;
            assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
                   CUI_BRIDGE_OK);
            assert(event.type == CUI_BRIDGE_EVENT_CHANGE);
            assert(event.node.slot == (phase == 1 ? volume.slot : rating.slot));
            assert(event.value == (phase == 1 ? 25 : 0));
            assert(cui_focused(app->ui) == (phase == 1 ? volume_id : rating_id));
        }
        empty(app);
    }
    if (rows) {
        step_width(app, 144);
        cui_bridge_rect thumb;
        assert(cui_bridge_slider_model_part_bounds_v1(app, range, CUI_BRIDGE_SLIDER_END_THUMB,
                                                      &thumb) == CUI_BRIDGE_EMPTY);
        assert(fabsf(bounds(app, sections[1]).height - 12) < .02f);
        assert(fabsf(bounds(app, footer).y + 28 - (app->height - 16)) < .02f);
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void reading_shares_height_with_vertical_slider(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 540,
                                        .height = 440};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node column = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Monitor");
    const cui_bridge_node text = add(app, column, CUI_BRIDGE_TEXT_VIEW, "Notes");
    const cui_bridge_slider_queue_options_v1 queue = {sizeof queue, 1, 64, 0};
    assert(cui_bridge_slider_queue_enable_v1(app, sizeof queue, &queue) == CUI_BRIDGE_OK);
    const cui_bridge_slider_config_v1 spec = {
        .struct_size = sizeof spec,
        .schema_version = 1,
        .orientation = CUI_BRIDGE_SLIDER_VERTICAL,
        .flags = CUI_BRIDGE_SLIDER_REQUESTS | CUI_BRIDGE_SLIDER_REDUCED_MOTION,
        .source_generation = 1,
        .domain = {0, 100, 5, CUI_BRIDGE_SLIDER_LINEAR, 0},
        .layout = CUI_BRIDGE_SLIDER_PARENT,
        .rem = 18,
    };
    const cui_bridge_slider_value_v1 value = {CUI_BRIDGE_SLIDER_SINGLE, 0, 0, 65};
    cui_bridge_node slider;
    assert(cui_bridge_slider_model_create_v1(app, column, "Level", sizeof spec, &spec, sizeof value,
                                             &value, &slider) == CUI_BRIDGE_OK);
    const cui_bridge_node footer = add(app, column, CUI_BRIDGE_ROW, "Status");
    assert(cui_bridge_set_gap(app, column, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, text, "Preview notes") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, text, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 24) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(fabsf(bounds(app, slider).height - 184) < .02f);
    assert(fabsf(bounds(app, text).height - 184) < .02f);

    app->height = 352;
    step_width(app, 490);
    const cui_bridge_rect fader = bounds(app, slider), doc = bounds(app, text);
    assert(fabsf(fader.height - 140) < .02f && fabsf(doc.height - 140) < .02f);
    assert(fabsf(fader.y - doc.y - doc.height - 8) < .02f);
    assert(fabsf(bounds(app, footer).y + 24 - (app->height - 16)) < .02f);
    cui_bridge_rect thumb;
    assert(cui_bridge_slider_model_part_bounds_v1(app, slider, CUI_BRIDGE_SLIDER_END_THUMB,
                                                  &thumb) == CUI_BRIDGE_OK);
    const float x = thumb.x + thumb.width / 2, y = thumb.y + thumb.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    step_width(app, 490);
    cui_bridge_slider_request_v1 request;
    assert(cui_bridge_poll_slider_request_v1(app, sizeof request, &request) == CUI_BRIDGE_OK);
    assert(request.phase == CUI_BRIDGE_SLIDER_BEGIN && request.receipt.node.slot == slider.slot);
    const cui_bridge_slider_receipt_v1 receipt = request.receipt;
    while (cui_bridge_poll_slider_request_v1(app, sizeof request, &request) == CUI_BRIDGE_OK)
        assert(request.phase == CUI_BRIDGE_SLIDER_UPDATE);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    app->height = 72;
    step_width(app, 490);
    assert(cui_bridge_slider_model_part_bounds_v1(app, slider, CUI_BRIDGE_SLIDER_END_THUMB,
                                                  &thumb) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_accept_slider_request_v1(app, sizeof receipt, &receipt, sizeof value,
                                               &value) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_poll_slider_request_v1(app, sizeof request, &request) == CUI_BRIDGE_EMPTY);

    app->height = options.height;
    step_width(app, options.width);
    assert(fabsf(bounds(app, slider).height - 184) < .02f);
    assert(cui_bridge_poll_slider_request_v1(app, sizeof request, &request) == CUI_BRIDGE_OK);
    assert(request.phase == CUI_BRIDGE_SLIDER_CANCEL &&
           request.reason == CUI_BRIDGE_SLIDER_REASON_OMITTED);
    assert(cui_bridge_poll_slider_request_v1(app, sizeof request, &request) == CUI_BRIDGE_EMPTY);
    empty(app);
    cui_bridge_destroy(app);
}

static void vertical_slider_fits_above_growing_editor(bool stacked) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 544,
                                        .height = 440};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_slider_queue_options_v1 queue = {sizeof queue, 1, 64, 0};
    assert(cui_bridge_slider_queue_enable_v1(app, sizeof queue, &queue) == CUI_BRIDGE_OK);
    const cui_bridge_slider_config_v1 spec = {
        .struct_size = sizeof spec,
        .schema_version = 1,
        .orientation = CUI_BRIDGE_SLIDER_VERTICAL,
        .flags = CUI_BRIDGE_SLIDER_REQUESTS | CUI_BRIDGE_SLIDER_REDUCED_MOTION,
        .source_generation = 1,
        .domain = {0, 100, 5, CUI_BRIDGE_SLIDER_LINEAR, 0},
        .layout = CUI_BRIDGE_SLIDER_PARENT,
        .rem = 18,
    };
    const cui_bridge_slider_value_v1 value = {CUI_BRIDGE_SLIDER_RANGE, 0, 25, 75};
    cui_bridge_node slider, document = {0};
    assert(cui_bridge_slider_model_create_v1(app, root, "Levels", sizeof spec, &spec, sizeof value,
                                             &value, &slider) == CUI_BRIDGE_OK);
    if (stacked) {
        document = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Notes");
        assert(cui_bridge_set_visual_size(app, document, -1, -1) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, document, "Current levels") == CUI_BRIDGE_OK);
    }
    const cui_bridge_node editor = add(app, root, CUI_BRIDGE_TEXTAREA, "Reply");
    cui_bridge_node peer = {0};
    cui_id peer_target = 0;
    if (stacked) {
        cui_bridge_slider_config_v1 fixed = spec;
        fixed.orientation = CUI_BRIDGE_SLIDER_HORIZONTAL;
        fixed.layout = CUI_BRIDGE_SLIDER_FIXED;
        fixed.length = 120;
        assert(cui_bridge_slider_model_create_v1(app, root, "Monitor", sizeof fixed, &fixed,
                                                 sizeof value, &value, &peer) == CUI_BRIDGE_OK);
        peer_target = cui_base_slider_model_part_id_v1(bridge_node(app, peer)->id,
                                                       CUI_SLIDER_MODEL_END_THUMB);
    }
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Footer");
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .width = -1,
                                                  .min_rows = 1,
                                                  .max_rows = 6,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1};
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 32) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, editor, "Reply") == CUI_BRIDGE_OK);
    assert(cui_bridge_textarea_configure_layout_v1(app, editor, &layout) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const float before = bounds(app, slider).height;
    const float editor_before = bounds(app, editor).height;
    const cui_bridge_node_record *edit = bridge_node(app, editor);
    assert(cui_edit_select(edit->edit, strlen("Reply"), strlen("Reply")) == CUI_EDIT_OK);
    cui_focus(app->ui, edit->id);
    const char *addition = "\nOne\nTwo\nThree";
    assert(cui_bridge_queue_text(app, addition) == CUI_BRIDGE_OK);
    step_width(app, options.width);

    const cui_bridge_rect draft = bounds(app, editor);
    const cui_bridge_rect fader = bounds(app, slider);
    const float growth = draft.height - editor_before;
    assert(growth > 0 && cui_focused(app->ui) == edit->id);
    assert(fabsf(fader.height - (before - growth / (stacked ? 2 : 1))) < .02f);
    assert(fabsf(bounds(app, footer).y + 32 - (app->height - 16)) < .02f);
    if (stacked) {
        const cui_bridge_rect reading = bounds(app, document);
        assert(fabsf(reading.height - fader.height) < .02f);
        assert(fabsf(reading.y - (fader.y + fader.height + 8)) < .02f);
        assert(fabsf(draft.y - (reading.y + reading.height + 8)) < .02f);
    } else
        assert(fabsf(draft.y - (fader.y + fader.height + 8)) < .02f);

    cui_bridge_rect track, start, end;
    assert(cui_bridge_slider_model_part_bounds_v1(app, slider, CUI_BRIDGE_SLIDER_TRACK, &track) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_slider_model_part_bounds_v1(app, slider, CUI_BRIDGE_SLIDER_START_THUMB,
                                                  &start) == CUI_BRIDGE_OK);
    assert(cui_bridge_slider_model_part_bounds_v1(app, slider, CUI_BRIDGE_SLIDER_END_THUMB, &end) ==
           CUI_BRIDGE_OK);
    assert(fabsf(track.height - fader.height) < .02f);
    assert(fabsf(start.y - end.y - track.height / 2) < .02f);
    cui_bridge_event_ex event;
    char text[64];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(text, "Reply\nOne\nTwo\nThree"));
    empty(app);

    /* Leave enough room for a drag with a one-line draft, then grow the
     * editor past that budget in the same frame as a pointer release. */
    assert(cui_bridge_set_text(app, editor, "Reply") == CUI_BRIDGE_OK);
    app->height = options.height - before * (stacked ? 2 : 1) + growth - 2;
    step_width(app, options.width);
    assert(cui_bridge_slider_model_part_bounds_v1(app, slider, CUI_BRIDGE_SLIDER_END_THUMB, &end) ==
           CUI_BRIDGE_OK);
    const float x = end.x + end.width / 2, y = end.y + end.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(cui_edit_select(edit->edit, strlen("Reply"), strlen("Reply")) == CUI_EDIT_OK);
    cui_focus(app->ui, edit->id);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y + 6) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, addition) == CUI_BRIDGE_OK);
    if (stacked)
        assert(cui_queue_accessibility_action(app->ui, peer_target, CUI_ACCESSIBILITY_INCREMENT));
    step_width(app, options.width);

    assert(cui_bridge_slider_model_part_bounds_v1(app, slider, CUI_BRIDGE_SLIDER_END_THUMB, &end) ==
           CUI_BRIDGE_EMPTY);
    cui_bridge_slider_presentation_v1 presentation;
    assert(cui_bridge_slider_model_get_presentation_v1(app, slider, sizeof presentation,
                                                       &presentation) == CUI_BRIDGE_EMPTY);
    const cui_id slider_id = bridge_node(app, slider)->id;
    const cui_id target = cui_base_slider_model_part_id_v1(slider_id, CUI_SLIDER_MODEL_END_THUMB);
    size_t semantic_count;
    const cui_semantic *semantics = cui_semantics(app->ui, &semantic_count);
    for (size_t i = 0; i < semantic_count; ++i)
        assert(semantics[i].id != slider_id && semantics[i].id != target);
    assert(!cui_accessibility_action_supported(app->ui, target, CUI_ACCESSIBILITY_INCREMENT));
    assert(!cui_pressed(app->ui, target) && cui_focused(app->ui) == edit->id);
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot);
    empty(app);

    /* Records from the earlier visible frame stay readable, but only
     * a slider admitted in the latest paint can authorize acceptance. */
    cui_bridge_slider_request_v1 request;
    assert(cui_bridge_poll_slider_request_v1(app, sizeof request, &request) == CUI_BRIDGE_OK);
    assert(request.phase == CUI_BRIDGE_SLIDER_BEGIN && request.receipt.node.slot == slider.slot);
    const cui_bridge_slider_receipt_v1 receipt = request.receipt;
    while ((status = cui_bridge_poll_slider_request_v1(app, sizeof request, &request)) ==
               CUI_BRIDGE_OK &&
           request.receipt.node.slot == slider.slot) {
        assert(request.phase == CUI_BRIDGE_SLIDER_UPDATE &&
               request.receipt.submission_frame == receipt.submission_frame);
    }
    if (stacked) {
        assert(status == CUI_BRIDGE_OK && request.receipt.node.slot == peer.slot);
        assert(request.phase == CUI_BRIDGE_SLIDER_BEGIN);
        assert(cui_bridge_poll_slider_request_v1(app, sizeof request, &request) == CUI_BRIDGE_OK);
        assert(request.receipt.node.slot == peer.slot);
        assert(request.phase == CUI_BRIDGE_SLIDER_UPDATE && request.requested.end == 80);
        assert(cui_bridge_poll_slider_request_v1(app, sizeof request, &request) == CUI_BRIDGE_OK);
        assert(request.phase == CUI_BRIDGE_SLIDER_COMMIT && request.receipt.node.slot == peer.slot);
        assert(cui_bridge_accept_slider_request_v1(app, sizeof request.receipt, &request.receipt,
                                                   sizeof request.requested,
                                                   &request.requested) == CUI_BRIDGE_OK);
        status = cui_bridge_poll_slider_request_v1(app, sizeof request, &request);
    }
    assert(status == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_accept_slider_request_v1(app, sizeof receipt, &receipt, sizeof value,
                                               &value) == CUI_BRIDGE_INVALID_STATE);

    assert(cui_edit_select(edit->edit, strlen("Reply"), strlen("Reply") + strlen(addition)) ==
           CUI_EDIT_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_BACKSPACE, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(cui_bridge_slider_model_part_bounds_v1(app, slider, CUI_BRIDGE_SLIDER_TRACK, &track) ==
           CUI_BRIDGE_OK);
    assert(fabsf(track.height - (growth - 2) / (stacked ? 2 : 1)) < .02f);
    assert(cui_focused(app->ui) == edit->id);
    assert(cui_accessibility_action_supported(app->ui, target, CUI_ACCESSIBILITY_INCREMENT));
    assert(cui_bridge_poll_slider_request_v1(app, sizeof request, &request) == CUI_BRIDGE_OK);
    assert(request.phase == CUI_BRIDGE_SLIDER_CANCEL &&
           request.reason == CUI_BRIDGE_SLIDER_REASON_OMITTED);
    assert(cui_bridge_poll_slider_request_v1(app, sizeof request, &request) == CUI_BRIDGE_EMPTY);
    cui_bridge_slider_value_v1 current;
    assert(cui_bridge_slider_model_get_value_v1(app, slider, sizeof current, &current) ==
           CUI_BRIDGE_OK);
    assert(current.start == value.start && current.end == value.end);
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(text, "Reply"));
    empty(app);
    cui_bridge_destroy(app);
}

static void reading_shares_width_with_stepper(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 780,
                                        .height = 420};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node row = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Release");
    const cui_bridge_node document = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Instructions");
    const cui_bridge_node steps = add(app, row, CUI_BRIDGE_STEPPER, "Progress");
    const cui_bridge_node first = add(app, steps, CUI_BRIDGE_ITEM, "Draft");
    const cui_bridge_node second = add(app, steps, CUI_BRIDGE_ITEM, "Review");
    const cui_bridge_node notes = add(app, row, CUI_BRIDGE_COLUMN, "Notes");
    assert(cui_bridge_set_gap(app, row, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, 160) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, notes, 96, 40) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document,
                               "Review every entry in the publishing checklist and confirm that "
                               "the links work before asking for approval.") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, first, "Prepare the draft") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, second, "Review the publishing schedule") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, second,
                                      "Read the full checklist before activating the release "
                                      "review.") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_selected(app, steps, first) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_stepper_centered_fill_v1(app, steps, 0, 0, 280, 0) == CUI_BRIDGE_OK);
    const cui_id id = bridge_node(app, steps)->id;
    const cui_id draft = cui_numeric_part_id(id, 1), review = cui_numeric_part_id(id, 2);
    const cui_text_view_state *state = &bridge_node(app, document)->text_view->state;

    step_width(app, 780);
    const cui_bridge_rect wide = bounds(app, document), fixed = bounds(app, steps);
    assert(wide.width == 348 && fixed.width == 280 && state->viewport.w == wide.width);
    assert(fixed.x == wide.x + wide.width + 12 &&
           bounds(app, notes).x == fixed.x + fixed.width + 12);
    const float initial_height = state->height;

    assert(cui_bridge_set_stepper_centered_fill_v1(app, steps, 0, 0, 0, 0) == CUI_BRIDGE_OK);
    cui_focus(app->ui, review);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, 520);
    const cui_bridge_rect narrow = bounds(app, document), shared = bounds(app, steps);
    assert(narrow.width == 184 && shared.width == 184 && state->viewport.w == narrow.width);
    assert(shared.x == narrow.x + narrow.width + 12 &&
           bounds(app, notes).x == shared.x + shared.width + 12);
    assert(shared.height > fixed.height && state->height > initial_height);
    assert(cui_bounds(app->ui, review).w == 88 && cui_focused(app->ui) == review);
    cui_bridge_notification_v1 notice;
    char payload[16];
    uint32_t needed;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof notice, CUI_BRIDGE_VALUE_SELECTION_V1,
                                                 &notice, payload, sizeof payload,
                                                 &needed) == CUI_BRIDGE_OK);
    assert(notice.kind == CUI_BRIDGE_NOTIFY_CHANGE && notice.node_kind == CUI_BRIDGE_STEPPER &&
           notice.node.slot == steps.slot && notice.payload_kind == CUI_BRIDGE_PAYLOAD_SELECTION);
    assert(notice.payload.selected.slot == second.slot &&
           notice.payload.selected.generation == second.generation);
    empty(app);

    cui_focus(app->ui, draft);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, 152);
    cui_bridge_rect omitted;
    assert(cui_bridge_node_bounds(app, steps, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_numeric_part_bounds(app, steps, 1, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_bounds(app, document, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_focused(app->ui) != draft);
    empty(app);
    step_width(app, 748);
    assert(bounds(app, steps).width == 298 && state->viewport.w == 298);
    cui_bridge_node selected;
    assert(cui_bridge_get_selected(app, steps, &selected) == CUI_BRIDGE_OK);
    assert(selected.slot == second.slot && selected.generation == second.generation);
    empty(app);

    assert(cui_bridge_set_stepper_wrapped_fill_v1(app, steps, 1, 0, 0, 0) == CUI_BRIDGE_OK);
    step_width(app, 500);
    assert(bounds(app, steps).width == 174 && state->viewport.w == 174);
    assert(cui_bounds(app->ui, review).y > cui_bounds(app->ui, draft).y);
    assert(cui_bridge_set_stepper_fill(app, steps, 0, 0, 220, 0) == CUI_BRIDGE_OK);
    step_width(app, 600);
    assert(bounds(app, steps).width == 220 && state->viewport.w == 228);
    empty(app);
    cui_bridge_destroy(app);
}

static void verification_steps_reserve_height(bool nested, bool vertical, bool centered) {
    cui_bridge_status status;
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 860,
                                        .height = 880,
                                        .max_nodes = 32};
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Release");
    cui_bridge_node document = {0};
    if (nested)
        document = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Preview");
    const cui_bridge_node row = nested ? add(app, root, CUI_BRIDGE_ROW, "Workflow") : root;
    const cui_bridge_node steps = add(app, row, CUI_BRIDGE_STEPPER, "Publication status");
    const cui_bridge_node first = add(app, steps, CUI_BRIDGE_ITEM, "Draft");
    const cui_bridge_node second = add(app, steps, CUI_BRIDGE_ITEM, "Review");
    const cui_bridge_node code_row = nested ? add(app, root, CUI_BRIDGE_ROW, "Verify") : root;
    const cui_bridge_node code = add(app, code_row, CUI_BRIDGE_OTP_INPUT, "Verification code");
    if (!nested)
        document = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Preview");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_COLUMN, "Footer");
    const cui_bridge_node unmounted = add(app, row, CUI_BRIDGE_STEPPER, "Upcoming steps");
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_stepper_fill(app, unmounted, 0, 0, 120, 80) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 28) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document, "Release notes and test results") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, first, "Prepare the release draft") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, second, "Review the publishing schedule") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, second,
                                      "Read the full checklist and verify the links before "
                                      "activating the release review.") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_step_status(app, second, CUI_STEP_ERROR) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_selected(app, steps, first) == CUI_BRIDGE_OK);
    if (nested) {
        const cui_bridge_node marker = add(app, row, CUI_BRIDGE_COLUMN, "Marker");
        const cui_bridge_node hint = add(app, code_row, CUI_BRIDGE_COLUMN, "Hint");
        assert(cui_bridge_set_visual_size(app, row, -1, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, marker, 90, 18) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, row, 8) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, code_row, -1, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, hint, 16, 18) == CUI_BRIDGE_OK);
    }
    if (centered)
        assert(cui_bridge_set_stepper_centered_fill_v1(app, steps, vertical, 0, 0, 0) ==
               CUI_BRIDGE_OK);
    else
        assert(cui_bridge_set_stepper_wrapped_fill_v1(app, steps, vertical, 0, 0, 0) ==
               CUI_BRIDGE_OK);
    const cui_id review = cui_numeric_part_id(bridge_node(app, steps)->id, 2);
    const cui_id code_id = bridge_node(app, code)->id;
    float wide_height = 0;
    for (unsigned phase = 0; phase < 3; ++phase) {
        app->height = 880 - 25 * phase;
        if (phase == 1) {
            cui_focus(app->ui, review);
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
                   CUI_BRIDGE_OK);
            const cui_bridge_text_defaults_v2 style = {
                .struct_size = sizeof style,
                .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
                .font_size = 20,
                .line_height = 28};
            assert(cui_bridge_set_text_defaults_v2(app, row, &style) == CUI_BRIDGE_OK);
        } else if (phase == 2) {
            assert(cui_bridge_set_stepper_fill(app, steps, vertical, 0, 160, 116) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_design_size(app, code, CUI_BRIDGE_SIZE_2XL) == CUI_BRIDGE_OK);
            cui_focus(app->ui, code_id);
            assert(cui_bridge_queue_text(app, "7") == CUI_BRIDGE_OK);
        }
        step_width(app, phase ? 445 : 860);
        const cui_bridge_rect document_box = bounds(app, document), stepper = bounds(app, steps);
        const cui_bridge_rect workflow = nested ? bounds(app, row) : stepper;
        const cui_bridge_rect otp = bounds(app, code), bottom = bounds(app, footer);
        cui_bridge_rect omitted;
        assert(cui_bridge_node_bounds(app, unmounted, &omitted) == CUI_BRIDGE_INVALID_STATE);
        assert(fabsf(bottom.y + bottom.height - (app->height - 16)) < .02f);
        assert(fabsf(document_box.height + workflow.height + otp.height + 52 - (app->height - 32)) <
               .02f);
        assert(fabsf(workflow.y + workflow.height + 8 - otp.y) < .02f);
        if (!phase) {
            assert(otp.height == 32);
            wide_height = stepper.height;
        } else if (phase == 1) {
            assert(stepper.height > wide_height && cui_focused(app->ui) == review);
            cui_bridge_notification_v1 notice;
            char copied[24];
            uint32_t needed;
            assert(cui_bridge_poll_value_notification_v1(
                       app, sizeof notice, CUI_BRIDGE_VALUE_SELECTION_V1, &notice, copied,
                       sizeof copied, &needed) == CUI_BRIDGE_OK);
            assert(notice.node.slot == steps.slot && notice.payload.selected.slot == second.slot);
        } else {
            assert(stepper.height == 116 && otp.height > 32 && cui_focused(app->ui) == code_id);
            cui_bridge_event_ex event;
            char copied[24];
            uint32_t needed;
            assert(cui_bridge_poll_event_ex(app, &event, copied, sizeof copied, &needed) ==
                   CUI_BRIDGE_OK);
            assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == code.slot);
            assert(needed == sizeof "7" && !strcmp(copied, "7"));
        }
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void reading_shares_width_with_virtual_list(bool horizontal) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 640,
                                        .height = 420};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node parent = {0};
    if (!horizontal)
        parent = add(app, parent, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node row = add(app, parent, CUI_BRIDGE_ROW, "Archive");
    const cui_bridge_node document = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Details");
    const cui_bridge_node list = add(app, row, CUI_BRIDGE_VIRTUAL_LIST, "Entries");
    if (!horizontal)
        assert(cui_bridge_set_visual_size(app, row, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, 128) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document, "Details for the selected archive entry.") ==
           CUI_BRIDGE_OK);
    if (horizontal)
        assert(cui_bridge_virtual_list_set_axis_v1(app, list, CUI_BRIDGE_VIRTUAL_LIST_HORIZONTAL) ==
               CUI_BRIDGE_OK);
    assert(cui_bridge_virtual_list_preserve_anchor_v1(app, list, 1) == CUI_BRIDGE_OK);
    cui_bridge_virtual_list_row_v1 rows[8];
    for (unsigned i = 1; i < 8; ++i) {
        char key[16];
        snprintf(key, sizeof key, "entry-%u", i);
        rows[i] = (cui_bridge_virtual_list_row_v1){add(app, list, CUI_BRIDGE_ITEM, key), 80};
    }
    assert(cui_bridge_virtual_list_set_rows_v1(app, list, sizeof rows[0], rows + 1, 7) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, list, 171.5) == CUI_BRIDGE_OK);
    cui_bridge_node_record *record = bridge_node(app, list);
    const cui_id id = record->id;
    const cui_id scrollbar = cui_scrollbar_id(id, !horizontal);
    const cui_text_view_state *reading = &bridge_node(app, document)->text_view->state;

    step_width(app, 640);
    assert(bounds(app, list).width == 300 && bounds(app, list).height == 160);
    assert(bounds(app, document).width == 296 && reading->viewport.w == 296);
    empty(app);

    assert(cui_bridge_set_visual_size(app, list, -1, 96) == CUI_BRIDGE_OK);
    step_width(app, 640);
    cui_bridge_rect outer = bounds(app, list), item;
    const cui_bridge_rect wide = bounds(app, document);
    assert(outer.width == 298 && wide.width == 298 && reading->viewport.w == wide.width);
    assert(outer.x == wide.x + wide.width + 12);
    assert(cui_bridge_virtual_list_item_bounds(app, list, rows[3].item, &item) == CUI_BRIDGE_OK);
    assert(horizontal ? item.x - outer.x == -11.5f : item.y - outer.y == -11.5f);

    rows[0] = (cui_bridge_virtual_list_row_v1){add(app, list, CUI_BRIDGE_ITEM, "new"), 48};
    rows[1].extent = 110;
    assert(cui_bridge_virtual_list_set_rows_v1(app, list, sizeof rows[0], rows, 8) ==
           CUI_BRIDGE_OK);
    step_width(app, 440);
    outer = bounds(app, list);
    const cui_bridge_rect narrow = bounds(app, document);
    assert(outer.width == 198 && narrow.width == 198 && reading->viewport.w == narrow.width);
    assert(outer.x == narrow.x + narrow.width + 12 && outer.height == 96);
    assert(cui_bridge_virtual_list_item_bounds(app, list, rows[3].item, &item) == CUI_BRIDGE_OK);
    assert(horizontal ? item.x - outer.x == -11.5f : item.y - outer.y == -11.5f);
    const cui_size viewport = record->virtual_state.last_viewport;
    assert(horizontal ? viewport.width == outer.width : item.width == viewport.width);
    double offset;
    assert(cui_bridge_get_value(app, list, &offset) == CUI_BRIDGE_OK && offset == 249.5);
    empty(app);

    cui_focus(app->ui, id);
    const uint32_t forward = horizontal ? CUI_BRIDGE_KEY_RIGHT : CUI_BRIDGE_KEY_DOWN_ARROW;
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, forward, 0, 0) == CUI_BRIDGE_OK);
    step_width(app, 400);
    assert(bounds(app, list).width == 178 && reading->viewport.w == 178);
    assert(cui_bridge_get_value(app, list, &offset) == CUI_BRIDGE_OK && offset == 281.5);
    cui_bridge_event_ex event;
    char payload[16];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == list.slot &&
           event.value == offset);
    empty(app);

    const cui_size scroll_area = record->virtual_state.last_viewport;
    const float content = 7 * 80 + 48 + 30;
    const cui_rect thumb =
        cui_scrollbar_thumb_ex(cui_bounds(app->ui, scrollbar), (float)offset,
                               horizontal ? scroll_area.width : scroll_area.height, content,
                               !horizontal, app->theme.scrollbar.min_thumb);
    const float x = thumb.x + thumb.w / 2, y = thumb.y + thumb.h / 2;
    assert(thumb.w > 0 && thumb.h > 0);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    step_width(app, 400);
    assert(horizontal ? record->virtual_state.scroll.dragging_x
                      : record->virtual_state.scroll.dragging_y);
    const float moved_x = x + (horizontal ? 30 : 0), moved_y = y + (horizontal ? 0 : 30);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, moved_x, moved_y) ==
           CUI_BRIDGE_OK);
    step_width(app, 44);
    assert(cui_bridge_node_bounds(app, list, &outer) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bounds(app->ui, scrollbar).w == 0);
    assert(!record->virtual_state.scroll.dragging_x && !record->virtual_state.scroll.dragging_y);
    assert(cui_bridge_get_value(app, list, &offset) == CUI_BRIDGE_OK && offset == 281.5);
    empty(app);

    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, moved_x, moved_y) == CUI_BRIDGE_OK);
    step_width(app, 400);
    assert(bounds(app, list).width == 178);
    assert(cui_bridge_get_value(app, list, &offset) == CUI_BRIDGE_OK && offset == 281.5);
    empty(app);

    if (!horizontal) {
        const cui_bridge_node activity = add(app, parent, CUI_BRIDGE_VIRTUAL_LIST, "Activity");
        assert(cui_bridge_set_visual_size(app, activity, -1, 0) == CUI_BRIDGE_OK);
        step_width(app, 400);
        assert(bounds(app, activity).width == 368 && bounds(app, activity).height == 160);
    }
    cui_bridge_destroy(app);
}

static void reading_reflows_beside_time(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 680,
                                        .height = 400};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node row = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Schedule");
    const cui_bridge_node document = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Notes");
    const cui_bridge_node field = add(app, row, CUI_BRIDGE_TIME_FIELD, "Start time");
    assert(cui_bridge_set_gap(app, row, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, 144) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document,
                               "Share the agenda and send a reminder before the scheduled review. "
                               "Add the decisions to the weekly release notes.") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_time(app, field, (cui_bridge_time){9, 15, 30}) == CUI_BRIDGE_OK);
    const cui_text_view_state *state = &bridge_node(app, document)->text_view->state;
    step_width(app, options.width);
    const cui_bridge_rect first = bounds(app, document), time = bounds(app, field);
    assert(fabsf(first.width + time.width + 12 - (options.width - 32)) < .02f);
    assert(fabsf(state->viewport.w - first.width) < .02f);
    const float first_width = state->width;
    const cui_id hour = cui_time_segment_id(bridge_node(app, field)->id, 0);
    cui_focus(app->ui, hour);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_UP_ARROW, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, 490);
    const cui_bridge_rect second = bounds(app, document), moved = bounds(app, field);
    assert(fabsf(second.width + moved.width + 12 - (490 - 32)) < .02f);
    assert(fabsf(moved.x - (second.x + second.width + 12)) < .02f);
    assert(fabsf(moved.width - time.width) < .02f);
    assert(fabsf(state->viewport.w - second.width) < .02f && state->width < first_width);
    assert(cui_focused(app->ui) == hour);
    cui_bridge_time selected;
    assert(cui_bridge_get_time(app, field, &selected) == CUI_BRIDGE_OK && selected.hour == 10 &&
           selected.minute == 15 && selected.second == 30);
    cui_bridge_event_ex event;
    char payload[16];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == field.slot);
    assert(needed == sizeof "10:15:30" && !strcmp(payload, "10:15:30"));
    empty(app);
    cui_bridge_destroy(app);
}

static void retained_scrollable_keyboard(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 440,
                                        .height = 360};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node column = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node panel = add(app, column, CUI_BRIDGE_SCROLLABLE, "Activity");
    const cui_id id = bridge_node(app, panel)->id;
    assert(cui_bridge_set_scroll_extent(app, panel, 0, 480) == CUI_BRIDGE_OK);
    const cui_bridge_scrollbar_style_v1 bars = {.schema_version = 1,
                                                .struct_size = sizeof bars,
                                                .visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1};
    assert(cui_bridge_set_scrollbar_style_v1(app, panel, &bars) == CUI_BRIDGE_OK);
    step_width(app, 440);
    assert(!cui_accessibility_action_supported(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_bridge_scrollable_set_keyboard_v1(app, panel, 2) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_scrollable_set_keyboard_v1(app, panel, 1) == CUI_BRIDGE_OK);
    step_width(app, 440);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_TAB, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, 440);
    assert(cui_focused(app->ui) == id);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_PAGE_DOWN, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, 440);
    assert(bridge_node(app, panel)->scroll_state.y == bounds(app, panel).height);
    cui_bridge_event_ex event;
    char payload[16];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == panel.slot &&
           event.value == bounds(app, panel).height);
    empty(app);
    assert(cui_bridge_scrollable_set_keyboard_v1(app, panel, 0) == CUI_BRIDGE_OK);
    step_width(app, 440);
    assert(cui_focused(app->ui) != id);
    assert(!cui_accessibility_action_supported(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    cui_bridge_destroy(app);
}
static void reading_shares_width_with_scrollable(bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 640,
                                        .height = 420};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node parent = {0};
    if (nested)
        parent = add(app, parent, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node row = add(app, parent, CUI_BRIDGE_ROW, "Manual");
    if (nested)
        assert(cui_bridge_set_visual_size(app, row, -1, 0) == CUI_BRIDGE_OK);
    const cui_bridge_node document = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Instructions");
    const cui_bridge_node panel = add(app, row, CUI_BRIDGE_SCROLLABLE, "Activity");
    const cui_bridge_node activity = add(app, panel, CUI_BRIDGE_TEXT_VIEW, "Recent changes");
    assert(cui_bridge_set_gap(app, row, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, 128) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, activity, -1, 36) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_scroll_extent(app, panel, 0, 480) == CUI_BRIDGE_OK);
    const uint32_t axes = CUI_BRIDGE_SCROLLABLE_HORIZONTAL_V1 | CUI_BRIDGE_SCROLLABLE_VERTICAL_V1;
    assert(cui_bridge_scrollable_set_axes_v1(app, panel, axes) == CUI_BRIDGE_OK);
    const char copy[] = "Review the installation checklist and confirm each step before sharing "
                        "the current status with the rest of the workspace.";
    assert(cui_bridge_set_text(app, document, copy) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, activity, copy) == CUI_BRIDGE_OK);
    const cui_text_view_state *reading = &bridge_node(app, document)->text_view->state;
    const cui_text_view_state *entries = &bridge_node(app, activity)->text_view->state;
    const cui_bridge_node_record *record = bridge_node(app, panel);
    const cui_id id = record->id, bar = cui_scrollbar_id(id, true);

    step_width(app, 640);
    assert(bounds(app, panel).width == 200 && bounds(app, panel).height == 100);
    assert(reading->viewport.w == 396 && bounds(app, document).width == 396);
    assert(entries->viewport.w == 200); /* Fixed legacy content uses the authored width. */
    assert(cui_bridge_set_visual_size(app, panel, 224, 112) == CUI_BRIDGE_OK);
    step_width(app, 560);
    assert(bounds(app, panel).width == 224 && bounds(app, panel).height == 112);
    assert(reading->viewport.w == 292 && entries->viewport.w == 224);

    assert(cui_bridge_set_visual_size(app, panel, -1, 112) == CUI_BRIDGE_OK);
    const cui_bridge_rect prior = bounds(app, panel);
    assert(cui_bridge_queue_scroll(app, prior.x + 16, prior.y + 72, -1, -1) == CUI_BRIDGE_OK);
    step_width(app, 440);
    const cui_bridge_rect pane = bounds(app, panel), doc = bounds(app, document);
    assert(pane.width == 198 && pane.height == 112 && doc.width == 198);
    assert(pane.x == doc.x + doc.width + 12 && reading->viewport.w == doc.width);
    const cui_rect scrollbar = cui_bounds(app->ui, bar);
    assert(entries->viewport.w == pane.width - scrollbar.w);
    assert(record->scroll_state.x == 0 && record->scroll_state.y == 48);
    assert(bounds(app, activity).y == pane.y - 48);
    cui_bridge_event_ex event;
    char payload[16];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == panel.slot &&
           event.value == 48);
    empty(app);

    const cui_rect thumb = cui_scrollbar_thumb_ex(scrollbar, 48, scrollbar.h, 480, true,
                                                  app->theme.scrollbar.min_thumb);
    const float x = thumb.x + thumb.w * .5f, y = thumb.y + thumb.h * .5f;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    step_width(app, 440);
    assert(record->scroll_state.dragging_y);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, x, y + 30) == CUI_BRIDGE_OK);
    step_width(app, 44);
    cui_bridge_rect omitted;
    assert(cui_bridge_node_bounds(app, panel, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_bounds(app, activity, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bounds(app->ui, bar).w == 0 && !record->scroll_state.dragging_y);
    assert(record->scroll_state.y == 48);
    empty(app);

    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y + 30) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_scroll_extent(app, panel, 330, 480) == CUI_BRIDGE_OK);
    step_width(app, 440);
    assert(bounds(app, panel).width == 198 && entries->viewport.w == 330);
    assert(record->scroll_state.y == 48 && !record->scroll_state.dragging_y);
    empty(app);

    assert(cui_bridge_queue_scroll(app, pane.x + 16, pane.y + 72, -1, 0) == CUI_BRIDGE_OK);
    step_width(app, 440);
    assert(record->scroll_state.x == 48 && record->scroll_state.y == 48);
    empty(app);

    assert(cui_bridge_set_scroll_extent(app, panel, 0, 0) == CUI_BRIDGE_OK);
    step_width(app, 440);
    assert(record->scroll_state.x == 0 && record->scroll_state.y == 0);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == panel.slot &&
           event.value == 0);
    assert(cui_bridge_queue_scroll(app, pane.x + 16, pane.y + 72, -1, -1) == CUI_BRIDGE_OK);
    step_width(app, 440);
    assert(record->scroll_state.x == 0 && record->scroll_state.y == 0);
    empty(app);
    cui_bridge_destroy(app);
}

static void input_group_fits_workspace(bool in_row) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 560,
                                        .height = 300};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root");
    const cui_bridge_node nav = add(app, root, CUI_BRIDGE_COLUMN, "Nav");
    const cui_bridge_node page = add(app, root, CUI_BRIDGE_COLUMN, "Page");
    const cui_bridge_responsive_pane_v1 panes[] = {
        {.pane = nav, .minimum = 104},
        {.pane = page, .minimum = 200, .grow = 1},
    };
    assert(cui_bridge_set_responsive_panes_v1(app, root, panes, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 12) == CUI_BRIDGE_OK);
    const cui_bridge_node parent = in_row ? add(app, page, CUI_BRIDGE_ROW, "Toolbar") : page;
    const cui_bridge_node group = add(app, parent, CUI_BRIDGE_INPUT_GROUP, "Project name");
    const cui_bridge_node action = add(app, group, CUI_BRIDGE_ITEM, "Apply");
    const cui_id field_id = bridge_input_group_field_id(bridge_node(app, group)->id);
    const cui_id action_id = bridge_node(app, action)->id;
    const float aside_width = in_row ? 90 : 0;
    if (in_row) {
        const cui_bridge_node aside = add(app, parent, CUI_BRIDGE_COLUMN, "Options");
        assert(cui_bridge_set_visual_size(app, aside, aside_width, 32) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, parent, -1, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, parent, 10) == CUI_BRIDGE_OK);
    } else {
        const cui_bridge_container_layout_v1 inset = {
            .struct_size = sizeof inset,
            .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
            .padding_left = 4,
            .padding_right = 6,
        };
        assert(cui_bridge_set_container_layout_v1(app, page, &inset) == CUI_BRIDGE_OK);
    }
    const float reserved = aside_width + 10;
    assert(cui_bridge_set_text(app, action, "Apply to workspace") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_step_status(app, action, CUI_INPUT_GROUP_INLINE_END) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, group, "Draft") == CUI_BRIDGE_OK);
    assert(cui_bridge_input_set_submit_notifications_v1(app, group, 1) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(bounds(app, group).width == 280);
    assert(cui_bridge_set_visual_size(app, group, 210, 0) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(bounds(app, group).width == 210);

    assert(cui_bridge_set_visual_size(app, group, -1, 0) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(bounds(app, group).width == bounds(app, page).width - reserved);
    cui_focus(app->ui, field_id);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_END, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, " A") == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    /* At this width the navigation stacks and the action label is clipped. */
    step_width(app, in_row ? 192 : 102);
    const cui_bridge_rect narrow = bounds(app, group), current_page = bounds(app, page);
    const cui_rect field = cui_bounds(app->ui, field_id);
    const cui_rect button = cui_bounds(app->ui, action_id);
    assert(narrow.width == 60 && narrow.width == current_page.width - reserved);
    assert(field.w > 8 && button.w > 8 && button.x >= field.x + field.w - .02f);
    assert(button.x + button.w <= narrow.x + narrow.width + .02f);
    assert(button.y < field.y + field.h && field.y < button.y + button.h);
    assert(cui_focused(app->ui) == field_id);

    const uint32_t mask = CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1 | CUI_BRIDGE_VALUE_TEXT_V1;
    cui_bridge_notification_v1 event;
    char copied[32];
    uint32_t needed;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, mask, &event, copied,
                                                 sizeof copied, &needed) == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_SUBMIT && event.node.slot == group.slot &&
           event.payload.input_submit.source == CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1 &&
           !strcmp(copied, "Draft A"));
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, mask, &event, copied,
                                                 sizeof copied, &needed) == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_CHANGE && event.node.slot == group.slot &&
           !strcmp(copied, "Draft A"));
    empty(app);

    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, button.x + button.w / 2,
                                    button.y + button.h / 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, button.x + button.w / 2,
                                    button.y + button.h / 2) == CUI_BRIDGE_OK);
    step_width(app, in_row ? 192 : 102);
    cui_bridge_event click;
    assert(cui_bridge_poll_event(app, &click) == CUI_BRIDGE_OK &&
           click.type == CUI_BRIDGE_EVENT_CLICK && click.node.slot == action.slot);
    empty(app);

    cui_focus(app->ui, field_id);
    assert(cui_bridge_queue_text(app, " hidden") == CUI_BRIDGE_OK);
    assert(cui_queue_accessibility_action(app->ui, action_id, CUI_ACCESSIBILITY_ACTIVATE));
    step_width(app, 32 + reserved);
    assert(cui_bounds(app->ui, field_id).w == 0 && cui_bounds(app->ui, action_id).w == 0);
    assert(cui_focused(app->ui) != field_id);
    empty(app);

    step_width(app, options.width);
    assert(bounds(app, group).width == bounds(app, page).width - reserved);
    assert(cui_bridge_get_text(app, group, copied, sizeof copied, &needed) == CUI_BRIDGE_OK);
    assert(!strcmp(copied, "Draft A"));
    empty(app);
    cui_bridge_destroy(app);
}

static void reading_reflows_beside_growing_label(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 720,
                                        .height = 440,
                                        .max_nodes = 24};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root");
    const cui_bridge_node row = add(app, root, CUI_BRIDGE_ROW, "Release overview");
    const cui_bridge_node heading = add(app, row, CUI_BRIDGE_LABEL, "Summary");
    const cui_bridge_node document = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Release notes");
    const cui_bridge_node next = add(app, root, CUI_BRIDGE_BUTTON, "Continue");
    assert(cui_bridge_set_visual_size(app, row, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, 52) == CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 typography = {
        .struct_size = sizeof typography,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 18,
        .line_height = 24,
    };
    assert(cui_bridge_set_text_defaults_v2(app, row, &typography) == CUI_BRIDGE_OK);
    cui_bridge_label_layout_v1 layout = {
        .struct_size = sizeof layout,
        .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
        .alignment = CUI_BRIDGE_LABEL_ALIGN_CENTER_V1,
        .width = -1,
    };
    assert(cui_bridge_label_configure_layout_v1(app, heading, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, heading,
                               "Review upcoming changes to account settings and workspace roles "
                               "before publishing the release.") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document,
                               "**Release notes.** Check the updated publishing and account "
                               "navigation in the next version of the workspace.") ==
           CUI_BRIDGE_OK);

    step_width(app, options.width);
    const float wide_share = (options.width - 32 - 12) / 2;
    const cui_text_view_state *state = &bridge_node(app, document)->text_view->state;
    const cui_bridge_rect wide = bounds(app, heading);
    assert(wide.width == wide_share && state->viewport.w == wide_share);
    const float wide_notes_height = state->height;
    const float wide_next_y = bounds(app, next).y;

    const float narrow_width = 308;
    const float narrow_share = (narrow_width - 32 - 12) / 2;
    step_width(app, narrow_width);
    const cui_bridge_rect narrow = bounds(app, heading), notes = bounds(app, document);
    assert(narrow.width == narrow_share && narrow.height > wide.height);
    assert(notes.x == narrow.x + narrow.width + 12 && notes.width == narrow_share);
    assert(state->viewport.w == narrow_share && state->height > wide_notes_height);
    assert(bounds(app, next).y > wide_next_y);

    layout.flags = CUI_BRIDGE_LABEL_NO_WRAP_V1 | CUI_BRIDGE_LABEL_CLIP_V1;
    assert(cui_bridge_label_configure_layout_v1(app, heading, &layout) == CUI_BRIDGE_OK);
    step_width(app, narrow_width);
    assert(bounds(app, heading).width == narrow_share && bounds(app, heading).height == 24);
    assert(bounds(app, document).x == notes.x && state->viewport.w == narrow_share);
    assert(bounds(app, next).y < wide_next_y);

    step_width(app, 32 + 12);
    cui_bridge_rect collapsed;
    assert(cui_bridge_node_bounds(app, heading, &collapsed) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_bounds(app, document, &collapsed) == CUI_BRIDGE_INVALID_STATE);

    layout.flags = 0;
    assert(cui_bridge_label_configure_layout_v1(app, heading, &layout) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(bounds(app, heading).width == wide.width && bounds(app, heading).height == wide.height);
    assert(state->viewport.w == wide_share && state->height == wide_notes_height);
    assert(bounds(app, next).y == wide_next_y);
    empty(app);
    cui_bridge_destroy(app);
}

static void fixed_group_and_growing_height(void) {
    cui_bridge_status status;
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 600,
                                        .height = 400,
                                        .max_nodes = 16};
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Window");
    cui_bridge_node group = add(app, root, CUI_BRIDGE_ROW, "Workspace");
    cui_bridge_node nav = add(app, group, CUI_BRIDGE_COLUMN, "Navigation");
    cui_bridge_node page = add(app, group, CUI_BRIDGE_COLUMN, "Page");
    cui_bridge_node account = add(app, nav, CUI_BRIDGE_BUTTON, "Account");
    (void)add(app, page, CUI_BRIDGE_BUTTON, "Save");
    assert(cui_bridge_set_gap(app, group, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, group, 300, 160) == CUI_BRIDGE_OK);
    const cui_bridge_responsive_pane_v1 panes[] = {
        {.pane = nav, .minimum = 130},
        {.pane = page, .minimum = 190, .grow = 1},
    };
    assert(cui_bridge_set_responsive_panes_v1(app, group, panes, 2) == CUI_BRIDGE_OK);
    step_width(app, 600);
    assert(bounds(app, group).width == 300 && bounds(app, group).height == 160);
    assert(bounds(app, nav).width == 300 && bounds(app, page).width == 300);
    assert(bounds(app, page).y > bounds(app, nav).y);

    assert(cui_bridge_set_visual_size(app, group, 460, 160) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, page, 220, -1) == CUI_BRIDGE_OK);
    step_width(app, 600);
    assert(bounds(app, nav).width == 130 && bounds(app, page).width == 318);
    assert(bounds(app, page).y == bounds(app, nav).y && bounds(app, page).height == 160);

    assert(cui_bridge_set_responsive_panes_v1(app, group, NULL, 0) == CUI_BRIDGE_OK);
    step_width(app, 600);
    assert(bounds(app, page).width == 220 && bounds(app, page).height == 160);

    assert(cui_bridge_set_visual_size(app, group, -1, 160) == CUI_BRIDGE_OK);
    step_width(app, 600);
    assert(bounds(app, group).width == 568 && bounds(app, account).width > 0);
    step_width(app, 32);
    assert(cui_bounds(app->ui, app->nodes[account.slot].id).w == 0);
    step_width(app, 600);
    assert(bounds(app, group).width == 568 && bounds(app, account).width > 0);
    empty(app);
    cui_bridge_destroy(app);
}

static void padded_workspace(void) {
    cui_bridge_status status;
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 520,
                                        .height = 400,
                                        .max_nodes = 16};
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Window");
    cui_bridge_node group = add(app, root, CUI_BRIDGE_ROW, "Workspace");
    cui_bridge_node nav = add(app, group, CUI_BRIDGE_COLUMN, "Navigation");
    cui_bridge_node account = add(app, nav, CUI_BRIDGE_BUTTON, "Account");
    assert(cui_bridge_set_text(app, account, "Account") == CUI_BRIDGE_OK);
    cui_bridge_node page = add(app, group, CUI_BRIDGE_COLUMN, "Reading pane");
    cui_bridge_node view = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Document");
    assert(cui_bridge_set_text(app, view, "Keep this document in the current pane.") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, view, -1, 70) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, nav, 0, 76) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, group, 12) == CUI_BRIDGE_OK);
    const cui_bridge_responsive_pane_v1 panes[] = {
        {.pane = nav, .minimum = 144},
        {.pane = page, .minimum = 280, .grow = 1},
    };
    assert(cui_bridge_set_responsive_panes_v1(app, group, panes, 2) == CUI_BRIDGE_OK);

    cui_bridge_container_layout_v1 layout = {.struct_size = sizeof layout,
                                             .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
                                             .padding_left = 24,
                                             .padding_right = 16,
                                             .padding_top = 10,
                                             .padding_bottom = 6};
    assert(cui_bridge_set_container_layout_v1(app, root, &layout) == CUI_BRIDGE_OK);
    layout.padding_left = 20.75f;
    layout.padding_right = 10.5f;
    layout.padding_top = 8;
    layout.padding_bottom = 12;
    assert(cui_bridge_set_container_layout_v1(app, group, &layout) == CUI_BRIDGE_OK);
    layout.padding_left = 14;
    layout.padding_right = 9;
    layout.padding_top = 4;
    layout.padding_bottom = 0;
    assert(cui_bridge_set_container_layout_v1(app, page, &layout) == CUI_BRIDGE_OK);
    layout.padding_left = 6;
    layout.padding_right = 10;
    layout.padding_bottom = 10;
    layout.align_x = CUI_BRIDGE_CONTAINER_ALIGN_CENTER_V1;
    layout.align_y = CUI_BRIDGE_CONTAINER_ALIGN_END_V1;
    assert(cui_bridge_set_container_layout_v1(app, nav, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_container_layout_v1(app, account, &layout) == CUI_BRIDGE_INVALID_STATE);
    layout.padding_bottom = NAN;
    assert(cui_bridge_set_container_layout_v1(app, nav, &layout) == CUI_BRIDGE_INVALID_ARGUMENT);
    layout.padding_bottom = 10;
    layout.align_x = 3;
    assert(cui_bridge_set_container_layout_v1(app, nav, &layout) == CUI_BRIDGE_INVALID_ARGUMENT);
    layout.align_x = CUI_BRIDGE_CONTAINER_ALIGN_CENTER_V1;
    layout.schema_version++;
    assert(cui_bridge_set_container_layout_v1(app, nav, &layout) == CUI_BRIDGE_INVALID_ARGUMENT);

    step_width(app, 520);
    cui_bridge_rect n = bounds(app, nav), p = bounds(app, page), a = bounds(app, account);
    assert(bounds(app, group).width == 480 && bounds(app, group).x == 24);
    assert(n.x == 44 && n.y == 18 && n.width == 144);
    assert(p.width == 294 && p.x == n.x + n.width + 12 && p.y == n.y);
    assert(a.x == n.x + 6 + (n.width - 16 - a.width) / 2);
    assert(a.y + a.height == n.y + n.height - 10);
    assert(bounds(app, view).width == 271 && bounds(app, view).x == p.x + 14);
    assert(app->nodes[view.slot].text_view->state.viewport.w == 271);

    /* The two padding layers and the gap are measured in the frame that
       crosses the breakpoint, including when the root has its own policy. */
    const cui_bridge_responsive_pane_v1 outer = {.pane = group, .grow = 1};
    assert(cui_bridge_set_responsive_panes_v1(app, root, &outer, 1) == CUI_BRIDGE_OK);
    step_width(app, 506);
    assert(bounds(app, page).y == bounds(app, nav).y && bounds(app, page).width == 280);
    step_width(app, 505);
    n = bounds(app, nav);
    p = bounds(app, page);
    assert(n.width == 435 && p.width == 435 && n.x == p.x && p.y > n.y);
    assert(bounds(app, view).width == 412);
    step_width(app, 70);
    assert(cui_bounds(app->ui, app->nodes[account.slot].id).w == 0);

    assert(cui_bridge_set_container_layout_v1(app, root, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_container_layout_v1(app, nav, NULL) == CUI_BRIDGE_OK);
    step_width(app, 505);
    p = bounds(app, page);
    a = bounds(app, account);
    n = bounds(app, nav);
    assert(n.x == 36 && n.width == 144 && p.width == 287 && p.y == n.y);
    assert(a.x == n.x && a.y == n.y);
    const cui_bridge_container_layout_v1 flush = {.struct_size = sizeof flush,
                                                  .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1};
    assert(cui_bridge_set_container_layout_v1(app, root, &flush) == CUI_BRIDGE_OK);
    step_width(app, 505);
    assert(bounds(app, group).x == 0 && bounds(app, group).width == 505);
    assert(bounds(app, nav).x == 20 && bounds(app, nav).y == 8);
    empty(app);
    cui_bridge_destroy(app);
}

static void responsive_inbox(void) {
    cui_bridge_status status;
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 720,
                                        .height = 460};
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Inbox");
    const cui_bridge_node nav = add(app, root, CUI_BRIDGE_COLUMN, "Navigation");
    const cui_bridge_node link = add(app, nav, CUI_BRIDGE_BUTTON, "Archive");
    assert(cui_bridge_set_text(app, link, "Archive") == CUI_BRIDGE_OK);
    const cui_bridge_node page = add(app, root, CUI_BRIDGE_COLUMN, "Messages");
    const cui_bridge_responsive_pane_v1 panes[] = {{.pane = nav, .minimum = 156},
                                                   {.pane = page, .minimum = 300, .grow = 1}};
    const cui_bridge_container_layout_v1 inset = {.struct_size = sizeof inset,
                                                  .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
                                                  .padding_left = 12,
                                                  .padding_right = 8};
    assert(cui_bridge_set_gap(app, root, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_responsive_panes_v1(app, root, panes, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_container_layout_v1(app, page, &inset) == CUI_BRIDGE_OK);
    const cui_bridge_node table = add(app, page, CUI_BRIDGE_DATA_TABLE, "Inbox table");
    const char *const headers[] = {"Message", "Workspace", "Status"};
    enum { row_count = 20, column_count = 3 };
    const char *cells[row_count * column_count];
    uint32_t keys[row_count];
    for (uint32_t i = 0; i < row_count; ++i) {
        keys[i] = 101 + i;
        cells[i * column_count] = "Weekly update";
        cells[i * column_count + 1] = "Design";
        cells[i * column_count + 2] = "Ready";
    }
    const cui_bridge_data_table_column_layout_v1 columns[] = {
        {.width = 104,
         .minimum = 80,
         .maximum = 240,
         .flags = CUI_BRIDGE_DATA_TABLE_COLUMN_RESIZABLE_V1},
        {.width = 190},
        {.width = 232},
    };
    assert(cui_bridge_data_table_set_keyed(app, table, headers, column_count, cells, keys,
                                           row_count) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_columns_v1(app, table, columns, column_count,
                                                      sizeof columns[0]) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_pinned_column_count_v1(app, table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_row_headers_v1(app, table, 1, 40) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, table, -1, 144) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, table, -1, -2) == CUI_BRIDGE_INVALID_ARGUMENT);

    step_width(app, 720);
    const cui_bridge_node_record *node = &app->nodes[table.slot];
    cui_bridge_rect frame = bounds(app, table), cell;
    assert(frame.width == 500 && frame.x == bounds(app, page).x + 12);
    assert(cui_bridge_data_table_row_header_bounds_v1(app, table, keys[1], &cell) == CUI_BRIDGE_OK);
    const float x = cell.x + 12, y = cell.y + 16;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step_width(app, 720);
    cui_bridge_notification_v1 notice;
    char text[128];
    uint32_t needed;
    assert(cui_bridge_poll_notification_v1(app, sizeof notice, &notice, text, sizeof text,
                                           &needed) == CUI_BRIDGE_OK);
    assert(notice.legacy.node.slot == table.slot &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_TABLE &&
           notice.payload.table.reason == CUI_BRIDGE_TABLE_SELECTION &&
           notice.payload.table.row == keys[1]);
    uint32_t selected, column, sort, direction;
    assert(cui_bridge_data_table_get_state(app, table, &selected, &column, &sort, &direction) ==
               CUI_BRIDGE_OK &&
           selected == keys[1]);
    assert(cui_bridge_queue_scroll(app, x + cell.width + columns[0].width, y, -1, -1) ==
           CUI_BRIDGE_OK);
    step_width(app, 720);
    const float vertical = node->data_table->state.scroll_y;
    const float horizontal = node->data_table->state.scroll_x;
    assert(vertical > 0 && horizontal > 0);
    const cui_id focus = cui_focused(app->ui);
    assert(focus != 0);
    empty(app);

    step_width(app, 390);
    frame = bounds(app, table);
    assert(bounds(app, page).y > bounds(app, nav).y && frame.width == 338);
    cui_bridge_rect pinned;
    assert(cui_bridge_data_table_header_bounds(app, table, 0, &pinned) == CUI_BRIDGE_OK);
    assert(pinned.x == frame.x + 40 && pinned.width == columns[0].width);
    assert(node->data_table->viewport_width == frame.width);
    assert(node->data_table->state.scroll_y == vertical &&
           node->data_table->state.scroll_x == horizontal && cui_focused(app->ui) == focus);
    empty(app);

    /* Refresh rows at the resolved size, keep the anchor and the selected key. */
    const cui_table_row_anchor before = cui_table_capture_row_anchor(
        node->data_table->model, vertical, bridge_data_table_options(node));
    const uint32_t first = keys[0];
    memmove(keys, keys + 1, (row_count - 1) * sizeof keys[0]);
    keys[row_count - 1] = first;
    assert(cui_bridge_data_table_set_keyed(app, table, headers, column_count, cells, keys,
                                           row_count) == CUI_BRIDGE_OK);
    assert(node->data_table->viewport_width == frame.width);
    step_width(app, 390);
    const cui_table_row_anchor after = cui_table_capture_row_anchor(
        node->data_table->model, node->data_table->state.scroll_y, bridge_data_table_options(node));
    assert(before.key && before.key == after.key && before.within == after.within);
    assert(cui_bridge_data_table_get_state(app, table, &selected, &column, &sort, &direction) ==
               CUI_BRIDGE_OK &&
           selected == 102);
    empty(app);

    /* An active resize gesture ends when padding consumes the pane. */
    const float grip_x = pinned.x + pinned.width - 6, grip_y = pinned.y + pinned.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, grip_x, grip_y) == CUI_BRIDGE_OK);
    step_width(app, 390);
    assert(node->data_table->state.resizing == 1);
    step_width(app, 52);
    assert(node->data_table->state.resizing == 0);
    assert(cui_bridge_node_bounds(app, table, &frame) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, grip_x + 20, grip_y) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, grip_x + 20, grip_y) ==
           CUI_BRIDGE_OK);
    step_width(app, 720);
    assert(bounds(app, table).width == 500);
    assert(cui_bridge_data_table_header_bounds(app, table, 0, &pinned) == CUI_BRIDGE_OK);
    assert(pinned.width == columns[0].width);
    assert(cui_bridge_data_table_get_state(app, table, &selected, &column, &sort, &direction) ==
               CUI_BRIDGE_OK &&
           selected == 102);
    empty(app);

    assert(cui_bridge_set_responsive_panes_v1(app, root, NULL, 0) == CUI_BRIDGE_OK);
    step_width(app, 720);
    assert(bounds(app, table).width == 480);
    assert(cui_bridge_set_visual_size(app, table, 370, 144) == CUI_BRIDGE_OK);
    assert(cui_get_redraw_schedule(app->ui).immediate);
    step_width(app, 720);
    assert(bounds(app, table).width == 370);
    empty(app);
    cui_bridge_destroy(app);
}

static void responsive_preferences(void) {
    cui_bridge_status status;
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 640,
                                        .height = 460};
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node nav = add(app, root, CUI_BRIDGE_COLUMN, "Navigation");
    const cui_bridge_node link = add(app, nav, CUI_BRIDGE_BUTTON, "Preferences");
    assert(cui_bridge_set_text(app, link, "Preferences") == CUI_BRIDGE_OK);
    const cui_bridge_node page = add(app, root, CUI_BRIDGE_COLUMN, "Settings");
    const cui_bridge_responsive_pane_v1 panes[] = {{.pane = nav, .minimum = 156},
                                                   {.pane = page, .minimum = 300, .grow = 1}};
    const cui_bridge_container_layout_v1 inset = {.struct_size = sizeof inset,
                                                  .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
                                                  .padding_left = 12,
                                                  .padding_right = 8};
    assert(cui_bridge_set_gap(app, root, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_responsive_panes_v1(app, root, panes, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_container_layout_v1(app, page, &inset) == CUI_BRIDGE_OK);

    const cui_bridge_node form = add(app, page, CUI_BRIDGE_FORM, "Preferences form");
    const cui_bridge_node row = add(app, form, CUI_BRIDGE_ITEM, "email-row");
    const cui_bridge_node input = add(app, row, CUI_BRIDGE_INPUT, "email");
    assert(cui_bridge_set_text(app, row, "Email address") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, row,
                                      "Use the address where you want workspace notifications.") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, input, "alex@example.org") == CUI_BRIDGE_OK);
    const cui_bridge_input_layout_v1 field = {
        .struct_size = sizeof field, .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1, .width = -1};
    assert(cui_bridge_input_configure_layout_v1(app, input, &field) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, form, -1, 0) == CUI_BRIDGE_OK);
    step_width(app, 640);
    cui_bridge_rect box = bounds(app, form), control = bounds(app, input);
    const cui_id row_id = app->nodes[row.slot].id, input_id = app->nodes[input.slot].id;
    const cui_id label_id = cui_form_label_id(row_id);
    const cui_id help_id = cui_form_description_id(row_id);
    assert(box.width == 420 && control.width == box.width && control.x == box.x);
    assert(control.y > cui_bounds(app->ui, label_id).y);

    const cui_bridge_text_defaults_v2 type = {.struct_size = sizeof type,
                                              .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                              .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                                                        CUI_BRIDGE_TEXT_DEFAULT_FAMILY |
                                                        CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
                                              .font_size = 24,
                                              .family = 3,
                                              .line_height = 30};
    assert(cui_bridge_set_text_defaults_v2(app, page, &type) == CUI_BRIDGE_OK);
    cui_bridge_form_layout_v1 layout = {.struct_size = sizeof layout,
                                        .schema_version = CUI_BRIDGE_FORM_LAYOUT_V1,
                                        .label_width = 148,
                                        .inline_min_width = 420};
    assert(cui_bridge_form_configure_layout_v1(app, page, &layout) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_form_configure_layout_v1(app, form, &layout) == CUI_BRIDGE_OK);
    assert(cui_get_redraw_schedule(app->ui).immediate);
    layout.label_width = NAN;
    assert(cui_bridge_form_configure_layout_v1(app, form, &layout) == CUI_BRIDGE_INVALID_ARGUMENT);
    layout.label_width = 420;
    assert(cui_bridge_form_configure_layout_v1(app, form, &layout) == CUI_BRIDGE_INVALID_ARGUMENT);
    step_width(app, 640);
    control = bounds(app, input);
    const cui_rect label = cui_bounds(app->ui, label_id);
    const cui_rect wide_help = cui_bounds(app->ui, help_id);
    assert(label.x == box.x && label.w == 148);
    assert(control.x == box.x + 152 && control.width == 268);
    assert(wide_help.y >= control.y + control.height);
    empty(app);

    const float x = control.x + 12, y = control.y + control.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step_width(app, 640);
    assert(cui_focused(app->ui) == input_id);

    /* Resizing one pixel across the local breakpoint stacks labels while
       the application panes still fit beside one another. */
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_END, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, ".uk") == CUI_BRIDGE_OK);
    step_width(app, 639);
    assert(bounds(app, page).y == bounds(app, nav).y);
    box = bounds(app, form);
    control = bounds(app, input);
    assert(box.width == 419 && control.x == box.x && control.width == 419);
    assert(control.y > cui_bounds(app->ui, label_id).y && cui_focused(app->ui) == input_id);
    cui_bridge_event_ex notice;
    char text[64];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &notice, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(notice.node.slot == input.slot && notice.type == CUI_BRIDGE_EVENT_CHANGE &&
           !strcmp(text, "alex@example.org.uk"));
    empty(app);

    step_width(app, 230);
    assert(bounds(app, page).y > bounds(app, nav).y);
    assert(bounds(app, input).width == 178 && cui_bounds(app->ui, help_id).h > wide_help.h);
    assert(cui_focused(app->ui) == input_id);
    size_t count;
    const cui_semantic *semantics = cui_semantics(app->ui, &count);
    const cui_semantic *edit_semantic = NULL;
    for (size_t i = 0; i < count; ++i)
        if (semantics[i].id == input_id)
            edit_semantic = &semantics[i];
    assert(edit_semantic && edit_semantic->details.labelled_by == label_id &&
           edit_semantic->details.parent == row_id &&
           edit_semantic->details.description.length == strlen(app->nodes[row.slot].detail));

    step_width(app, 640);
    assert(bounds(app, input).width == 268 && cui_focused(app->ui) == input_id);
    assert(cui_bridge_form_configure_layout_v1(app, form, NULL) == CUI_BRIDGE_OK);
    step_width(app, 640);
    assert(bounds(app, input).width == 420);
    step_width(app, 52);
    assert(cui_bridge_node_bounds(app, form, &box) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_get_text(app, input, text, sizeof text, &needed) == CUI_BRIDGE_OK &&
           !strcmp(text, "alex@example.org.uk"));
    empty(app);
    cui_bridge_destroy(app);
}

static cui_semantic description_label(cui_bridge_app *app, const char *name) {
    const size_t length = strlen(name);
    size_t count;
    const cui_semantic *items = cui_semantics(app->ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (items[i].role == CUI_ROLE_LABEL && items[i].name.length == length &&
            !memcmp(items[i].name.data, name, length))
            return items[i];
    return (cui_semantic){0};
}

static void responsive_project_details(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 980,
                                        .height = 800};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node nav = add(app, root, CUI_BRIDGE_COLUMN, "Navigation");
    const cui_bridge_node button = add(app, nav, CUI_BRIDGE_BUTTON, "Projects");
    assert(cui_bridge_set_text(app, button, "Projects") == CUI_BRIDGE_OK);
    const cui_bridge_node page = add(app, root, CUI_BRIDGE_COLUMN, "Details");
    const cui_bridge_responsive_pane_v1 panes[] = {{.pane = nav, .minimum = 156},
                                                   {.pane = page, .minimum = 300, .grow = 1}};
    const cui_bridge_container_layout_v1 inset = {.struct_size = sizeof inset,
                                                  .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
                                                  .padding_left = 12,
                                                  .padding_right = 8};
    assert(cui_bridge_set_gap(app, root, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_responsive_panes_v1(app, root, panes, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_container_layout_v1(app, page, &inset) == CUI_BRIDGE_OK);
    const cui_bridge_node list = add(app, page, CUI_BRIDGE_DESCRIPTION_LIST, "Metadata");
    const cui_bridge_node region = add(app, list, CUI_BRIDGE_ITEM, "region");
    const cui_bridge_node team = add(app, list, CUI_BRIDGE_ITEM, "team");
    const char *summary = "Southwest region and nearby cities";
    assert(cui_bridge_set_text(app, region, "Area") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, region, summary) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, team, "Team") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, team, "Core") == CUI_BRIDGE_OK);
    const cui_bridge_node below = add(app, page, CUI_BRIDGE_BUTTON, "Save");
    assert(cui_bridge_set_text(app, below, "Save") == CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 20,
        .line_height = 28,
    };
    assert(cui_bridge_set_text_defaults_v2(app, page, &type) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, list, -1, 1) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_visual_size(app, list, -2, 0) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_visual_size(app, list, -1, 0) == CUI_BRIDGE_OK);
    step_width(app, 980);
    const cui_bridge_rect wide = bounds(app, list);
    const cui_semantic wide_value = description_label(app, summary);
    assert(wide.width == 760 && wide_value.id && wide_value.bounds.w > 200);

    step_width(app, 380);
    const cui_bridge_rect narrow = bounds(app, list);
    const cui_semantic narrow_value = description_label(app, summary);
    const cui_semantic narrow_label = description_label(app, "Area");
    assert(bounds(app, page).y > bounds(app, nav).y && narrow.width == 328);
    assert(narrow_value.id == wide_value.id && narrow_label.id && narrow_label.bounds.w < 80);
    assert(narrow_value.bounds.w > 60 && narrow_value.bounds.h > wide_value.bounds.h);
    assert(narrow.height > wide.height && bounds(app, below).y >= narrow.y + narrow.height);

    assert(cui_bridge_set_visual_size(app, list, 260, 0) == CUI_BRIDGE_OK);
    assert(cui_get_redraw_schedule(app->ui).immediate);
    step_width(app, 980);
    assert(bounds(app, list).width == 260);
    assert(description_label(app, summary).bounds.w > 40);
    assert(cui_bridge_set_visual_size(app, list, 0, 0) == CUI_BRIDGE_OK);
    step_width(app, 980);
    assert(bounds(app, list).width == wide.width);
    empty(app);
    cui_bridge_destroy(app);
}

static void standalone_actions_reserve_viewport(bool trailing, bool progress_in_row) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 540,
                                        .height = 420};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node page = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Export");
    cui_bridge_node viewport;
    if (trailing)
        viewport = add(app, page, CUI_BRIDGE_SCROLLABLE, "Preview");
    const cui_bridge_node button = add(app, page, CUI_BRIDGE_BUTTON, "Save");
    const cui_bridge_node row =
        progress_in_row ? add(app, page, CUI_BRIDGE_ROW, "Export status") : page;
    const cui_bridge_node progress = add(app, row, CUI_BRIDGE_PROGRESS, "Export progress");
    if (progress_in_row) {
        assert(cui_bridge_set_gap(app, row, 8) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, row, -1, 0) == CUI_BRIDGE_OK);
        const cui_bridge_node stop = add(app, row, CUI_BRIDGE_BUTTON, "Cancel");
        assert(cui_bridge_set_text(app, stop, "Cancel") == CUI_BRIDGE_OK);
    }
    if (!trailing)
        viewport = add(app, page, CUI_BRIDGE_SCROLLABLE, "Preview");
    const cui_bridge_node label = add(app, viewport, CUI_BRIDGE_LABEL, "Summary");
    assert(cui_bridge_set_text(app, label, "Export preview") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, page, 7) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, button, "Save export") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, progress, .5) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, viewport, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, progress, -1, 0) == CUI_BRIDGE_OK);

    float previous_button = 0, previous_track = 0, previous_section = 0;
    const cui_id save = bridge_node(app, button)->id;
    for (unsigned frame = 0; frame < 4; ++frame) {
        if (frame == 1) {
            const cui_bridge_text_defaults_v2 type = {
                .struct_size = sizeof type,
                .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
                .font_size = 26,
                .line_height = 53.25f,
            };
            assert(cui_bridge_set_text_defaults_v2(app, page, &type) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_design_size(app, progress, CUI_BRIDGE_SIZE_3XL) == CUI_BRIDGE_OK);
            cui_focus(app->ui, save);
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
                   CUI_BRIDGE_OK);
        } else if (frame == 2) {
            assert(cui_bridge_set_visual_size(app, progress, -1, 64.5f) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_disabled(app, button, 1) == CUI_BRIDGE_OK);
            assert(cui_queue_accessibility_action(app->ui, save, CUI_ACCESSIBILITY_ACTIVATE));
        } else if (frame == 3) {
            assert(cui_bridge_set_visual_size(app, progress, -1, 0) == CUI_BRIDGE_OK);
        }
        app->height = frame == 1 || frame == 2 ? 520 : options.height;
        const float width = frame == 0 || frame == 3 ? 540 : 300;
        step_width(app, width);
        const cui_bridge_rect action = bounds(app, button), track = bounds(app, progress);
        const cui_bridge_rect view = bounds(app, viewport);
        const cui_bridge_rect section = progress_in_row ? bounds(app, row) : track;
        const cui_bridge_rect first = trailing ? view : action;
        const cui_bridge_rect last = trailing ? section : view;
        assert(first.y == 16 && fabsf(last.y + last.height - (app->height - 16)) < .01f);
        assert(fabsf(view.height + action.height + section.height + 14 - (app->height - 32)) <
               .01f);
        assert(fabsf(action.y + action.height + 7 - section.y) < .01f);
        assert(view.width == width - 32 && track.width > 0);
        if (frame == 1) {
            assert(action.height > previous_button && track.height > previous_track);
            assert(cui_focused(app->ui) == save);
            cui_bridge_event event;
            assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_OK &&
                   event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == button.slot);
        } else if (frame == 2) {
            assert(action.height == previous_button && track.height == 64.5f);
            assert(section.height > previous_section);
        } else if (frame == 3) {
            assert(track.height < previous_track && section.height < previous_section);
        }
        previous_button = action.height;
        previous_track = track.height;
        previous_section = section.height;
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void description_reserves_viewport(bool trailing, bool in_row) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 740,
                                        .height = 880};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node page = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Project");
    cui_bridge_node viewport;
    if (trailing)
        viewport = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Overview");
    const cui_bridge_node panel = in_row ? add(app, page, CUI_BRIDGE_ROW, "Project details") : page;
    if (in_row) {
        assert(cui_bridge_set_visual_size(app, panel, -1, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, panel, 8) == CUI_BRIDGE_OK);
        const cui_bridge_node edit = add(app, panel, CUI_BRIDGE_BUTTON, "Edit");
        assert(cui_bridge_set_text(app, edit, "Edit") == CUI_BRIDGE_OK);
    }
    const cui_bridge_node list = add(app, panel, CUI_BRIDGE_DESCRIPTION_LIST, "Metadata");
    const cui_bridge_node area = add(app, list, CUI_BRIDGE_ITEM, "Region");
    const char *summary = "Southwest and nearby cities";
    const char *updated = "Coastal communities after the latest regional review";
    assert(cui_bridge_set_text(app, area, "Area") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, area, summary) == CUI_BRIDGE_OK);
    const char *const labels[] = {"Owner", "Team", "Status"};
    for (size_t i = 0; i < sizeof labels / sizeof labels[0]; ++i) {
        const cui_bridge_node item = add(app, list, CUI_BRIDGE_ITEM, labels[i]);
        assert(cui_bridge_set_text(app, item, labels[i]) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_detail_text(app, item, i ? "Core" : "") == CUI_BRIDGE_OK);
    }
    if (!trailing)
        viewport = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Overview");
    const cui_bridge_node footer = add(app, page, CUI_BRIDGE_ROW, "Footer");
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 18,
        .line_height = 26,
    };
    assert(cui_bridge_set_text_defaults_v2(app, page, &type) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, page, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, viewport, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 24) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, list, in_row ? -1 : 0, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, viewport, "Project overview") == CUI_BRIDGE_OK);
    const float widths[] = {740, 445, 445, 740};
    cui_id value_id = 0;
    float wide_height = 0, narrow_height = 0;
    for (size_t i = 0; i < sizeof widths / sizeof widths[0]; ++i) {
        if (i == 2) {
            assert(cui_bridge_set_detail_text(app, area, updated) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_design_size(app, list, CUI_BRIDGE_SIZE_XL) == CUI_BRIDGE_OK);
        }
        if (i == 3)
            assert(cui_bridge_set_visual_size(app, list, 390, 0) == CUI_BRIDGE_OK);
        step_width(app, widths[i]);
        const cui_bridge_rect list_box = bounds(app, list), doc = bounds(app, viewport);
        const cui_bridge_rect section = in_row ? bounds(app, panel) : list_box;
        const cui_bridge_rect bottom = bounds(app, footer);
        const cui_bridge_rect first = trailing ? doc : section;
        const cui_bridge_rect second = trailing ? section : doc;
        assert(doc.height > 0 && list_box.height == section.height);
        assert(fabsf(first.y + first.height + 8 - second.y) < .01f);
        assert(fabsf(second.y + second.height + 8 - bottom.y) < .01f);
        assert(fabsf(bottom.y + bottom.height - (app->height - 16)) < .01f);
        const cui_semantic value = description_label(app, i < 2 ? summary : updated);
        if (!i) {
            value_id = value.id;
            wide_height = list_box.height;
        }
        assert(value_id && value.id == value_id && value.tab_index < 0);
        if (i == 1) {
            narrow_height = list_box.height;
            assert(narrow_height > wide_height);
        }
        if (i == 2)
            assert(list_box.height > narrow_height);
        if (i == 3)
            assert(list_box.width == 390);
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void progress_fits_shared_row(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 420,
                                        .height = 180};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "View");
    const cui_bridge_node row = add(app, root, CUI_BRIDGE_ROW, "Comparison");
    const cui_bridge_node fixed = add(app, row, CUI_BRIDGE_PROGRESS, "Previous");
    const cui_bridge_node live = add(app, row, CUI_BRIDGE_PROGRESS, "Current");
    assert(cui_bridge_set_visual_size(app, row, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, fixed, 100, 11) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, live, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, live, -2, 0) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_visual_size(app, live, -1, -1) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_value(app, live, .5) == CUI_BRIDGE_OK);
    const cui_id live_id = bridge_node(app, live)->id;
    const cui_id fill = cui_progress_part_id(live_id, CUI_PROGRESS_FILL);

    step_width(app, 420);
    assert(bounds(app, fixed).width == 100 && bounds(app, fixed).height == 11);
    const cui_bridge_rect wide = bounds(app, live);
    assert(wide.x == bounds(app, fixed).x + 108);
    assert(wide.width == 280 && cui_bounds(app->ui, fill).w == 140);
    step_width(app, 240);
    assert(bounds(app, live).x == wide.x && bounds(app, live).width == 100);
    assert(cui_bounds(app->ui, fill).w == 50);
    step_width(app, 140);
    cui_bridge_rect omitted;
    assert(cui_bridge_node_bounds(app, live, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bounds(app->ui, fill).w == 0);

    assert(cui_bridge_set_visual_size(app, fixed, 0, 0) == CUI_BRIDGE_OK);
    assert(cui_get_redraw_schedule(app->ui).immediate);
    step_width(app, 200);
    assert(bounds(app, fixed).width == 160 && bounds(app, fixed).height == 8);
    assert(cui_bridge_node_bounds(app, live, &omitted) == CUI_BRIDGE_INVALID_STATE);
    step_width(app, 420);
    assert(bounds(app, live).width == 220 && cui_bounds(app->ui, fill).w == 110);

    assert(cui_bridge_progress_set_motion_v1(app, live, CUI_BRIDGE_PROGRESS_ANIMATED_V1, .1f) ==
           CUI_BRIDGE_OK);
    step_width(app, 420);
    assert(cui_bridge_set_value(app, live, 1) == CUI_BRIDGE_OK);
    step_width(app, 400);
    assert(bounds(app, live).width == 200 && cui_bounds(app->ui, fill).w == 100);
    step_width(app, 360);
    assert(bounds(app, live).width == 160);
    const float animated = cui_bounds(app->ui, fill).w;
    assert(animated > 80 && animated < 160);
    double value;
    assert(cui_bridge_get_value(app, live, &value) == CUI_BRIDGE_OK && value == 1);
    empty(app);
    cui_bridge_destroy(app);
}

static void editing_fields_share_a_responsive_row(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 744,
                                        .height = 440};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root");
    const cui_bridge_node row = add(app, root, CUI_BRIDGE_ROW, "Workspace editors");
    const cui_bridge_node area = add(app, row, CUI_BRIDGE_TEXTAREA, "Draft notes");
    const cui_bridge_node guide = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Review guide");
    const cui_bridge_node input = add(app, row, CUI_BRIDGE_INPUT, "Title");
    const cui_bridge_node next = add(app, root, CUI_BRIDGE_BUTTON, "Apply");
    const cui_bridge_container_layout_v1 insets = {.struct_size = sizeof insets,
                                                   .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
                                                   .padding_left = 7,
                                                   .padding_right = 9};
    const cui_bridge_text_defaults_v2 type = {.struct_size = sizeof type,
                                              .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                              .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                                                        CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
                                              .font_size = 18,
                                              .line_height = 24};
    cui_bridge_textarea_layout_v1 multiline = {.struct_size = sizeof multiline,
                                               .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                               .width = -1,
                                               .min_rows = 1,
                                               .max_rows = 16,
                                               .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1};
    cui_bridge_input_layout_v1 single = {
        .struct_size = sizeof single, .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1, .width = 176};
    const char *draft = "Publish the revised overview after reviewing the copy, the account "
                        "settings, and all workspace links in the release checklist.";
    assert(cui_bridge_set_visual_size(app, row, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 10) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_container_layout_v1(app, row, &insets) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text_defaults_v2(app, row, &type) == CUI_BRIDGE_OK);
    assert(cui_bridge_textarea_configure_layout_v1(app, area, &multiline) == CUI_BRIDGE_OK);
    assert(cui_bridge_input_configure_layout_v1(app, input, &single) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, guide, -1, 48) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, guide, draft) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, area, draft) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, input, "Title") == CUI_BRIDGE_OK);
    const cui_id area_id = bridge_node(app, area)->id;
    const cui_id input_id = bridge_node(app, input)->id;

    step_width(app, 744);
    const cui_text_view_state *view = &bridge_node(app, guide)->text_view->state;
    const cui_textarea_state *edit = &bridge_node(app, area)->textarea_state;
    const cui_bridge_rect wide = bounds(app, area);
    const float below = bounds(app, next).y;
    assert(wide.width == 250 && bounds(app, input).width == 176);
    assert(bounds(app, guide).width == wide.width && view->width > wide.width - 16);
    assert(edit->wrap_width > wide.width - 32 && edit->wrap_width < wide.width);
    assert(view->workspace.glyphs[0].line_height == 24);
    const float wide_text_height = view->height;
    assert(bounds(app, guide).x == wide.x + wide.width + 10);

    assert(cui_edit_select(bridge_node(app, area)->edit, strlen(draft), strlen(draft)) ==
           CUI_EDIT_OK);
    cui_focus(app->ui, area_id);
    assert(cui_bridge_queue_text(app, "!") == CUI_BRIDGE_OK);
    single.width = 224;
    assert(cui_bridge_input_configure_layout_v1(app, input, &single) == CUI_BRIDGE_OK);
    step_width(app, 524);
    const cui_bridge_rect narrow = bounds(app, area), doc = bounds(app, guide);
    assert(narrow.width == 116 && doc.width == 116 && view->width > doc.width - 16);
    assert(bounds(app, input).x == doc.x + doc.width + 10);
    assert(narrow.height > wide.height && view->height > wide_text_height &&
           bounds(app, next).y > below);
    assert(edit->wrap_width < narrow.width && edit->wrap_width > narrow.width - 32);
    assert(cui_focused(app->ui) == area_id);
    cui_bridge_event_ex event;
    char current[192];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, current, sizeof current, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == area.slot);
    assert(strlen(current) == strlen(draft) + 1 && current[strlen(draft)] == '!');
    empty(app);

    assert(cui_bridge_queue_text(app, " hidden") == CUI_BRIDGE_OK);
    step_width(app, 292);
    cui_bridge_rect omitted;
    assert(cui_bridge_node_bounds(app, area, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_bounds(app, guide, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_focused(app->ui) != area_id);
    empty(app);

    assert(cui_bridge_input_configure_layout_v1(app, input, NULL) == CUI_BRIDGE_OK);
    step_width(app, 744);
    assert(bounds(app, area).width == 198 && bounds(app, input).width == 280);
    assert(cui_bridge_get_text(app, area, current, sizeof current, &needed) == CUI_BRIDGE_OK);
    assert(strlen(current) == strlen(draft) + 1 && current[strlen(draft)] == '!');
    single.width = -1;
    multiline.width = 176;
    step_width(app, 744); /* Settle redraw requests from remounting. */
    assert(!cui_get_redraw_schedule(app->ui).immediate);
    assert(cui_bridge_textarea_configure_layout_v1(app, area, &multiline) == CUI_BRIDGE_OK);
    assert(cui_get_redraw_schedule(app->ui).immediate);
    assert(cui_bridge_input_configure_layout_v1(app, input, &single) == CUI_BRIDGE_OK);
    step_width(app, 744);
    assert(bounds(app, area).width == 176 && bounds(app, input).width == 250);
    assert(bounds(app, guide).width == 250 && view->width > 234);
    cui_focus(app->ui, input_id);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_END, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, " updated") == CUI_BRIDGE_OK);
    step_width(app, 524);
    assert(bounds(app, input).width == 140 && bounds(app, guide).width == 140);
    assert(cui_focused(app->ui) == input_id && view->width > 124 && view->width <= 140);
    assert(cui_bridge_poll_event_ex(app, &event, current, sizeof current, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == input.slot &&
           !strcmp(current, "Title updated"));
    empty(app);

    assert(cui_bridge_queue_text(app, " hidden") == CUI_BRIDGE_OK);
    step_width(app, 244);
    assert(cui_bridge_node_bounds(app, input, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_focused(app->ui) != input_id);
    empty(app);
    step_width(app, 524);
    assert(cui_bridge_get_text(app, input, current, sizeof current, &needed) == CUI_BRIDGE_OK);
    assert(!strcmp(current, "Title updated"));
    empty(app);
    cui_bridge_destroy(app);
}

static void number_fits_shared_row(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 408,
                                        .height = 180};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "View");
    const cui_bridge_node row = add(app, root, CUI_BRIDGE_ROW, "Quantities");
    const cui_bridge_node fixed = add(app, row, CUI_BRIDGE_NUMBER_INPUT, "Minimum");
    const cui_bridge_node quantity = add(app, row, CUI_BRIDGE_NUMBER_INPUT, "Quantity");
    const cui_id id = bridge_node(app, quantity)->id;
    const cui_id frame = cui_numeric_part_id(id, 0), plus = cui_numeric_part_id(id, 2);
    assert(cui_bridge_set_visual_size(app, row, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, fixed, 120, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, quantity, -2, 0) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_visual_size(app, quantity, -1, 30) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_visual_size(app, quantity, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, quantity, 12) == CUI_BRIDGE_OK);
    step_width(app, 408);
    const cui_rect wide = cui_bounds(app->ui, frame);
    assert(wide.w == 248);
    assert(wide.x ==
           cui_bounds(app->ui, cui_numeric_part_id(bridge_node(app, fixed)->id, 0)).x + 128);
    assert(cui_bounds(app->ui, plus).w == 32);

    cui_focus(app->ui, id);
    assert(cui_edit_select(bridge_node(app, quantity)->edit, 0, 2) == CUI_EDIT_OK);
    assert(cui_bridge_queue_text(app, "-") == CUI_BRIDGE_OK);
    step_width(app, 204);
    const cui_rect narrow = cui_bounds(app->ui, frame);
    const cui_rect button = cui_bounds(app->ui, plus);
    const cui_bridge_rect field = bounds(app, quantity);
    assert(narrow.x == wide.x && narrow.w == 44);
    assert(cui_focused(app->ui) == id && field.width > 0 && button.w > 0 && button.w < 32);
    assert(field.x + field.width <= button.x + .05f);
    assert(button.x + button.w <= narrow.x + narrow.w);
    assert(!strcmp(cui_edit_get_text(bridge_node(app, quantity)->edit).data, "-"));
    empty(app);

    const float x = button.x + button.w / 2, y = button.y + button.h / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step_width(app, 160);
    assert(cui_bounds(app->ui, frame).w == 0 && cui_bounds(app->ui, plus).w == 0);
    assert(cui_focused(app->ui) != id);
    empty(app);

    step_width(app, 204);
    assert(!strcmp(cui_edit_get_text(bridge_node(app, quantity)->edit).data, "-"));
    empty(app);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step_width(app, 204);
    cui_bridge_event_ex event;
    char text[64];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == quantity.slot);
    double value;
    assert(cui_bridge_get_value(app, quantity, &value) == CUI_BRIDGE_OK && value == 13);
    empty(app);
    assert(cui_bridge_set_visual_size(app, quantity, 0, 0) == CUI_BRIDGE_OK);
    assert(cui_get_redraw_schedule(app->ui).immediate);
    step_width(app, 408);
    assert(cui_bounds(app->ui, frame).w == 200);
    empty(app);
    cui_bridge_destroy(app);
}

static void automatic_number_reserves_its_current_row_width(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 820,
                                        .height = 450};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root");
    const cui_bridge_node row = add(app, root, CUI_BRIDGE_ROW, "Shipment summary");
    const cui_bridge_node summary = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Summary");
    const cui_bridge_node number = add(app, row, CUI_BRIDGE_NUMBER_INPUT, "Packages");
    const cui_id number_id = bridge_node(app, number)->id;
    const cui_id frame = cui_numeric_part_id(number_id, 0);
    assert(cui_bridge_set_visual_size(app, row, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, summary, -1, 240) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(
               app, summary,
               "Review the complete packing list and double-check the requested quantities "
               "with your teammates before publishing the shipment summary to the workspace.") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, number, 12) == CUI_BRIDGE_OK);

    step_width(app, 820);
    const cui_text_view_state *state = &bridge_node(app, summary)->text_view->state;
    assert(cui_bounds(app->ui, frame).w == 200);
    assert(state->viewport.w == 580);
    const float height = state->height;
    cui_focus(app->ui, number_id);
    assert(cui_edit_select(bridge_node(app, number)->edit, 0, 2) == CUI_EDIT_OK);
    assert(cui_bridge_queue_text(app, "-") == CUI_BRIDGE_OK);

    assert(cui_bridge_set_design_size(app, number, CUI_BRIDGE_SIZE_5XL) == CUI_BRIDGE_OK);
    step_width(app, 736);
    const cui_bridge_rect text = bounds(app, summary);
    const cui_rect input = cui_bounds(app->ui, frame);
    assert(input.w == 466 && input.x == text.x + text.width + 8);
    assert(text.width == 230 && state->viewport.w == text.width && state->height > height);
    assert(cui_focused(app->ui) == number_id);
    assert(!strcmp(cui_edit_get_text(bridge_node(app, number)->edit).data, "-"));
    empty(app);

    assert(cui_bridge_set_design_size(app, number, CUI_BRIDGE_SIZE_INHERIT) == CUI_BRIDGE_OK);
    step_width(app, 820);
    assert(cui_bounds(app->ui, frame).w == 200 && state->viewport.w == 580);
    assert(cui_focused(app->ui) == number_id);
    empty(app);
    cui_bridge_destroy(app);
}

static void reading_reflows_beside_media(bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 620,
                                        .height = 350};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node row = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Article");
    const cui_bridge_node document = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Article body");
    const cui_bridge_node pane = nested ? add(app, row, CUI_BRIDGE_COLUMN, "Media") : row;
    const cui_bridge_node avatar = add(app, pane, CUI_BRIDGE_AVATAR, "Author");
    const cui_bridge_node image = add(app, pane, CUI_BRIDGE_IMAGE, "Artwork");
    const cui_bridge_node icon = add(app, pane, CUI_BRIDGE_ICON, "Indicator");
    assert(cui_bridge_set_gap(app, row, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, 180) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, avatar, "Dana Walsh") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, icon, "check") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document,
                               "**Review** the complete article with your team. Publish the new "
                               "photography alongside the field notes and interviews from this "
                               "month's trip to the mountains and send the link to readers.") ==
           CUI_BRIDGE_OK);
    if (nested) {
        const cui_bridge_container_layout_v1 layout = {.struct_size = sizeof layout,
                                                       .schema_version =
                                                           CUI_BRIDGE_CONTAINER_LAYOUT_V1,
                                                       .padding_left = 7,
                                                       .padding_right = 9};
        assert(cui_bridge_set_container_layout_v1(app, pane, &layout) == CUI_BRIDGE_OK);
    }

    const cui_text_view_state *state = &bridge_node(app, document)->text_view->state;
    const cui_id document_id = bridge_node(app, document)->id;
    const float initial_icon_width = app->theme.font_size;
    float initial_height = 0;
    for (unsigned pass = 0; pass < 3; ++pass) {
        if (pass == 1) {
            uint8_t pixels[100 * 2 * 4];
            memset(pixels, 255, sizeof pixels);
            assert(cui_bridge_set_image_rgba(app, image, pixels, 100, 2, 400, sizeof pixels) ==
                   CUI_BRIDGE_OK);
            assert(cui_bridge_set_design_size(app, avatar, CUI_BRIDGE_SIZE_LG) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_visual_size(app, avatar, 32, 32) == CUI_BRIDGE_OK);
            const cui_bridge_text_defaults_v2 type = {.struct_size = sizeof type,
                                                      .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                                      .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE,
                                                      .font_size = 24};
            assert(cui_bridge_set_text_defaults_v2(app, pane, &type) == CUI_BRIDGE_OK);
        } else if (pass == 2) {
            const char svg[] = "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 12 12'>"
                               "<path d='M0 0h12v12z'/></svg>";
            const cui_bridge_icon_limits_v1 limits = {.struct_size = sizeof limits,
                                                      .schema_version = 1};
            cui_bridge_icon_handle_v1 handle;
            assert(cui_bridge_icon_create_v1(app, &limits, &handle) == CUI_BRIDGE_OK);
            assert(cui_bridge_icon_set_source_v1(app, handle, CUI_BRIDGE_ICON_DATA_V1, svg,
                                                 sizeof svg - 1) == CUI_BRIDGE_OK);
            const cui_bridge_icon_options_v1 presentation = {
                .struct_size = sizeof presentation,
                .schema_version = 1,
                .flags = CUI_BRIDGE_ICON_CONSTRAINTS_V1,
                .constraints = {.struct_size = sizeof presentation.constraints,
                                .schema_version = 1,
                                .flags = CUI_BRIDGE_ICON_MIN_WIDTH_V1,
                                .min_width = 110}};
            assert(cui_bridge_icon_configure_node_v1(app, icon, handle, &presentation, "Artwork",
                                                     7) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_visual_size(app, image, 48, 28) == CUI_BRIDGE_OK);
        }
        const float viewport = pass ? 490 : options.width;
        step_width(app, viewport);
        const cui_bridge_rect text = bounds(app, document), author = bounds(app, avatar),
                              photo = bounds(app, image), symbol = bounds(app, icon);
        assert(author.width == (pass ? 80 : 40));
        assert(photo.width == (pass == 2 ? 48 : pass ? 100 : 64));
        assert(symbol.width == (pass == 2 ? 110 : pass ? 24 : initial_icon_width));
        const float reserved = nested ? fmaxf(author.width, fmaxf(photo.width, symbol.width)) + 16
                                      : author.width + photo.width + symbol.width + 16;
        assert(text.width + 8 + reserved == viewport - 32);
        assert(author.x == text.x + text.width + 8 + (nested ? 7 : 0));
        assert(state->viewport.w == text.width);
        if (!pass) {
            initial_height = state->height;
            cui_focus(app->ui, document_id);
            assert(cui_bridge_text_view_select(app, document, 0, 6) == CUI_BRIDGE_OK);
        } else {
            assert(state->height > initial_height);
            assert(cui_focused(app->ui) == document_id);
        }
        empty(app);
    }
    char copied[16];
    uint32_t needed;
    assert(cui_bridge_text_view_copy_selection(app, document, copied, sizeof copied, &needed) ==
           CUI_BRIDGE_OK);
    assert(needed == sizeof "Review" && !strcmp(copied, "Review"));
    cui_bridge_destroy(app);
}

static void reading_reflows_beside_attachment(bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 660,
                                        .height = 430};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node row = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Review");
    const cui_bridge_node document = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Summary");
    const cui_bridge_node pane = nested ? add(app, row, CUI_BRIDGE_COLUMN, "Files") : row;
    const cui_bridge_node card = add(app, pane, CUI_BRIDGE_ATTACHMENT, "Draft");
    const cui_bridge_container_layout_v1 padding = {.struct_size = sizeof padding,
                                                    .schema_version =
                                                        CUI_BRIDGE_CONTAINER_LAYOUT_V1,
                                                    .padding_left = 5,
                                                    .padding_right = 7};
    if (nested)
        assert(cui_bridge_set_container_layout_v1(app, pane, &padding) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 10) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, 280) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document,
                               "Review the full report with your team before you publish. "
                               "Add the final photos and quotes to the case study. Let the "
                               "team know when the page goes live so they can share it.") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, card, "Report draft") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, card, CUI_BRIDGE_SIZE_MD) == CUI_BRIDGE_OK);
    assert(cui_bridge_attachment_set_actions_v1(
               app, card, CUI_BRIDGE_ATTACHMENT_OPEN_V1 | CUI_BRIDGE_ATTACHMENT_REMOVE_V1) ==
           CUI_BRIDGE_OK);
    const uint8_t preview[] = {0, 70, 100, 255};
    assert(cui_bridge_attachment_set_preview_rgba_v1(app, card, preview, 1, 1, 4, sizeof preview) ==
           CUI_BRIDGE_OK);
    const cui_id card_id = bridge_node(app, card)->id;
    const cui_text_view_state *state = &bridge_node(app, document)->text_view->state;
    step_width(app, options.width);
    const cui_bridge_rect wide = bounds(app, document), attachment = bounds(app, card);
    const float inset = nested ? 5 : 0, outer_inset = nested ? 12 : 0;
    assert(wide.width + attachment.width + 6 + 10 + outer_inset == options.width - 32);
    assert(state->viewport.w == wide.width);
    assert(attachment.x == wide.x + wide.width + 10 + inset);
    const float wide_height = state->height;
    empty(app);

    const cui_bridge_attachment_config_v1 vertical = {.struct_size = sizeof vertical,
                                                      .schema_version = 1,
                                                      .flags = CUI_BRIDGE_ATTACHMENT_VERTICAL_V1};
    assert(cui_bridge_attachment_configure_v1(app, card, &vertical) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, card, 201, 0) == CUI_BRIDGE_OK);
    assert(cui_queue_accessibility_action(app->ui, card_id, CUI_ACCESSIBILITY_ACTIVATE));
    step_width(app, 448);
    const cui_bridge_rect narrow = bounds(app, document), photo = bounds(app, card);
    assert(photo.width == 201 && narrow.width == 448 - 32 - 10 - outer_inset - 6 - photo.width);
    assert(photo.x == narrow.x + narrow.width + 10 + inset);
    assert(state->viewport.w == narrow.width && state->height > wide_height);
    cui_bridge_notification_v1 notice;
    uint32_t needed;
    char text[32];
    assert(cui_bridge_poll_value_notification_v1(app, sizeof notice,
                                                 CUI_BRIDGE_VALUE_ATTACHMENT_ACTION_V1, &notice,
                                                 text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(notice.node.slot == card.slot && notice.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_ATTACHMENT_ACTION &&
           notice.payload.attachment_action.action == CUI_BRIDGE_ATTACHMENT_OPEN_V1 &&
           notice.payload.attachment_action.source ==
               CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1);
    empty(app);

    assert(cui_bridge_set_disabled(app, card, true) == CUI_BRIDGE_OK);
    step_width(app, 448);
    assert(bounds(app, document).width == narrow.width + 6);
    assert(state->viewport.w == narrow.width + 6);
    empty(app);

    assert(cui_bridge_set_visual_size(app, card, 0, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_attachment_configure_v1(app, card, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, card, "") == CUI_BRIDGE_OK);
    cui_bridge_node actions;
    assert(cui_bridge_attachment_slot_create_v1(app, card, CUI_BRIDGE_ATTACHMENT_SLOT_ACTIONS_V1,
                                                "Operations", 72, &actions) == CUI_BRIDGE_OK);
    const cui_bridge_node button = add(app, actions, CUI_BRIDGE_BUTTON, "Details");
    assert(cui_bridge_set_text(app, button, "Details") == CUI_BRIDGE_OK);
    step_width(app, 448);
    const float action_only_width = bounds(app, card).width;
    assert(action_only_width > 72);
    assert(bounds(app, document).width + action_only_width + 10 + outer_inset == 448 - 32);
    assert(state->viewport.w == bounds(app, document).width);
    empty(app);
    cui_bridge_destroy(app);
}

static void reading_reflows_beside_toolbar(bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 760,
                                        .height = 420};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node row = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Reports");
    const cui_bridge_node pane =
        add(app, row, nested ? CUI_BRIDGE_COMMAND : CUI_BRIDGE_TEXT_VIEW, "Reports pane");
    assert(cui_bridge_set_visual_size(app, pane, -1, 200) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 12) == CUI_BRIDGE_OK);
    cui_bridge_node document = pane;
    if (nested) {
        cui_bridge_node header;
        assert(cui_bridge_command_slot_create_v1(app, pane, CUI_BRIDGE_COMMAND_HEADER_V1,
                                                 "Instructions", &header) == CUI_BRIDGE_OK);
        document = add(app, header, CUI_BRIDGE_TEXT_VIEW, "How to publish");
        assert(cui_bridge_set_visual_size(app, document, -1, 94) == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_set_text(app, document,
                               "Open the latest report before publishing. Check that the current "
                               "draft contains the updated forecast and all the release notes.") ==
           CUI_BRIDGE_OK);
    const cui_bridge_node controls = nested ? add(app, row, CUI_BRIDGE_COLUMN, "Tools") : row;
    const cui_bridge_node toolbar = add(app, controls, CUI_BRIDGE_TOOLBAR, "Editing tools");
    const cui_bridge_node label = add(app, toolbar, CUI_BRIDGE_ITEM, "Mode");
    const cui_bridge_node actions = add(app, toolbar, CUI_BRIDGE_ITEM, "Actions");
    const cui_bridge_node button = add(app, actions, CUI_BRIDGE_BUTTON, "Save report");
    const cui_bridge_node search = add(app, actions, CUI_BRIDGE_INPUT, "Filter reports");
    assert(cui_bridge_set_text(app, label, "Draft") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, button, "Save") == CUI_BRIDGE_OK);
    const cui_bridge_input_layout_v1 search_layout = {.struct_size = sizeof search_layout,
                                                      .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1,
                                                      .width = 112};
    assert(cui_bridge_input_configure_layout_v1(app, search, &search_layout) == CUI_BRIDGE_OK);
    const cui_bridge_container_layout_v1 padding = {.struct_size = sizeof padding,
                                                    .schema_version =
                                                        CUI_BRIDGE_CONTAINER_LAYOUT_V1,
                                                    .padding_left = 6.75f,
                                                    .padding_right = 9.25f};
    if (nested)
        assert(cui_bridge_set_container_layout_v1(app, controls, &padding) == CUI_BRIDGE_OK);

    step_width(app, options.width);
    const cui_text_view_state *view = &bridge_node(app, document)->text_view->state;
    const cui_bridge_rect initial = bounds(app, toolbar);
    const float outer_padding = nested ? 15 : 0;
    const float frame_border = nested ? 2 : 0;
    assert(view->viewport.w == bounds(app, pane).width - frame_border);
    assert(fabsf(view->viewport.w + initial.width + outer_padding + frame_border + 12 -
                 (options.width - 32)) < .02f);
    const float height = view->height;
    empty(app);

    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT |
                  CUI_BRIDGE_TEXT_DEFAULT_WEIGHT,
        .weight = CUI_BRIDGE_FONT_WEIGHT_BOLD,
        .font_size = 21.5f,
        .line_height = 32,
    };
    assert(cui_bridge_set_text_defaults_v2(app, controls, &type) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, toolbar, CUI_BRIDGE_SIZE_XL) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, label, "Ready to publish") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, button, "Save report") == CUI_BRIDGE_OK);
    const cui_id action_id = bridge_node(app, button)->id;
    cui_focus(app->ui, action_id);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, 674);
    const cui_bridge_rect bar = bounds(app, toolbar);
    const cui_bridge_rect panel = bounds(app, pane);
    assert(bar.width > initial.width);
    assert(fabsf(bar.x - (panel.x + panel.width + 12 + (nested ? 6 : 0))) < .02f);
    assert(fabsf(panel.width + bar.width + outer_padding + 12 - (674 - 32)) < .02f);
    assert(view->viewport.w == panel.width - frame_border && view->height > height);
    assert(cui_focused(app->ui) == action_id);
    cui_bridge_event_ex event;
    char text[64];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == button.slot);
    empty(app);

    assert(cui_bridge_set_text(app, label, "") == CUI_BRIDGE_OK);
    step_width(app, 674);
    const float cleared_width = bounds(app, toolbar).width;
    assert(cleared_width < bar.width);
    assert(fabsf(bounds(app, pane).width + cleared_width + outer_padding + 12 - (674 - 32)) < .02f);
    assert(view->viewport.w == bounds(app, pane).width - frame_border);
    empty(app);
    cui_bridge_destroy(app);
}

static void reading_reflows_beside_group_box(bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 720,
                                        .height = 440,
                                        .max_nodes = 32};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node row = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Reports");
    const cui_bridge_node document = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Reading");
    assert(cui_bridge_set_visual_size(app, document, -1, 200) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document,
                               "Check that the current draft contains the updated forecast and "
                               "the full release notes before publishing the report.") ==
           CUI_BRIDGE_OK);
    const cui_bridge_node rail = nested ? add(app, row, CUI_BRIDGE_COLUMN, "Tools rail") : row;
    const cui_bridge_node group = add(app, rail, CUI_BRIDGE_GROUP_BOX, "Actions");
    const cui_bridge_node button = add(app, group, CUI_BRIDGE_BUTTON, "Publish");
    assert(cui_bridge_set_text(app, group, "Tools") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, button, "Publish this report") == CUI_BRIDGE_OK);

    step_width(app, 720);
    const cui_text_view_state *view = &bridge_node(app, document)->text_view->state;
    const float initial_height = view->height;
    const float initial_group = bounds(app, group).width;
    const float inset = truncf(app->theme.padding);
    assert(fabsf(initial_group - bounds(app, button).width - 2 * inset) < .02f);
    assert(fabsf(view->viewport.w + initial_group + 12 - (720 - 32)) < .02f);
    empty(app);

    const cui_bridge_text_defaults_v2 typography = {
        .struct_size = sizeof typography,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_WEIGHT,
        .font_size = 22,
        .weight = CUI_BRIDGE_FONT_WEIGHT_BOLD,
    };
    assert(cui_bridge_set_text_defaults_v2(app, rail, &typography) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, group, "Publication and approval tools") == CUI_BRIDGE_OK);
    const cui_id action = bridge_node(app, button)->id;
    cui_focus(app->ui, action);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, 554);
    const cui_bridge_rect panel = bounds(app, document), tools = bounds(app, group);
    assert(tools.width > initial_group && tools.width > bounds(app, button).width + 2 * inset);
    assert(fabsf(tools.x - (panel.x + panel.width + 12)) < .02f);
    assert(fabsf(panel.width + tools.width + 12 - (554 - 32)) < .02f);
    assert(fabsf(view->viewport.w - panel.width) < .02f && view->height > initial_height);
    assert(cui_focused(app->ui) == action);
    cui_bridge_event_ex event;
    char payload[32];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == button.slot);
    empty(app);

    /* An explicit extent wins over any natural child or title width. */
    assert(cui_bridge_set_visual_size(app, group, 172, 0) == CUI_BRIDGE_OK);
    step_width(app, 554);
    assert(bounds(app, group).width == 172 && view->viewport.w == 554 - 32 - 12 - 172);
    empty(app);
    cui_bridge_destroy(app);
}

static void group_box_reflows_its_padded_body(bool row) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 720,
                                        .height = 420};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root =
        add(app, (cui_bridge_node){0}, row ? CUI_BRIDGE_ROW : CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node group = add(app, root, CUI_BRIDGE_GROUP_BOX, "Review this draft");
    const cui_bridge_node body = add(app, group, CUI_BRIDGE_COLUMN, "Padded body");
    const cui_bridge_node document = add(app, body, CUI_BRIDGE_TEXT_VIEW, "Draft");
    const cui_bridge_node publish = add(app, body, CUI_BRIDGE_BUTTON, "Publish");
    const float side_width = 142, gap = 12;
    if (row) {
        const cui_bridge_node side = add(app, root, CUI_BRIDGE_COLUMN, "Status");
        assert(cui_bridge_set_visual_size(app, side, side_width, 0) == CUI_BRIDGE_OK);
        (void)add(app, side, CUI_BRIDGE_LABEL, "Review pending");
    }
    assert(cui_bridge_set_gap(app, root, gap) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, group, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, body, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, 145) == CUI_BRIDGE_OK);
    const cui_bridge_container_layout_v1 insets = {
        .struct_size = sizeof insets,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_left = 5,
        .padding_right = 9,
    };
    assert(cui_bridge_set_container_layout_v1(app, body, &insets) == CUI_BRIDGE_OK);
    const cui_bridge_scrollbar_style_v1 scrollbar = {
        .struct_size = sizeof scrollbar,
        .schema_version = 1,
        .visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1,
    };
    assert(cui_bridge_set_scrollbar_style_v1(app, document, &scrollbar) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document,
                               "Review the publication notes and check all project settings. "
                               "The current forecast and final estimates should be included "
                               "before you share the draft with the rest of the team.") ==
           CUI_BRIDGE_OK);
    const cui_bridge_shadow_target_v1 surface = {sizeof surface, 1, CUI_BRIDGE_SHADOW_ROOT, 0};
    cui_bridge_box_shadows_v1 shadow;
    assert(cui_bridge_shadow_preset_v1(CUI_SHADOW_SM, 4, 4, 4, 4, sizeof shadow, &shadow) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_target_box_shadows_v1(app, group, sizeof surface, &surface, sizeof shadow,
                                                &shadow) == CUI_BRIDGE_OK);
    const float gutter = 32 + (row ? side_width + gap : 0);
    const float inset = truncf(app->theme.padding);
    step_width(app, 720);
    const cui_text_view_state *view = &bridge_node(app, document)->text_view->state;
    const float initial_height = view->height;
    assert(bounds(app, group).width == 720 - gutter);
    assert(view->viewport.w == 720 - gutter - 2 * inset - 14);
    empty(app);

    const cui_bridge_rect trigger = bounds(app, publish);
    const float x = trigger.x + trigger.width * .5f, y = trigger.y + trigger.height * .5f;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step_width(app, gutter + 188);
    const cui_bridge_rect card = bounds(app, group), draft = bounds(app, document);
    assert(card.width == 188 && bounds(app, body).width == 188 - 2 * inset);
    assert(draft.x == card.x + inset + 5 && draft.width == card.width - 2 * inset - 14);
    assert(view->viewport.w == draft.width && view->height > initial_height);
    const cui_id publish_id = bridge_node(app, publish)->id;
    assert(cui_focused(app->ui) == publish_id);
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == publish.slot);
    empty(app);

    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, gutter);
    cui_bridge_rect omitted;
    assert(cui_bridge_node_bounds(app, group, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_bounds(app, document, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_bounds(app, publish, &omitted) == CUI_BRIDGE_INVALID_STATE);
    empty(app);

    step_width(app, 720);
    assert(bounds(app, group).width == 720 - gutter);
    assert(view->viewport.w == bounds(app, document).width && view->height == initial_height);
    assert(cui_focused(app->ui) != publish_id);
    empty(app);
    cui_bridge_destroy(app);
}

static void disclosure_panel_reflows(bool accordion, bool row) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 720,
                                        .height = 420};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root =
        add(app, (cui_bridge_node){0}, row ? CUI_BRIDGE_ROW : CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node disclosure =
        add(app, root, accordion ? CUI_BRIDGE_ACCORDION : CUI_BRIDGE_COLLAPSIBLE, "Preferences");
    const cui_bridge_node trigger =
        accordion ? add(app, disclosure, CUI_BRIDGE_ITEM, "Review settings") : disclosure;
    const cui_bridge_node doc = add(app, trigger, CUI_BRIDGE_TEXT_VIEW, "Guide");
    const cui_bridge_node save = add(app, trigger, CUI_BRIDGE_BUTTON, "Save");
    cui_bridge_node side = {0};
    const float side_width = 136, gap = 12;
    const cui_bridge_scrollbar_style_v1 scrollbar = {
        .struct_size = sizeof scrollbar,
        .schema_version = 1,
        .visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1,
    };
    if (row) {
        side = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Status");
        assert(cui_bridge_set_visual_size(app, side, side_width, 88) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_scrollbar_style_v1(app, side, &scrollbar) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, side, "Your preferences apply to the whole workspace.") ==
               CUI_BRIDGE_OK);
    }
    assert(cui_bridge_set_gap(app, root, gap) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, trigger, "Review settings") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, save, "Save") == CUI_BRIDGE_OK);
    cui_bridge_disclosure_config_v1 config = {
        .struct_size = sizeof config,
        .schema_version = 1,
        .flags =
            CUI_BRIDGE_DISCLOSURE_CUSTOM_CARD_V1 | CUI_BRIDGE_DISCLOSURE_CLIP_CARD_V1 |
            (accordion ? CUI_BRIDGE_DISCLOSURE_JOINED_V1 | CUI_BRIDGE_DISCLOSURE_ALLOW_COLLAPSE_V1
                       : CUI_BRIDGE_DISCLOSURE_BORDERLESS_V1),
        .width = -1,
        .card_padding = 7.5f,
        .card_gap = 5,
    };
    assert(cui_bridge_disclosure_configure_v1(app, disclosure, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_checked(app, trigger, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, doc, -1, 150) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_scrollbar_style_v1(app, doc, &scrollbar) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, doc,
                               "Review the current notification policy and the contacts who can "
                               "approve changes. Save once you have read the options for the team "
                               "and confirmed the project settings.") == CUI_BRIDGE_OK);

    const float gutter = 32 + (row ? side_width + gap : 0);
    const float insets = 2 * (truncf(config.card_padding) + truncf(app->theme.padding));
    step_width(app, options.width);
    const cui_text_view_state *view = &bridge_node(app, doc)->text_view->state;
    assert(view->viewport.w == options.width - gutter - insets);
    assert(bounds(app, doc).width == view->viewport.w);
    const float initial_height = view->height;
    empty(app);

    const cui_bridge_rect button = bounds(app, save);
    const float x = button.x + button.width / 2, y = button.y + button.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step_width(app, gutter + 204);
    assert(bounds(app, doc).width == 204 - insets);
    assert(view->viewport.w == bounds(app, doc).width && view->height > initial_height);
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == save.slot);
    empty(app);

    cui_focus(app->ui, bridge_node(app, trigger)->id);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, gutter);
    cui_bridge_rect omitted;
    assert(cui_bridge_node_bounds(app, trigger, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_bounds(app, doc, &omitted) == CUI_BRIDGE_INVALID_STATE);
    uint32_t expanded;
    assert(cui_bridge_get_checked(app, trigger, &expanded) == CUI_BRIDGE_OK && expanded);
    empty(app);

    step_width(app, options.width);
    assert(view->viewport.w == options.width - gutter - insets && view->height == initial_height);
    assert(cui_bridge_get_checked(app, trigger, &expanded) == CUI_BRIDGE_OK && expanded);
    empty(app);
    if (row) {
        config.width = 224;
        assert(cui_bridge_disclosure_configure_v1(app, disclosure, &config) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, side, -1, 88) == CUI_BRIDGE_OK);
        step_width(app, 532);
        const cui_text_view_state *status_text = &bridge_node(app, side)->text_view->state;
        assert(view->viewport.w == config.width - insets);
        assert(status_text->viewport.w == 532 - 32 - gap - config.width);
        assert(status_text->viewport.w == bounds(app, side).width);
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void dock_shares_width_in_a_nested_row(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 832,
                                        .height = 640,
                                        .max_nodes = 32};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root");
    const cui_bridge_node row = add(app, root, CUI_BRIDGE_ROW, "Workspace");
    const cui_bridge_node dock = add(app, row, CUI_BRIDGE_DOCK, "Projects");
    const cui_bridge_node first = add(app, dock, CUI_BRIDGE_ITEM, "Overview");
    const cui_bridge_node second = add(app, dock, CUI_BRIDGE_ITEM, "History");
    const cui_bridge_node report = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Draft");
    const cui_bridge_node rail = add(app, row, CUI_BRIDGE_COLUMN, "Actions");
    const cui_bridge_node action = add(app, rail, CUI_BRIDGE_BUTTON, "Publish");
    const cui_bridge_container_layout_v1 padding = {
        .struct_size = sizeof padding,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_left = 10,
        .padding_right = 14,
        .padding_top = 10,
        .padding_bottom = 12,
    };
    assert(cui_bridge_set_visual_size(app, row, -1, 330) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_container_layout_v1(app, row, &padding) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, rail, 132, 90) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, dock, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, report, -1, 170) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, action, "Publish") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, report,
                               "Once the review closes, publish the revised workspace "
                               "guide with the updated rollout schedule and activity "
                               "summary for the next review.") == CUI_BRIDGE_OK);

    step_width(app, options.width);
    const cui_id owner = bridge_node(app, dock)->id;
    cui_rect scene = cui_bounds(app->ui, owner);
    assert(scene.w == 310 && scene.h == 308);
    assert(cui_bridge_dock_move_split(app, dock, second, first, 0, .4, 0) == CUI_BRIDGE_OK);
    char layout[1024], resized[1024];
    uint32_t required;
    assert(cui_bridge_dock_serialize(app, dock, layout, sizeof layout, &required) == CUI_BRIDGE_OK);
    const cui_dock *model = bridge_node(app, dock)->dock->model;
    const cui_id divider = cui_dock_resize_id(owner, model, cui_dock_root(model));
    const cui_text_view_state *view = &bridge_node(app, report)->text_view->state;
    float wide_report_height = 0, wide_divider_x = 0;
    const float widths[] = {832, 632, 212, 832};
    for (size_t frame = 0; frame < sizeof widths / sizeof *widths; ++frame) {
        const float share = (widths[frame] - 212) / 2;
        const float row_height = frame == 1 ? 286 : 330;
        assert(cui_bridge_set_visual_size(app, row, -1, row_height) == CUI_BRIDGE_OK);
        step_width(app, widths[frame]);
        const cui_rect allocation = cui_bounds(app->ui, bridge_dock_allocation_id(owner));
        assert(allocation.w == share && allocation.h == row_height - 22);
        assert(bounds(app, rail).x == allocation.x + 2 * share + 24);
        if (share > 0) {
            scene = cui_bounds(app->ui, owner);
            assert(scene.x == allocation.x && scene.y == allocation.y && scene.w == share &&
                   scene.h == allocation.h);
            assert(bounds(app, report).width == share && view->viewport.w == share);
            const cui_rect split = cui_bounds(app->ui, divider);
            assert(split.w > 0 && split.h == scene.h && split.x > scene.x);
            if (frame == 0) {
                wide_report_height = view->height;
                wide_divider_x = split.x;
            } else if (frame == 1) {
                assert(view->height > wide_report_height && split.x < wide_divider_x);
            } else {
                assert(view->height == wide_report_height && split.x == wide_divider_x);
            }
        } else {
            cui_bridge_rect tab;
            assert(cui_bridge_dock_panel_bounds(app, dock, first, &tab) ==
                   CUI_BRIDGE_INVALID_STATE);
            assert(view->viewport.w == 0);
        }
        assert(cui_bridge_dock_serialize(app, dock, resized, sizeof resized, &required) ==
               CUI_BRIDGE_OK);
        assert(!strcmp(layout, resized));
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void dock_fills_a_nested_column(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 700,
                                        .height = 500,
                                        .max_nodes = 24};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root");
    const cui_bridge_node column = add(app, root, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node heading = add(app, column, CUI_BRIDGE_ROW, "Header");
    const cui_bridge_node action = add(app, heading, CUI_BRIDGE_BUTTON, "Open report");
    const cui_bridge_node dock = add(app, column, CUI_BRIDGE_DOCK, "Dock");
    (void)add(app, dock, CUI_BRIDGE_ITEM, "Overview");
    const cui_bridge_node footer = add(app, column, CUI_BRIDGE_ROW, "Footer");
    const cui_bridge_container_layout_v1 padding = {
        .struct_size = sizeof padding,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_left = 9,
        .padding_right = 11,
        .padding_top = 8,
        .padding_bottom = 12,
    };
    assert(cui_bridge_set_container_layout_v1(app, column, &padding) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, column, 9) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, action, "Open report") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, heading, -1, 54) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 36) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, dock, -1, -1) == CUI_BRIDGE_OK);
    const cui_id owner = bridge_node(app, dock)->id;

    for (unsigned frame = 0; frame < 2; ++frame) {
        const float width = frame ? 360 : 485, height = frame ? 340 : 400;
        assert(cui_bridge_set_visual_size(app, column, width, height) == CUI_BRIDGE_OK);
        step_width(app, options.width);
        const cui_rect scene = cui_bounds(app->ui, owner);
        const cui_bridge_rect header = bounds(app, heading), bottom = bounds(app, footer);
        assert(scene.w == width - 20 && scene.h == height - 128);
        assert(scene.y == header.y + header.height + 9 && bottom.y == scene.y + scene.h + 9);
        empty(app);
    }
    /* Switching the header to fit leaves the width definite, while height
     * settles from the just-completed allocation. */
    assert(cui_bridge_set_visual_size(app, heading, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, column, 400, 340) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const cui_bridge_rect measured = bounds(app, dock);
    assert(measured.width == 380 && cui_bounds(app->ui, owner).w == 380);
    assert(measured.height == 340 - 20 - 18 - 36 - bounds(app, heading).height);
    step_width(app, options.width);
    assert(cui_bounds(app->ui, owner).h == measured.height);
    empty(app);
    cui_bridge_destroy(app);
}

static void scroll_viewports_fill_height(bool side_by_side) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 680,
                                        .height = 420};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node heading = add(app, root, CUI_BRIDGE_ROW, "Header");
    const cui_bridge_node body =
        add(app, root, side_by_side ? CUI_BRIDGE_ROW : CUI_BRIDGE_COLUMN, "Panes");
    const cui_bridge_node activity = add(app, body, CUI_BRIDGE_SCROLLABLE, "Activity");
    const cui_bridge_node guide = add(app, activity, CUI_BRIDGE_TEXT_VIEW, "Release notes");
    const cui_bridge_node inbox = add(app, body, CUI_BRIDGE_VIRTUAL_LIST, "Inbox");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Footer");
    const cui_bridge_container_layout_v1 padding = {
        .struct_size = sizeof padding,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_left = 7,
        .padding_right = 9,
        .padding_top = 6,
        .padding_bottom = 10,
    };
    assert(cui_bridge_set_container_layout_v1(app, body, &padding) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, body, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, heading, -1, 34) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 26) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, body, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, activity, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, inbox, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, guide, -1, 40) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, guide,
                               "Read the latest notes on workspace layout and report delivery.") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_scroll_extent(app, activity, 0, 640) == CUI_BRIDGE_OK);

    cui_bridge_node third = {0};
    for (unsigned i = 0; i < 18; ++i) {
        char key[16];
        snprintf(key, sizeof key, "entry-%u", i);
        const cui_bridge_node item = add(app, inbox, CUI_BRIDGE_ITEM, key);
        if (i == 2)
            third = item;
    }
    assert(cui_bridge_set_value(app, inbox, 83) == CUI_BRIDGE_OK);
    const cui_bridge_node_record *activity_record = bridge_node(app, activity);
    const cui_bridge_node_record *inbox_record = bridge_node(app, inbox);
    const cui_text_view_state *text = &bridge_node(app, guide)->text_view->state;
    const cui_id bar_id = cui_scrollbar_id(activity_record->id, true);
    const cui_id inbox_bar_id = cui_scrollbar_id(inbox_record->id, true);

    step_width(app, options.width);
    const cui_bridge_rect initial = bounds(app, activity);
    const float inner_height = options.height - 124;
    assert(initial.height == (side_by_side ? inner_height : (inner_height - 12) / 2));
    assert(bounds(app, inbox).height == initial.height);
    assert(cui_bounds(app->ui, inbox_bar_id).h == initial.height);
    assert(bounds(app, footer).y == options.height - 16 - 26);
    assert(text->viewport.w == initial.width - cui_bounds(app->ui, bar_id).w);
    cui_bridge_rect item;
    assert(cui_bridge_virtual_list_item_bounds(app, inbox, third, &item) == CUI_BRIDGE_OK);
    assert(item.y == bounds(app, inbox).y - 19);
    empty(app);

    assert(cui_bridge_queue_scroll(app, initial.x + 24, initial.y + 48, 0, -1) == CUI_BRIDGE_OK);
    app->height = 298;
    step_width(app, 515);
    const cui_bridge_rect small = bounds(app, activity), list = bounds(app, inbox);
    const float new_height = app->height - 124;
    assert(small.height == (side_by_side ? new_height : (new_height - 12) / 2));
    assert(list.height == small.height && list.width == small.width);
    assert(inbox_record->virtual_state.last_viewport.height == list.height);
    assert(bounds(app, footer).y == app->height - 16 - 26);
    assert(cui_bridge_virtual_list_item_bounds(app, inbox, third, &item) == CUI_BRIDGE_OK);
    assert(item.y == list.y - 19);
    const cui_rect bar = cui_bounds(app->ui, bar_id);
    assert(bar.h == small.height && bar.y == small.y && text->viewport.w == small.width - bar.w);
    assert(activity_record->scroll_state.y == 48 && text->viewport.y == small.y - 48);
    cui_bridge_event_ex event;
    char payload[16];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == activity.slot &&
           event.value == 48);
    empty(app);

    const cui_rect thumb =
        cui_scrollbar_thumb_ex(bar, 48, bar.h, 640, true, app->theme.scrollbar.min_thumb);
    const float x = thumb.x + thumb.w * .5f, y = thumb.y + thumb.h * .5f;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    step_width(app, 515);
    assert(activity_record->scroll_state.dragging_y);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, x, y + 30) == CUI_BRIDGE_OK);
    app->height = 124;
    step_width(app, 515);
    cui_bridge_rect omitted;
    assert(cui_bridge_node_bounds(app, activity, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_bounds(app, guide, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_bounds(app, inbox, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(bounds(app, footer).y == app->height - 16 - 26);
    assert(cui_bounds(app->ui, bar_id).w == 0 && cui_bounds(app->ui, inbox_bar_id).w == 0);
    assert(!cui_pressed(app->ui, bar_id) && !activity_record->scroll_state.dragging_y);
    assert(activity_record->scroll_state.y == 48 && inbox_record->virtual_state.scroll.y == 83);
    empty(app);

    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y + 30) == CUI_BRIDGE_OK);
    app->height = 420;
    step_width(app, options.width);
    assert(bounds(app, activity).height == initial.height);
    assert(bounds(app, inbox).height == initial.height);
    assert(activity_record->scroll_state.y == 48 && inbox_record->virtual_state.scroll.y == 83);
    empty(app);

    assert(cui_bridge_set_visual_size(app, inbox, -1, 0) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(bounds(app, inbox).height == 160);
    assert(bounds(app, activity).height == (side_by_side ? inner_height : inner_height - 160 - 12));
    assert(cui_bridge_set_visual_size(app, inbox, -1, 80) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(bounds(app, inbox).height == 80);
    assert(bounds(app, activity).height == (side_by_side ? inner_height : inner_height - 80 - 12));
    empty(app);

    /* Height fill keeps an omitted content height inside the horizontal gutter,
       including when the viewport's width is fixed. */
    const uint32_t axes = CUI_BRIDGE_SCROLLABLE_VERTICAL_V1 | CUI_BRIDGE_SCROLLABLE_HORIZONTAL_V1;
    assert(cui_bridge_set_visual_size(app, activity, 144, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_scrollable_set_axes_v1(app, activity, axes) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_scroll_extent(app, activity, 300, 0) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const cui_bridge_rect fitted = bounds(app, activity);
    const cui_rect horizontal = cui_bounds(app->ui, cui_scrollbar_id(activity_record->id, false));
    assert(fitted.width == 144 && horizontal.h > 0 &&
           cui_bounds(app->ui, bar_id).h == fitted.height - horizontal.h);
    assert(activity_record->scroll_state.y == 0);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == activity.slot &&
           event.value == 0);
    empty(app);
    cui_bridge_destroy(app);
}

static double settle_conversation(cui_bridge_app *app, cui_bridge_node history) {
    const cui_bridge_node_record *chat = bridge_node(app, history);
    double previous = -1;
    for (unsigned pass = 0; pass < 24 && chat->value != previous; ++pass) {
        previous = chat->value;
        step_width(app, app->width);
    }
    assert(chat->value == previous);
    cui_bridge_event_ex event;
    char payload[32];
    uint32_t needed;
    cui_bridge_status status;
    while ((status = cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed)) ==
           CUI_BRIDGE_OK)
        assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == history.slot);
    assert(status == CUI_BRIDGE_EMPTY);
    return chat->value;
}

static void conversation_uses_current_row_heights(bool following_tail, bool filling) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 660,
                                        .height = 420};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Conversation");
    const cui_bridge_node history = add(app, root, CUI_BRIDGE_MESSAGE_SCROLLER, "History");
    const cui_bridge_node editor = add(app, root, CUI_BRIDGE_TEXTAREA, "Reply");
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .width = -1,
                                                  .min_rows = 1,
                                                  .max_rows = 5,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1};
    assert(cui_bridge_set_visual_size(app, history, -1, filling ? -1 : 290) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_textarea_configure_layout_v1(app, editor, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, editor, "Reply") == CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_enable_anchor_edits_v1(app, history) == CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_set_scroll_notifications_v1(app, history, 1) ==
           CUI_BRIDGE_OK);
    const cui_bridge_scrollbar_style_v1 scrollbar = {.struct_size = sizeof scrollbar,
                                                     .schema_version = 1,
                                                     .visibility = CUI_BRIDGE_SCROLLBAR_VISIBLE_V1};
    assert(cui_bridge_set_scrollbar_style_v1(app, history, &scrollbar) == CUI_BRIDGE_OK);
    const char *body = "Review the release proposal with the design team. Check the native build "
                       "and send the final status to everyone before tomorrow morning.";
    enum { count = 28, reading_index = 11 };
    const size_t anchor_index = following_tail ? count - 1 : reading_index;
    cui_bridge_node anchor = {0};
    for (size_t i = 0; i < count; ++i) {
        char key[32];
        snprintf(key, sizeof key, "Update %zu", i);
        const cui_bridge_node entry = add(app, history, CUI_BRIDGE_MESSAGE, key);
        assert(cui_bridge_set_text(app, entry, body) == CUI_BRIDGE_OK);
        if (i == anchor_index)
            anchor = entry;
    }
    cui_bridge_node footer;
    assert(cui_bridge_message_slot_create_v1(app, anchor, CUI_BRIDGE_MESSAGE_FOOTER_V1, "Actions",
                                             &footer) == CUI_BRIDGE_OK);
    const cui_bridge_node action = add(app, footer, CUI_BRIDGE_BUTTON, "Acknowledge");
    assert(cui_bridge_set_text(app, action, "Acknowledge") == CUI_BRIDGE_OK);
    step_width(app, options.width);
    if (!following_tail) {
        assert(cui_bridge_message_scroller_scroll_to_v1(app, history, anchor) == CUI_BRIDGE_OK);
        step_width(app, options.width);
    }
    (void)settle_conversation(app, history);

    const cui_bridge_node_record *chat = bridge_node(app, history);
    const cui_id row = cui_message_scroller_row_id(chat->id, chat->message_scroller, anchor_index);
    const cui_rect wide_row = cui_bounds(app->ui, row);
    const cui_bridge_rect wide_pane = bounds(app, history);
    assert(wide_row.h > 0);
    if (following_tail)
        assert(fabsf(wide_row.y + wide_row.h - wide_pane.y - wide_pane.height + 8) < .02f);
    else
        assert(fabsf(wide_row.y - wide_pane.y) < .02f);

    const cui_bridge_node_record *edit = bridge_node(app, editor);
    cui_focus(app->ui, edit->id);
    assert(cui_edit_select(edit->edit, 5, 5) == CUI_EDIT_OK);
    const cui_id action_id = bridge_node(app, action)->id;
    assert(cui_queue_accessibility_action(app->ui, action_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_queue_text(app, "\nAlso check touch") == CUI_BRIDGE_OK);
    step_width(app, 262);
    const cui_bridge_rect narrow_pane = bounds(app, history);
    const cui_rect narrow_row = cui_bounds(app->ui, row);
    assert(narrow_row.h > wide_row.h && cui_focused(app->ui) == edit->id);
    assert((narrow_pane.height < wide_pane.height) == filling);
    if (following_tail)
        assert(fabsf(narrow_row.y + narrow_row.h - narrow_pane.y - narrow_pane.height + 8) < .02f);
    else
        assert(fabsf(narrow_row.y - narrow_pane.y) < .02f);

    size_t semantic_count;
    const cui_semantic *nodes = cui_semantics(app->ui, &semantic_count);
    bool found = false;
    for (size_t i = 0; i < semantic_count; ++i) {
        if (nodes[i].id != chat->id)
            continue;
        found = true;
        assert(fabs(nodes[i].details.scroll_y - chat->value) < .02);
        if (following_tail)
            assert(fabs(nodes[i].details.scroll_max_y - chat->value) < .02);
    }
    assert(found && cui_bounds(app->ui, cui_scrollbar_id(chat->id, true)).h == narrow_pane.height);

    cui_bridge_event_ex event;
    char payload[64];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == action.slot);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == history.slot &&
           fabs(event.value - chat->value) < .02);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(payload, "Reply\nAlso check touch"));
    empty(app);

    step_width(app, options.width);
    const cui_bridge_rect restored_pane = bounds(app, history);
    const cui_rect restored_row = cui_bounds(app->ui, row);
    assert(restored_row.h == wide_row.h);
    if (following_tail)
        assert(fabsf(restored_row.y + restored_row.h - restored_pane.y - restored_pane.height + 8) <
               .02f);
    else
        assert(fabsf(restored_row.y - restored_pane.y) < .02f);
    uint32_t tail;
    assert(cui_bridge_message_scroller_get_following_v1(app, history, &tail) == CUI_BRIDGE_OK);
    assert(tail == following_tail);
    const cui_bridge_text_defaults_v2 typography = {
        .struct_size = sizeof typography,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .line_height = 32,
    };
    assert(cui_bridge_set_text_defaults_v2(app, root, &typography) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const cui_bridge_rect styled_pane = bounds(app, history);
    const cui_rect styled_row = cui_bounds(app->ui, row);
    assert(styled_row.h > restored_row.h && cui_focused(app->ui) == edit->id);
    if (following_tail)
        assert(fabsf(styled_row.y + styled_row.h - styled_pane.y - styled_pane.height + 8) < .02f);
    else
        assert(fabsf(styled_row.y - styled_pane.y) < .02f);
    cui_bridge_destroy(app);
}

static void tree_and_conversation_fill_height(bool side_by_side) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 680,
                                        .height = 420};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node heading = add(app, root, CUI_BRIDGE_ROW, "Project toolbar");
    const cui_bridge_node body =
        add(app, root, side_by_side ? CUI_BRIDGE_ROW : CUI_BRIDGE_COLUMN, "Project panes");
    const cui_bridge_node tree = add(app, body, CUI_BRIDGE_TREE, "Project files");
    const cui_bridge_node history = add(app, body, CUI_BRIDGE_MESSAGE_SCROLLER, "Conversation");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Reply composer");
    const cui_bridge_container_layout_v1 padding = {
        .struct_size = sizeof padding,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_left = 7,
        .padding_right = 9,
        .padding_top = 6,
        .padding_bottom = 10,
    };
    assert(cui_bridge_set_container_layout_v1(app, body, &padding) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, body, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, heading, -1, 32) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 24) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, body, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, tree, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, history, -1, -1) == CUI_BRIDGE_OK);
    const cui_bridge_scrollbar_style_v1 scrollbar = {
        .struct_size = sizeof scrollbar,
        .schema_version = 1,
        .visibility = CUI_BRIDGE_SCROLLBAR_VISIBLE_V1,
    };
    assert(cui_bridge_set_scrollbar_style_v1(app, tree, &scrollbar) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_scrollbar_style_v1(app, history, &scrollbar) == CUI_BRIDGE_OK);

    cui_bridge_node middle = {0}, later = {0};
    for (unsigned i = 0; i < 24; ++i) {
        char key[32];
        snprintf(key, sizeof key, "Project note %u", i);
        const cui_bridge_node item = add(app, tree, CUI_BRIDGE_ITEM, key);
        assert(cui_bridge_set_text(app, item, key) == CUI_BRIDGE_OK);
        if (i == 10)
            middle = item;
        if (i == 16)
            later = item;
        snprintf(key, sizeof key, "Review update %u", i);
        const cui_bridge_node entry = add(app, history, CUI_BRIDGE_ITEM, key);
        assert(cui_bridge_set_text(app, entry, key) == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_tree_set_selection_v1(app, tree, CUI_BRIDGE_TREE_SINGLE_SELECTION_V1, &middle,
                                            1) == CUI_BRIDGE_OK);
    const cui_bridge_node_record *files = bridge_node(app, tree), *chat = bridge_node(app, history);
    const cui_id tree_bar = cui_scrollbar_id(files->id, true);
    const cui_id chat_bar = cui_scrollbar_id(chat->id, true);

    step_width(app, options.width);
    const cui_bridge_rect initial = bounds(app, history);
    const float pane_height = side_by_side ? 300 : 144;
    assert(initial.height == pane_height && bounds(app, tree).height == pane_height);
    assert(cui_bounds(app->ui, tree_bar).h == pane_height);
    assert(cui_bounds(app->ui, chat_bar).h == pane_height);
    assert(bounds(app, footer).y == options.height - 16 - 24);
    const double tail = settle_conversation(app, history);
    assert(tail > 120);
    const float read_height = pane_height - (side_by_side ? 80 : 40);
    const cui_message_scroller_state *state = chat->message_scroller;
    const double padding_top = state->metrics.padding_top;
    const double wheel_offset = tail + pane_height - read_height - 4 * 48 - padding_top;
    const size_t reading_row = cui_virtual_lower_bound(state->list, wheel_offset);
    const double within_row = wheel_offset - cui_virtual_offset(state->list, reading_row);
    const cui_id reading_id = cui_message_scroller_row_id(chat->id, state, reading_row);
    assert(cui_bridge_tree_reveal_item_v1(app, tree, middle, CUI_BRIDGE_TREE_REVEAL_CENTER_V1, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_scroll(app, initial.x + 30, initial.y + 30, 0, 4) == CUI_BRIDGE_OK);
    app->height -= 80;
    step_width(app, 535);
    const cui_bridge_rect read = bounds(app, history);
    assert(read.width < initial.width);
    assert(read.height == read_height);
    assert(bounds(app, tree).height == read.height);
    assert(cui_bounds(app->ui, tree_bar).h == read.height);
    assert(cui_bounds(app->ui, chat_bar).h == read.height);
    const cui_rect row =
        cui_bounds(app->ui, cui_tree_row_id(files->id, bridge_node(app, middle)->id));
    const cui_bridge_rect navigation = bounds(app, tree);
    assert(row.h == 28);
    assert(fabsf(row.y + 14 - (navigation.y + navigation.height / 2)) <= 1);
    uint32_t following;
    assert(cui_bridge_message_scroller_get_following_v1(app, history, &following) == CUI_BRIDGE_OK);
    const double expected = padding_top + cui_virtual_offset(state->list, reading_row) + within_row;
    const cui_rect reading_bounds = cui_bounds(app->ui, reading_id);
    assert(!following && fabs(chat->value - expected) < .02);
    assert(reading_bounds.h > 0 && fabs(reading_bounds.y - read.y + within_row) < .02);
    cui_bridge_event_ex event;
    char payload[32];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == history.slot &&
           fabs(event.value - expected) < .02);
    empty(app);
    const double reading = settle_conversation(app, history);
    const double reading_within =
        reading - padding_top - cui_virtual_offset(state->list, reading_row);

    assert(cui_bridge_tree_reveal_item_v1(app, tree, later, CUI_BRIDGE_TREE_REVEAL_CENTER_V1, 0) ==
           CUI_BRIDGE_OK);
    app->height = 120;
    step_width(app, 535);
    cui_bridge_rect omitted;
    assert(cui_bridge_node_bounds(app, tree, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_bounds(app, history, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bounds(app->ui, tree_bar).w == 0 && cui_bounds(app->ui, chat_bar).w == 0);
    assert(chat->value == reading && files->tree_reveal_item.slot == later.slot);
    assert(bounds(app, footer).y == app->height - 16 - 24);
    empty(app);

    app->height = 350;
    step_width(app, 535);
    const cui_bridge_rect restored = bounds(app, tree);
    const cui_rect reveal =
        cui_bounds(app->ui, cui_tree_row_id(files->id, bridge_node(app, later)->id));
    assert(reveal.h == 28 && fabsf(reveal.y + 14 - (restored.y + restored.height / 2)) <= 1);
    const double reopened_offset =
        padding_top + cui_virtual_offset(state->list, reading_row) + reading_within;
    assert(files->tree_reveal_item.slot == 0 && fabs(chat->value - reopened_offset) < .02);
    const cui_rect reopened_row = cui_bounds(app->ui, reading_id);
    assert(reopened_row.h > 0 &&
           fabs(reopened_row.y - bounds(app, history).y + reading_within) < .02);
    assert(cui_bridge_message_scroller_get_following_v1(app, history, &following) == CUI_BRIDGE_OK);
    assert(!following);
    cui_bridge_node selected;
    uint32_t mode, count;
    assert(cui_bridge_tree_get_selection_v1(app, tree, &mode, &selected, 1, &count) ==
           CUI_BRIDGE_OK);
    assert(count == 1 && selected.slot == middle.slot && selected.generation == middle.generation);
    if (fabs(reopened_offset - reading) > .02) {
        assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
               CUI_BRIDGE_OK);
        assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == history.slot &&
               fabs(event.value - reopened_offset) < .02);
    }
    empty(app);

    assert(cui_bridge_set_visual_size(app, tree, -1, 0) == CUI_BRIDGE_OK);
    step_width(app, 535);
    assert(bounds(app, tree).height == 200);
    assert(bounds(app, history).height == (side_by_side ? 230 : 18));
    assert(cui_bridge_set_visual_size(app, tree, -1, 90) == CUI_BRIDGE_OK);
    step_width(app, 535);
    assert(bounds(app, tree).height == 90);
    assert(bounds(app, history).height == (side_by_side ? 230 : 128));
    cui_bridge_destroy(app);
}

static void settings_fills_the_workspace(bool side_by_side) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 760,
                                        .height = 520};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node toolbar = add(app, root, CUI_BRIDGE_ROW, "Toolbar");
    const cui_bridge_node body =
        add(app, root, side_by_side ? CUI_BRIDGE_ROW : CUI_BRIDGE_COLUMN, "Panes");
    const cui_bridge_node settings = add(app, body, CUI_BRIDGE_SETTINGS, "Preferences");
    const cui_bridge_node notes = add(app, body, CUI_BRIDGE_SCROLLABLE, "Notes");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Status");
    const cui_bridge_container_layout_v1 insets = {
        .struct_size = sizeof insets,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_left = 9,
        .padding_right = 11,
        .padding_top = 7,
        .padding_bottom = 9,
    };
    assert(cui_bridge_set_container_layout_v1(app, body, &insets) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, body, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, toolbar, -1, 32) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, body, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, settings, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, notes, side_by_side ? 150 : -1,
                                      side_by_side ? -1 : 16) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 24) == CUI_BRIDGE_OK);
    assert(cui_bridge_settings_set_virtualization_v1(app, settings, 1, 0) == CUI_BRIDGE_OK);

    const cui_bridge_node page = add(app, settings, CUI_BRIDGE_ITEM, "Editor");
    const cui_bridge_node group = add(app, page, CUI_BRIDGE_ITEM, "Formatting");
    const cui_bridge_node choice = add(app, group, CUI_BRIDGE_SELECT, "Indentation");
    const cui_bridge_node saved = add(app, choice, CUI_BRIDGE_ITEM, "Spaces");
    add(app, choice, CUI_BRIDGE_ITEM, "Tabs");
    assert(cui_bridge_set_selected(app, choice, saved) == CUI_BRIDGE_OK);
    for (unsigned int i = 0; i < 16; ++i) {
        char key[32];
        snprintf(key, sizeof key, "Editor section %u", i);
        const cui_bridge_node section = add(app, page, CUI_BRIDGE_ITEM, key);
        snprintf(key, sizeof key, "Enabled %u", i);
        add(app, section, CUI_BRIDGE_CHECKBOX, key);
    }

    step_width(app, options.width);
    cui_bridge_rect pane = bounds(app, settings), container = bounds(app, body);
    const float reserved = side_by_side ? 16 : 40;
    assert(pane.y == container.y + 7 && pane.height == container.height - reserved);
    assert(pane.width == container.width - (side_by_side ? 178 : 20));
    assert(bounds(app, footer).y == options.height - 40);
    uint32_t virtualized, mounted;
    assert(cui_bridge_settings_get_viewport_v1(app, settings, &virtualized, &mounted) ==
           CUI_BRIDGE_OK);
    assert(virtualized && mounted > 0 && mounted < 17);
    const uint32_t wide_mounted = mounted;

    app->height = 304;
    step_width(app, 390);
    pane = bounds(app, settings);
    container = bounds(app, body);
    assert(pane.width == container.width - (side_by_side ? 178 : 20));
    assert(pane.height == container.height - reserved && bounds(app, footer).y == 264);
    assert(cui_bridge_settings_get_viewport_v1(app, settings, &virtualized, &mounted) ==
           CUI_BRIDGE_OK);
    assert(virtualized && mounted > 0 && mounted < wide_mounted);

    app->height = options.height;
    step_width(app, options.width);
    step_width(app, options.width);
    cui_bridge_rect trigger;
    assert(cui_bridge_settings_field_bounds(app, settings, choice, &trigger) == CUI_BRIDGE_OK);
    const float x = trigger.x + trigger.width / 2, y = trigger.y + trigger.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    bridge_settings_owned *owned = app->nodes[settings.slot].settings;
    assert(owned->selects[0]->dropdown.menu.overlay.open);

    const float collapsed_height = side_by_side ? 120 : 144;
    app->height = collapsed_height;
    step_width(app, options.width);
    assert(cui_bridge_node_bounds(app, settings, &pane) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_settings_field_bounds(app, settings, choice, &trigger) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_settings_get_viewport_v1(app, settings, &virtualized, &mounted) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(!owned->selects[0]->dropdown.menu.overlay.open);
    assert(bounds(app, footer).y == collapsed_height - 40);
    empty(app);

    app->height = options.height;
    step_width(app, options.width);
    assert(cui_bridge_settings_field_bounds(app, settings, choice, &trigger) == CUI_BRIDGE_OK);
    cui_bridge_node selected;
    assert(cui_bridge_get_selected(app, choice, &selected) == CUI_BRIDGE_OK);
    assert(selected.slot == saved.slot && selected.generation == saved.generation);

    cui_settings_page_state *scroll = &owned->state.pages[0];
    assert(scroll->viewport.h > 0 && scroll->scroll == 0);
    assert(cui_bridge_queue_scroll(app, scroll->viewport.x + scroll->viewport.w / 2,
                                   scroll->viewport.y + scroll->viewport.h / 2, 0,
                                   -4) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const float offset = scroll->scroll;
    assert(offset > 0);
    app->height = collapsed_height;
    step_width(app, options.width);
    assert(scroll->scroll == offset);
    app->height = options.height;
    step_width(app, options.width);
    assert(scroll->scroll == offset);
    empty(app);

    if (side_by_side) {
        const cui_id pane_id = app->nodes[settings.slot].id;
        const cui_id split = cui_settings_part_id(pane_id, 0, 0, 0, 42);
        const cui_id sidebar = cui_settings_part_id(pane_id, 0, 0, 0, 40);
        const cui_rect handle = cui_bounds(app->ui, cui_resizable_handle_id(split, sidebar));
        assert(handle.w > 0 && handle.h > 0);
        const float handle_x = handle.x + handle.w / 2, handle_y = handle.y + handle.h / 2;
        assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, handle_x, handle_y) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, handle_x + 20, handle_y) ==
               CUI_BRIDGE_OK);
        step_width(app, options.width);
        assert(owned->state.resize.dragging);
        const float sidebar_width = owned->state.sidebar_width;
        step_width(app, 200);
        assert(cui_bridge_node_bounds(app, settings, &pane) == CUI_BRIDGE_INVALID_STATE);
        assert(!owned->state.resize.dragging && !owned->state.resize.active_handle);
        assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, handle_x + 40, handle_y) ==
               CUI_BRIDGE_OK);
        step_width(app, options.width);
        assert(owned->state.sidebar_width == sidebar_width);
        assert(cui_bridge_settings_get_viewport_v1(app, settings, &virtualized, &mounted) ==
               CUI_BRIDGE_OK);
        empty(app);
    } else {
        /* A fixed Settings pane must reserve its own height for a growing sibling. */
        assert(cui_bridge_set_visual_size(app, settings, -1, 180) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, notes, -1, -1) == CUI_BRIDGE_OK);
        step_width(app, options.width);
        pane = bounds(app, settings);
        assert(pane.height == 180);
        assert(bounds(app, notes).y == pane.y + 188);
        assert(bounds(app, notes).height == bounds(app, body).height - 204);
    }
    cui_bridge_destroy(app);
}

static void data_table_fills_the_workspace(bool side_by_side) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 680,
                                        .height = 542};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node toolbar = add(app, root, CUI_BRIDGE_ROW, "Toolbar");
    const cui_bridge_node pane =
        add(app, root, side_by_side ? CUI_BRIDGE_ROW : CUI_BRIDGE_COLUMN, "Panes");
    const cui_bridge_node notes = add(app, pane, CUI_BRIDGE_SCROLLABLE, "Notes");
    const cui_bridge_node table = add(app, pane, CUI_BRIDGE_DATA_TABLE, "Inbox");
    const cui_bridge_node statusbar = add(app, root, CUI_BRIDGE_ROW, "Status");
    const cui_bridge_container_layout_v1 insets = {
        .struct_size = sizeof insets,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_top = 5,
        .padding_bottom = 7,
        .padding_left = 9,
        .padding_right = 11,
    };
    assert(cui_bridge_set_container_layout_v1(app, pane, &insets) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, pane, 10) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, toolbar, -1, 34) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, pane, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, notes, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, table, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, statusbar, -1, 26) == CUI_BRIDGE_OK);

    /* No bound model yet. The placeholder still takes its parent's allocation. */
    step_width(app, options.width);
    assert(bounds(app, statusbar).y == options.height - 16 - 26);
    const char *const headers[] = {"Message"};
    const char *cells[20];
    uint32_t keys[20];
    for (uint32_t i = 0; i < 20; ++i) {
        cells[i] = "Weekly update";
        keys[i] = 101 + i;
    }
    assert(cui_bridge_data_table_set_keyed(app, table, headers, 1, cells, keys, 20) ==
           CUI_BRIDGE_OK);
    const cui_bridge_data_table_column_layout_v1 column = {
        .width = 160,
        .minimum = 80,
        .maximum = 280,
        .flags = CUI_BRIDGE_DATA_TABLE_COLUMN_RESIZABLE_V1,
    };
    assert(cui_bridge_data_table_configure_columns_v1(app, table, &column, 1, sizeof column) ==
           CUI_BRIDGE_OK);
    const cui_bridge_data_table_group_v1 group = {0, 1, "Inbox messages"};
    assert(cui_bridge_data_table_configure_groups_v1(app, table, &group, 1, sizeof group) ==
           CUI_BRIDGE_OK);
    cui_bridge_node summary;
    assert(cui_bridge_data_table_footer_live_content_create_v1(app, table, 40, "Summary",
                                                               &summary) == CUI_BRIDGE_OK);
    const cui_bridge_node action = add(app, summary, CUI_BRIDGE_BUTTON, "Archive");
    assert(cui_bridge_set_text(app, action, "Archive") == CUI_BRIDGE_OK);
    const cui_bridge_node_record *record = &app->nodes[table.slot];
    step_width(app, options.width);
    const float occupied = 32 + 34 + 26 + 16 + 12;
    const float available = options.height - occupied;
    const float initial = side_by_side ? available : (available - 10) / 2;
    const cui_bridge_rect grid = bounds(app, table);
    assert(grid.height == initial && bounds(app, notes).height == initial);
    assert(bounds(app, statusbar).y == options.height - 16 - 26);
    assert(cui_bounds(app->ui, cui_table_body_id(record->id)).h == initial - 104);
    assert(bounds(app, action).y > grid.y + initial - 40);
    const float x = grid.x + 30, y = grid.y + 72;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(record->data_table->state.row == keys[0]);
    cui_bridge_notification_v1 notice;
    char text[128];
    uint32_t needed;
    assert(cui_bridge_poll_notification_v1(app, sizeof notice, &notice, text, sizeof text,
                                           &needed) == CUI_BRIDGE_OK);
    assert(notice.legacy.node.slot == table.slot &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_TABLE &&
           notice.payload.table.reason == CUI_BRIDGE_TABLE_SELECTION &&
           notice.payload.table.row == keys[0]);
    empty(app);
    assert(cui_bridge_queue_scroll(app, x, y, 0, -2) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const float offset = record->data_table->state.scroll_y;
    assert(offset > 0);

    app->height = 443;
    step_width(app, 580);
    const float smaller = side_by_side ? app->height - occupied : (app->height - occupied - 10) / 2;
    assert(bounds(app, table).height == smaller && bounds(app, table).width < grid.width);
    assert(record->data_table->viewport_height == smaller - 104);
    assert(bridge_data_table_options(record).height == smaller - 104);
    assert(record->data_table->state.scroll_y == offset &&
           record->data_table->state.row == keys[0]);
    assert(bounds(app, statusbar).y == app->height - 16 - 26);
    cui_bridge_rect header;
    assert(cui_bridge_data_table_header_bounds(app, table, 0, &header) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, header.x + header.width - 5,
                                    header.y + 8) == CUI_BRIDGE_OK);
    step_width(app, 580);
    assert(record->data_table->state.resizing == 1);

    /* Preserve the flow slot even when there is no room for a grid body. */
    app->height = 188;
    step_width(app, 580);
    assert(cui_bridge_node_bounds(app, table, &header) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_bounds(app, action, &header) == CUI_BRIDGE_INVALID_STATE);
    assert(record->data_table->state.resizing == 0);
    assert(record->data_table->state.scroll_y == offset &&
           record->data_table->state.row == keys[0]);
    assert(bounds(app, statusbar).y == app->height - 16 - 26);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x + 20, y) == CUI_BRIDGE_OK);
    app->height = options.height;
    step_width(app, options.width);
    assert(bounds(app, table).height == initial);
    assert(cui_bridge_data_table_header_bounds(app, table, 0, &header) == CUI_BRIDGE_OK);
    assert(header.width == column.width && record->data_table->state.scroll_y == offset);
    empty(app);

    /* A fixed body height keeps its original meaning, including on a table
     * that reserves space beside a growing sibling in a Column. */
    assert(cui_bridge_set_visual_size(app, table, -1, 92) == CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 typography = {
        .struct_size = sizeof typography,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .line_height = 40,
    };
    assert(cui_bridge_set_text_defaults_v2(app, pane, &typography) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const float fixed = 92 + 2 * record->data_table->row_height + 40;
    assert(record->data_table->row_height > 32 && bounds(app, table).height == fixed);
    assert(bounds(app, notes).height == (side_by_side ? available : available - fixed - 10));
    assert(bounds(app, statusbar).y == options.height - 16 - 26);
    cui_bridge_destroy(app);
}

static void data_table_window_demand_follows_height(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 400,
                                        .height = 320};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Inbox");
    const cui_bridge_node table = add(app, root, CUI_BRIDGE_DATA_TABLE, "Messages");
    const char *const headers[] = {"Message"};
    assert(cui_bridge_set_visual_size(app, table, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_window_source_v1(app, table, headers, 1, 1000, 32) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    cui_bridge_data_table_window_request_v1 initial, reduced, restored;
    assert(cui_bridge_data_table_claim_window_v1(app, table, sizeof initial, &initial) ==
           CUI_BRIDGE_OK);

    app->height = 176;
    step_width(app, options.width);
    assert(cui_bridge_data_table_reveal_index_v1(app, table, 999) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(cui_bridge_data_table_claim_window_v1(app, table, sizeof reduced, &reduced) ==
           CUI_BRIDGE_OK);
    assert(reduced.id != initial.id && reduced.visible_end == 1000);
    assert(reduced.visible_end - reduced.visible_begin < initial.visible_end);

    app->height = 64;
    step_width(app, options.width);
    assert(cui_bridge_data_table_claim_window_v1(app, table, sizeof restored, &restored) ==
           CUI_BRIDGE_EMPTY);
    assert(cui_bridge_data_table_cancel_window_v1(app, table, reduced.id, 1) ==
           CUI_BRIDGE_STALE_HANDLE);

    app->height = options.height;
    step_width(app, options.width);
    assert(cui_bridge_data_table_claim_window_v1(app, table, sizeof restored, &restored) ==
           CUI_BRIDGE_OK);
    assert(restored.id != reduced.id && restored.visible_end == 1000 &&
           restored.visible_begin < reduced.visible_begin);
    empty(app);
    cui_bridge_destroy(app);
}

static void settings_resizes_with_a_trailing_editor(bool compact, bool windowed) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = compact ? 386 : 760,
                                        .height = 700};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node settings = add(app, root, CUI_BRIDGE_SETTINGS, "Preferences");
    const cui_bridge_node editor = add(app, root, CUI_BRIDGE_TEXTAREA, "Notes");
    const cui_bridge_node actions = add(app, root, CUI_BRIDGE_ROW, "Page actions");
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, settings, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, actions, -1, 32) == CUI_BRIDGE_OK);
    if (windowed)
        assert(cui_bridge_settings_set_virtualization_v1(app, settings, 1, 0) == CUI_BRIDGE_OK);
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .width = -1,
                                                  .min_rows = 1,
                                                  .max_rows = 6,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1};
    assert(cui_bridge_textarea_configure_layout_v1(app, editor, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, editor, "Notes") == CUI_BRIDGE_OK);

    const cui_bridge_node page = add(app, settings, CUI_BRIDGE_ITEM, "Editor");
    const cui_bridge_node group = add(app, page, CUI_BRIDGE_ITEM, "Formatting");
    const cui_bridge_node choice = add(app, group, CUI_BRIDGE_SELECT, "Indentation");
    const cui_bridge_node saved = add(app, choice, CUI_BRIDGE_ITEM, "Spaces");
    add(app, choice, CUI_BRIDGE_ITEM, "Tabs");
    assert(cui_bridge_set_selected(app, choice, saved) == CUI_BRIDGE_OK);
    for (unsigned i = 0; i < 20; ++i) {
        char name[32];
        snprintf(name, sizeof name, "Editor section %u", i);
        const cui_bridge_node section = add(app, page, CUI_BRIDGE_ITEM, name);
        snprintf(name, sizeof name, "Enabled %u", i);
        add(app, section, CUI_BRIDGE_CHECKBOX, name);
    }
    step_width(app, options.width);
    step_width(app, options.width);
    const cui_bridge_node_record *edit = bridge_node(app, editor);
    bridge_settings_owned *owned = bridge_node(app, settings)->settings;
    const cui_id id = app->nodes[settings.slot].id;
    const cui_id nav = cui_settings_part_id(id, 0, 0, 0, 40);
    const cui_id nav_scroll = cui_settings_part_id(id, 0, 0, 0, 51);
    const cui_id content = cui_settings_part_id(id, 0, 0, 0, 41);
    const cui_id bar = cui_scrollbar_id(cui_settings_part_id(id, 0, 0, 0, 35), true);
    const cui_settings_page_state *state = &owned->state.pages[0];
    assert(state->viewport.h > 250 && state->maximum > 0);
    assert(cui_bridge_queue_scroll(app, state->viewport.x + 30, state->viewport.y + 30, 0, -4) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    const float offset = state->scroll;
    const float previous_editor = bounds(app, editor).height;
    const cui_bridge_rect previous_settings = bounds(app, settings);
    const cui_rect previous_viewport = state->viewport;
    const float previous_maximum = state->maximum;
    assert(offset > 0);
    assert(cui_bounds(app->ui, nav).h == (compact ? 220 : previous_settings.height));

    const char notes[] = "Notes\nDesign\nChanges\nReview\nSign off\nRelease";
    cui_focus(app->ui, edit->id);
    assert(cui_edit_select(edit->edit, 5, 5) == CUI_EDIT_OK);
    assert(cui_bridge_queue_text(app, notes + 5) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const float delta = bounds(app, editor).height - previous_editor;
    const cui_bridge_rect pane = bounds(app, settings);
    const float nav_height = compact ? fminf(pane.height * .4f, 220) : pane.height;
    const float viewport_delta = delta - (compact ? 220 - nav_height : 0);
    assert(delta > 0 && fabsf(pane.height - previous_settings.height + delta) < .02f);
    assert(fabsf(cui_bounds(app->ui, nav).h - nav_height) < .02f);
    assert(fabsf(cui_bounds(app->ui, content).h -
                 (compact ? pane.height - nav_height : pane.height)) < .02f);
    assert(fabsf(state->viewport.h - previous_viewport.h + viewport_delta) < .02f &&
           cui_bounds(app->ui, bar).h == state->viewport.h && state->scroll == offset);
    assert(state->maximum > previous_maximum);
    if (windowed) {
        const cui_rect viewport = cui_bounds(app->ui, nav_scroll);
        assert(fabsf(viewport.h - (nav_height - 16)) < .02f);
        assert(cui_bounds(app->ui, cui_scrollbar_id(nav_scroll, true)).h == viewport.h);
    }
    assert(bounds(app, actions).y == app->height - 48 && cui_focused(app->ui) == edit->id);
    cui_bridge_event_ex event;
    char payload[64];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(payload, notes));
    empty(app);

    /* Height withdrawn and restored without a committed change to the page offset. */
    const float collapsed_height = options.height - pane.height - 1;
    app->height = collapsed_height;
    step_width(app, options.width);
    cui_bridge_rect missing;
    assert(cui_bridge_node_bounds(app, settings, &missing) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bounds(app->ui, bar).h == 0 && state->scroll == offset);
    assert(cui_bridge_settings_field_bounds(app, settings, choice, &missing) ==
           CUI_BRIDGE_INVALID_STATE);
    app->height = options.height;
    step_width(app, options.width);
    assert(fabsf(bounds(app, settings).height - pane.height) < .02f && state->scroll == offset);

    /* An open choice closes when the entire pane is withdrawn. */
    assert(cui_bridge_queue_scroll(app, state->viewport.x + 25, state->viewport.y + 25, 0, 500) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    cui_bridge_rect trigger;
    assert(state->scroll == 0);
    assert(cui_bridge_settings_field_bounds(app, settings, choice, &trigger) == CUI_BRIDGE_OK);
    const float x = trigger.x + trigger.width / 2, y = trigger.y + trigger.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(owned->selects[0]->dropdown.menu.overlay.open);
    app->height = collapsed_height;
    step_width(app, options.width);
    assert(!owned->selects[0]->dropdown.menu.overlay.open);
    assert(cui_bridge_settings_field_bounds(app, settings, choice, &missing) ==
           CUI_BRIDGE_INVALID_STATE);
    uint32_t virtualized, mounted;
    assert(cui_bridge_settings_get_viewport_v1(app, settings, &virtualized, &mounted) ==
           CUI_BRIDGE_INVALID_STATE);
    app->height = options.height;
    step_width(app, options.width);
    cui_bridge_node selected;
    assert(cui_bridge_get_selected(app, choice, &selected) == CUI_BRIDGE_OK);
    assert(selected.slot == saved.slot && selected.generation == saved.generation);
    empty(app);

    /* Consume the whole pane with the text edit itself, then free space again. */
    assert(cui_bridge_set_text(app, editor, "Notes") == CUI_BRIDGE_OK);
    app->height = collapsed_height;
    step_width(app, options.width);
    assert(bounds(app, settings).height > 0);
    cui_focus(app->ui, edit->id);
    assert(cui_edit_select(edit->edit, 5, 5) == CUI_EDIT_OK);
    assert(cui_bridge_queue_text(app, notes + 5) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(cui_bridge_node_bounds(app, settings, &missing) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(payload, notes));
    assert(cui_edit_select(edit->edit, 5, strlen(notes)) == CUI_EDIT_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_DELETE, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(bounds(app, settings).height > 0 && bounds(app, actions).y == app->height - 48);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(payload, "Notes"));
    empty(app);
    cui_bridge_destroy(app);
}

static void sidebar_resizes_with_a_trailing_editor(bool compact) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 440,
                                        .height = 405};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node sidebar = add(app, root, CUI_BRIDGE_SIDEBAR, "Navigation");
    const cui_bridge_node editor = add(app, root, CUI_BRIDGE_TEXTAREA, "Search notes");
    const cui_bridge_node actions = add(app, root, CUI_BRIDGE_ROW, "Page actions");
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, sidebar, 216, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, actions, -1, 32) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, sidebar, !compact) == CUI_BRIDGE_OK);
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .width = -1,
                                                  .min_rows = 1,
                                                  .max_rows = 5,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1};
    assert(cui_bridge_textarea_configure_layout_v1(app, editor, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, editor, "Notes") == CUI_BRIDGE_OK);

    cui_bridge_node header, footer;
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar,
                                             compact ? CUI_BRIDGE_SIDEBAR_COMPACT_HEADER_V1
                                                     : CUI_BRIDGE_SIDEBAR_HEADER_V1,
                                             "Sidebar header", &header) == CUI_BRIDGE_OK);
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar,
                                             compact ? CUI_BRIDGE_SIDEBAR_COMPACT_FOOTER_V1
                                                     : CUI_BRIDGE_SIDEBAR_FOOTER_V1,
                                             "Sidebar footer", &footer) == CUI_BRIDGE_OK);
    const cui_bridge_node workspace = add(app, header, CUI_BRIDGE_BUTTON, "Workspace menu");
    const cui_bridge_node account = add(app, footer, CUI_BRIDGE_BUTTON, "Account menu");
    assert(cui_bridge_set_text(app, workspace, "W") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, account, "A") == CUI_BRIDGE_OK);
    for (size_t i = 0; i < 22; ++i) {
        char label[32];
        snprintf(label, sizeof label, "Project %zu", i + 1);
        const cui_bridge_node item = add(app, sidebar, CUI_BRIDGE_ITEM, label);
        assert(cui_bridge_set_text(app, item, label) == CUI_BRIDGE_OK);
    }
    step_width(app, options.width);
    step_width(app, options.width);
    const cui_bridge_node_record *rail = bridge_node(app, sidebar),
                                 *edit = bridge_node(app, editor);
    const cui_sidebar_state *state = &rail->sidebar_state;
    const cui_id body = cui_sidebar_part_id(rail->id, 1), bar = cui_scrollbar_id(body, true);
    assert(state->viewport.h > 160);
    assert(cui_bridge_queue_scroll(app, state->viewport.x + 16, state->viewport.y + 20, 0, -4) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    const float scroll = state->scroll.y;
    assert(scroll > 0);

    const cui_bridge_rect previous = bounds(app, sidebar), old_header = bounds(app, workspace),
                          old_footer = bounds(app, account);
    const cui_rect old_body = state->viewport;
    const float old_height = bounds(app, editor).height;
    const char notes[] = "Notes\nDesign\nChanges\nReview";
    cui_focus(app->ui, edit->id);
    assert(cui_edit_select(edit->edit, 5, 5) == CUI_EDIT_OK);
    assert(cui_bridge_queue_text(app, notes + 5) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const float delta = bounds(app, editor).height - old_height;
    const cui_bridge_rect resized = bounds(app, sidebar);
    assert(delta > 0 && fabsf(resized.height - previous.height + delta) < .02f);
    assert(bounds(app, workspace).y == old_header.y &&
           fabsf(bounds(app, account).y - old_footer.y + delta) < .02f);
    assert(fabsf(state->viewport.h - old_body.h + delta) < .02f &&
           cui_bounds(app->ui, bar).h == state->viewport.h && state->scroll.y == scroll);
    assert(bounds(app, actions).y == app->height - 48 && cui_focused(app->ui) == edit->id);

    cui_bridge_event_ex event;
    char payload[64];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(payload, notes));
    empty(app);

    const cui_bridge_rect account_button = bounds(app, account);
    const float x = account_button.x + account_button.width / 2;
    const float y = account_button.y + account_button.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const cui_id account_id = bridge_node(app, account)->id;
    assert(cui_pressed(app->ui, account_id));
    empty(app);

    app->height -= resized.height + 1;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    cui_bridge_rect absent;
    assert(cui_bridge_node_bounds(app, sidebar, &absent) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_bounds(app, account, &absent) == CUI_BRIDGE_INVALID_STATE);
    assert(state->viewport.h == 0 && cui_bounds(app->ui, bar).h == 0);
    assert(state->scroll.y == scroll && !cui_pressed(app->ui, account_id));
    empty(app);

    cui_focus(app->ui, edit->id);
    assert(cui_edit_select(edit->edit, 5, strlen(notes)) == CUI_EDIT_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_BACKSPACE, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(fabsf(bounds(app, sidebar).height - (delta - 1)) < .02f);
    assert(bounds(app, workspace).y == old_header.y && state->viewport.h == 0);
    assert(cui_bounds(app->ui, bar).h == 0 && state->scroll.y == scroll);
    assert(cui_focused(app->ui) == edit->id);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(payload, "Notes"));
    empty(app);

    app->height = options.height;
    step_width(app, options.width);
    assert(bounds(app, account).y == old_footer.y && state->viewport.h == old_body.h);
    assert(cui_bounds(app->ui, bar).h == old_body.h && state->scroll.y == scroll);
    empty(app);

    /* An edit can introduce the scroll range on this frame. A newly visible
       bar must already accept accessibility requests for that range. */
    const cui_id content = cui_sidebar_part_id(rail->id, 2);
    app->height += cui_bounds(app->ui, content).h - state->viewport.h + 10;
    step_width(app, options.width);
    assert(state->scroll.y == 0 && cui_bounds(app->ui, bar).h == 0);
    assert(cui_bridge_queue_text(app, notes + 5) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const float maximum = cui_bounds(app->ui, content).h - state->viewport.h;
    assert(maximum > 0 && cui_bounds(app->ui, bar).h == state->viewport.h);
    assert(cui_accessibility_action_supported(app->ui, bar, CUI_ACCESSIBILITY_SET_VALUE));
    const cui_accessibility_set_value_v1 to = {.version = CUI_ACCESSIBILITY_NUMERIC_INPUT_V1,
                                               .value = maximum / 2};
    assert(cui_queue_accessibility_set_value_v1(app->ui, bar, sizeof to, &to));
    step_width(app, options.width);
    assert(state->scroll.y == to.value);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(payload, notes));
    empty(app);
    cui_bridge_destroy(app);
}

static void expect_conversation_scroll(cui_bridge_app *app, cui_bridge_node history,
                                       double previous, double current, bool was_following,
                                       bool following) {
    cui_bridge_collection_notification_v1 event;
    char text[8];
    uint32_t required, count;
    assert(cui_bridge_poll_collection_notification_v2(
               app, sizeof event, CUI_BRIDGE_COLLECTION_MESSAGE_SCROLL_V2, &event, text,
               sizeof text, &required, NULL, 0, &count, NULL) == CUI_BRIDGE_OK);
    assert(event.notification.node.slot == history.slot &&
           event.notification.frame_sequence == app->last_core_frame &&
           event.notification.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           event.notification.payload_kind == CUI_BRIDGE_PAYLOAD_MESSAGE_SCROLL);
    const cui_bridge_message_scroll_notice_v1 notice = event.notification.payload.message_scroll;
    const uint32_t flags =
        CUI_BRIDGE_MESSAGE_SCROLL_OFFSET_CHANGED_V1 |
        (was_following != following ? CUI_BRIDGE_MESSAGE_SCROLL_FOLLOWING_CHANGED_V1 : 0);
    assert(notice.flags == flags && notice.previous_offset == previous &&
           notice.offset == current && notice.previous_following == was_following &&
           notice.following == following);
}

static void conversation_resizes_with_a_trailing_editor(bool following_tail) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 440,
                                        .height = 405};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Conversation");
    const cui_bridge_node history = add(app, root, CUI_BRIDGE_MESSAGE_SCROLLER, "History");
    const cui_bridge_node editor = add(app, root, CUI_BRIDGE_TEXTAREA, "Reply");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Actions");
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, history, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 32) == CUI_BRIDGE_OK);
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .width = -1,
                                                  .min_rows = 1,
                                                  .max_rows = 5,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1};
    assert(cui_bridge_textarea_configure_layout_v1(app, editor, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, editor, "Reply") == CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_enable_anchor_edits_v1(app, history) == CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_set_scroll_notifications_v1(app, history, 1) ==
           CUI_BRIDGE_OK);
    const cui_bridge_scrollbar_style_v1 scrollbar = {.struct_size = sizeof scrollbar,
                                                     .schema_version = 1,
                                                     .visibility = CUI_BRIDGE_SCROLLBAR_VISIBLE_V1};
    assert(cui_bridge_set_scrollbar_style_v1(app, history, &scrollbar) == CUI_BRIDGE_OK);
    enum { items = 22, reading_index = 8 };
    cui_bridge_node rows[items];
    for (size_t i = 0; i < items; ++i) {
        char title[32];
        snprintf(title, sizeof title, "Update %zu", i + 1);
        rows[i] = add(app, history, CUI_BRIDGE_MESSAGE, title);
        assert(cui_bridge_set_text(app, rows[i], title) == CUI_BRIDGE_OK);
    }
    cui_bridge_node message_action = {0};
    if (following_tail) {
        cui_bridge_node actions;
        assert(cui_bridge_message_slot_create_v1(app, rows[items - 1], CUI_BRIDGE_MESSAGE_FOOTER_V1,
                                                 "Message actions", &actions) == CUI_BRIDGE_OK);
        message_action = add(app, actions, CUI_BRIDGE_BUTTON, "Acknowledge");
        assert(cui_bridge_set_text(app, message_action, "Acknowledge") == CUI_BRIDGE_OK);
    }
    step_width(app, options.width);
    if (!following_tail) {
        assert(cui_bridge_message_scroller_scroll_to_v1(app, history, rows[reading_index]) ==
               CUI_BRIDGE_OK);
        step_width(app, options.width);
    }
    const double previous_offset = settle_conversation(app, history);
    const cui_bridge_node_record *chat = bridge_node(app, history),
                                 *edit = bridge_node(app, editor);
    const cui_id bar = cui_scrollbar_id(chat->id, true),
                 jump = cui_message_scroller_jump_id(chat->id);
    const cui_id row = cui_message_scroller_row_id(chat->id, chat->message_scroller,
                                                   following_tail ? items - 1 : reading_index);
    const cui_bridge_rect initial = bounds(app, history);
    const cui_rect old_row = cui_bounds(app->ui, row);
    assert(old_row.h > 0);
    const float previous_notes_height = bounds(app, editor).height;
    if (!following_tail) {
        for (int i = 0; i < 20; ++i)
            step_width(app, options.width);
        assert(cui_bounds(app->ui, jump).h > 0);
    }
    const cui_rect old_jump = cui_bounds(app->ui, jump);
    const char reply[] = "Reply\nFirst detail\nSecond detail\nThird detail";
    cui_focus(app->ui, edit->id);
    assert(cui_edit_select(edit->edit, 5, 5) == CUI_EDIT_OK);
    if (following_tail)
        assert(cui_queue_accessibility_action(app->ui, bridge_node(app, message_action)->id,
                                              CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_queue_text(app, reply + 5) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const cui_bridge_rect resized = bounds(app, history);
    const float increase = bounds(app, editor).height - previous_notes_height;
    assert(increase > 0 && fabsf(resized.height - initial.height + increase) < .02f);
    assert(cui_bounds(app->ui, bar).h == resized.height);
    assert(bounds(app, footer).y == app->height - 48);
    const cui_rect current_row = cui_bounds(app->ui, row);
    cui_bridge_event_ex event;
    char payload[64];
    uint32_t needed;
    if (following_tail) {
        assert(fabsf(current_row.y - old_row.y + increase) < .02f);
        assert(fabs(chat->value - previous_offset - increase) < .02);
        assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
               CUI_BRIDGE_OK);
        assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == message_action.slot);
        expect_conversation_scroll(app, history, previous_offset, chat->value, true, true);
    } else {
        const cui_rect new_jump = cui_bounds(app->ui, jump);
        assert(fabsf(current_row.y - old_row.y) < .02f && chat->value == previous_offset);
        assert(new_jump.h == old_jump.h && fabsf(new_jump.y - old_jump.y + increase) < .02f);
    }
    uint32_t following;
    assert(cui_bridge_message_scroller_get_following_v1(app, history, &following) == CUI_BRIDGE_OK);
    assert(following == following_tail && cui_focused(app->ui) == edit->id);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(payload, reply));
    empty(app);

    const double offset = chat->value;
    app->height -= resized.height + 1;
    assert(cui_bridge_queue_scroll(app, resized.x + 24, resized.y + 24, 0, 1) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    cui_bridge_rect collapsed;
    assert(cui_bridge_node_bounds(app, history, &collapsed) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bounds(app->ui, bar).h == 0 && cui_bounds(app->ui, jump).h == 0);
    assert(chat->value == offset && cui_focused(app->ui) == edit->id);
    empty(app);
    assert(cui_edit_select(edit->edit, 5, strlen(reply)) == CUI_EDIT_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_BACKSPACE, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    const cui_bridge_rect reopened = bounds(app, history);
    assert(fabsf(reopened.height - (increase - 1)) < .02f);
    assert(cui_focused(app->ui) == edit->id && cui_bounds(app->ui, bar).h == reopened.height);
    if (following_tail)
        expect_conversation_scroll(app, history, offset, chat->value, true, true);
    else
        assert(chat->value == offset && fabsf(cui_bounds(app->ui, row).y - old_row.y) < .02f);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.node.slot == editor.slot && !strcmp(payload, "Reply"));
    empty(app);

    if (!following_tail) {
        app->height = options.height;
        step_width(app, options.width);
        const cui_rect action = cui_bounds(app->ui, jump);
        assert(action.h > 0);
        const float x = action.x + action.w / 2, y = action.y + action.h / 2;
        assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
        assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
        step_width(app, options.width);
        assert(cui_bridge_message_scroller_get_following_v1(app, history, &following) ==
               CUI_BRIDGE_OK);
        assert(following && chat->value > offset);
        expect_conversation_scroll(app, history, offset, chat->value, false, true);
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void tree_resizes_with_a_trailing_editor(bool mixed_heights, bool shared_row) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 440,
                                        .height = 356};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    cui_bridge_node parent = root;
    cui_bridge_node document = {0};
    if (shared_row) {
        parent = add(app, root, CUI_BRIDGE_ROW, "Files and preview");
        assert(cui_bridge_set_visual_size(app, parent, -1, -1) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, parent, 12) == CUI_BRIDGE_OK);
    }
    const cui_bridge_node tree = add(app, parent, CUI_BRIDGE_TREE, "Files");
    if (shared_row) {
        document = add(app, parent, CUI_BRIDGE_TEXT_VIEW, "Preview");
        assert(cui_bridge_set_visual_size(app, document, -1, -1) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, document, "Release notes") == CUI_BRIDGE_OK);
    }
    const cui_bridge_node editor = add(app, root, CUI_BRIDGE_TEXTAREA, "Notes");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, tree, shared_row ? 0 : -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 32) == CUI_BRIDGE_OK);
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .width = -1,
                                                  .min_rows = 1,
                                                  .max_rows = 4,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1};
    assert(cui_bridge_textarea_configure_layout_v1(app, editor, &layout) == CUI_BRIDGE_OK);
    const char notes[] = "Notes\nReview the build\nUpdate the release notes";
    assert(cui_bridge_set_text(app, editor, "Notes") == CUI_BRIDGE_OK);
    const cui_bridge_scrollbar_style_v1 scrollbar = {.struct_size = sizeof scrollbar,
                                                     .schema_version = 1,
                                                     .visibility = CUI_BRIDGE_SCROLLBAR_VISIBLE_V1};
    assert(cui_bridge_set_scrollbar_style_v1(app, tree, &scrollbar) == CUI_BRIDGE_OK);
    cui_bridge_node items[24];
    const float row_height = mixed_heights ? 43 : 28;
    float extent = 0;
    for (size_t i = 0; i < 24; ++i) {
        char label[32];
        snprintf(label, sizeof label, "Review %zu", i + 1);
        items[i] = add(app, tree, CUI_BRIDGE_ITEM, label);
        assert(cui_bridge_set_text(app, items[i], label) == CUI_BRIDGE_OK);
        if (mixed_heights && !(i % 3))
            assert(cui_bridge_tree_item_set_row_height_v1(app, items[i], row_height) ==
                   CUI_BRIDGE_OK);
        extent += i % 3 ? 28 : row_height;
    }
    assert(cui_bridge_tree_set_selection_v1(app, tree, CUI_BRIDGE_TREE_SINGLE_SELECTION_V1,
                                            &items[12], 1) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const cui_bridge_node_record *files = bridge_node(app, tree), *edit = bridge_node(app, editor);
    const cui_id bar = cui_scrollbar_id(files->id, true);
    const cui_id center = cui_tree_row_id(files->id, bridge_node(app, items[12])->id);
    const cui_bridge_rect initial = bounds(app, tree);
    const float notes_height = bounds(app, editor).height;
    assert(cui_bridge_tree_reveal_item_v1(app, tree, items[12], CUI_BRIDGE_TREE_REVEAL_CENTER_V1,
                                          0) == CUI_BRIDGE_OK);
    cui_focus(app->ui, edit->id);
    assert(cui_edit_select(edit->edit, 5, 5) == CUI_EDIT_OK);
    assert(cui_bridge_queue_text(app, notes + 5) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const cui_bridge_rect narrowed = bounds(app, tree);
    const float increase = bounds(app, editor).height - notes_height;
    assert(increase > 0 && fabsf(narrowed.height - initial.height + increase) < .02f);
    assert(cui_bounds(app->ui, bar).h == narrowed.height);
    if (shared_row) {
        const cui_bridge_rect preview = bounds(app, document);
        assert(narrowed.width == 240 && preview.x == narrowed.x + narrowed.width + 12);
        assert(preview.height == narrowed.height);
    }
    const cui_rect row = cui_bounds(app->ui, center);
    assert(row.h == row_height &&
           fabsf(row.y + row.h / 2 - narrowed.y - narrowed.height / 2) < .02f);
    assert(bounds(app, footer).y == app->height - 48);
    const float offset = files->tree_state.scroll;
    size_t count;
    const cui_semantic *semantic = cui_semantics(app->ui, &count);
    bool found = false;
    for (size_t i = 0; i < count; ++i)
        if (semantic[i].id == files->id) {
            assert(fabsf(semantic[i].details.scroll_y - offset) < .02f);
            assert(fabsf(semantic[i].details.scroll_max_y - (extent - narrowed.height)) < .02f);
            found = true;
        }
    assert(found && cui_focused(app->ui) == edit->id);
    cui_bridge_event_ex event;
    char payload[64];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(payload, notes));
    empty(app);

    app->height -= narrowed.height + 1;
    step_width(app, options.width);
    cui_bridge_rect collapsed;
    assert(cui_bridge_node_bounds(app, tree, &collapsed) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bounds(app->ui, bar).h == 0 && files->tree_state.scroll == offset);
    assert(cui_bridge_tree_reveal_item_v1(app, tree, items[7], CUI_BRIDGE_TREE_REVEAL_TOP_V1, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(files->tree_reveal_item.slot == items[7].slot && files->tree_state.scroll == offset);
    assert(cui_edit_select(edit->edit, 5, strlen(notes)) == CUI_EDIT_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_BACKSPACE, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(fabsf(bounds(app, tree).height - (increase - 1)) < .02f);
    assert(files->tree_state.scroll == offset && cui_focused(app->ui) == edit->id);
    assert(cui_bounds(app->ui, bar).h == bounds(app, tree).height);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(payload, "Notes"));
    empty(app);
    step_width(app, options.width);
    const cui_id requested = cui_tree_row_id(files->id, bridge_node(app, items[7])->id);
    assert(cui_bounds(app->ui, requested).y == bounds(app, tree).y &&
           !files->tree_reveal_item.slot);
    cui_bridge_node selected;
    uint32_t mode, selected_count;
    assert(cui_bridge_tree_get_selection_v1(app, tree, &mode, &selected, 1, &selected_count) ==
           CUI_BRIDGE_OK);
    assert(selected_count == 1 && selected.slot == items[12].slot);
    empty(app);
    cui_bridge_destroy(app);
}

static void data_table_resizes_with_a_trailing_editor(bool wide_columns, bool windowed) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 480,
                                        .height = 500};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node table = add(app, root, CUI_BRIDGE_DATA_TABLE, "Inbox");
    const cui_bridge_node editor = add(app, root, CUI_BRIDGE_TEXTAREA, "Reply");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_gap(app, root, 7) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, table, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 32) == CUI_BRIDGE_OK);
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .width = -1,
                                                  .min_rows = 1,
                                                  .max_rows = 5,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1};
    assert(cui_bridge_textarea_configure_layout_v1(app, editor, &layout) == CUI_BRIDGE_OK);
    const char *reply = "Reply\nFirst note\nSecond note\nThird note";
    assert(cui_bridge_set_text(app, editor, reply) == CUI_BRIDGE_OK);

    const char *const headers[] = {"Topic", "Message"};
    enum { count = 40 };
    const char *cells[2 * count];
    uint32_t keys[count];
    for (uint32_t i = 0; i < count; ++i) {
        keys[i] = 100 + i;
        cells[2 * i] = "Announcements";
        cells[2 * i + 1] = "Weekly update";
    }
    if (windowed) {
        assert(cui_bridge_data_table_set_window_source_v1(app, table, headers, 2, 1000, 24) ==
               CUI_BRIDGE_OK);
    } else {
        assert(cui_bridge_data_table_set_keyed_capacity_v1(app, table, headers, 2, cells, keys,
                                                           count, count + 8) == CUI_BRIDGE_OK);
    }
    if (!windowed)
        assert(cui_bridge_data_table_configure_load_more_v1(app, table, 1, 0) == CUI_BRIDGE_OK);
    const cui_bridge_data_table_column_layout_v1 columns[] = {
        {.width = 120,
         .minimum = 80,
         .maximum = 280,
         .flags = CUI_BRIDGE_DATA_TABLE_COLUMN_RESIZABLE_V1},
        {.width = wide_columns ? 480 : 180, .minimum = 120, .maximum = 600},
    };
    assert(cui_bridge_data_table_configure_columns_v1(app, table, columns, 2, sizeof columns[0]) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_pinned_column_count_v1(app, table, 1) == CUI_BRIDGE_OK);
    const cui_bridge_data_table_group_v1 groups[] = {{0, 1, "Pinned topics"},
                                                     {0, 1, "Inbox messages"}};
    assert(cui_bridge_data_table_configure_groups_v1(app, table, groups, 2, sizeof groups[0]) ==
           CUI_BRIDGE_OK);
    cui_bridge_node summary;
    assert(cui_bridge_data_table_footer_live_content_create_v1(app, table, 40, "Summary",
                                                               &summary) == CUI_BRIDGE_OK);
    const cui_bridge_node action = add(app, summary, CUI_BRIDGE_BUTTON, "Archive");
    assert(cui_bridge_set_text(app, action, "Archive") == CUI_BRIDGE_OK);
    step_width(app, options.width);
    empty(app);

    const cui_bridge_node_record *grid = bridge_node(app, table);
    const cui_bridge_node_record *edit = bridge_node(app, editor);
    const cui_id body_id = cui_table_body_id(grid->id);
    cui_table_column pinned;
    assert(cui_table_get_column(grid->data_table->model, 0, &pinned));
    const cui_id pinned_header = cui_table_header_id(grid->id, pinned.key);
    if (windowed) {
        assert(cui_bridge_data_table_reveal_index_v1(app, table, 999) == CUI_BRIDGE_OK);
        step_width(app, options.width);
    }
    const cui_rect before = cui_bounds(app->ui, body_id);
    const cui_rect heading = cui_bounds(app->ui, pinned_header);
    const cui_bridge_rect old_action = bounds(app, action);
    const cui_bridge_rect old_grid = bounds(app, table);
    const float old_reply_height = bounds(app, editor).height;
    cui_focus(app->ui, edit->id);
    assert(cui_edit_select(edit->edit, strlen("Reply"), strlen(reply)) == CUI_EDIT_OK);
    if (!windowed)
        assert(cui_bridge_queue_scroll(app, before.x + 24, before.y + 24, wide_columns ? -1 : 0,
                                       -1000) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_BACKSPACE, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    const cui_rect after = cui_bounds(app->ui, body_id);
    const cui_rect resized_heading = cui_bounds(app->ui, pinned_header);
    const cui_bridge_rect new_grid = bounds(app, table);
    const float increase = old_reply_height - bounds(app, editor).height;
    assert(increase > 0 && fabsf(after.h - before.h - increase) < .02f && after.y == before.y);
    assert(heading.h > 0 && resized_heading.x == heading.x && resized_heading.y == heading.y &&
           resized_heading.y + resized_heading.h == after.y);
    assert(fabsf(new_grid.height - old_grid.height - increase) < .02f);
    assert(fabsf(bounds(app, action).y - old_action.y - increase) < .02f);
    assert(fabsf(bounds(app, footer).y - app->height + 48) < .02f);

    const bridge_data_table_owned *owned = grid->data_table;
    const float extent = cui_table_rows(owned->model) * owned->row_height;
    const float offset = extent - after.h;
    assert(fabsf(owned->state.scroll_y - offset) < .02f);
    const cui_rect bar = cui_bounds(app->ui, cui_scrollbar_id(grid->id, true));
    const cui_rect horizontal = cui_bounds(app->ui, cui_scrollbar_id(grid->id, false));
    assert(bar.y == after.y && bar.h == after.h);
    assert(wide_columns ? horizontal.y == after.y + after.h && horizontal.h > 0
                        : horizontal.h == 0);
    size_t n;
    const cui_semantic *snapshot = cui_semantics(app->ui, &n);
    bool found = false;
    for (size_t i = 0; i < n; ++i) {
        if (snapshot[i].id != body_id)
            continue;
        assert(snapshot[i].details.scroll_y == offset &&
               snapshot[i].details.scroll_max_y == offset);
        found = true;
    }
    assert(found && cui_focused(app->ui) == edit->id);
    if (windowed) {
        cui_bridge_data_table_window_request_v1 request;
        assert(cui_bridge_data_table_claim_window_v1(app, table, sizeof request, &request) ==
               CUI_BRIDGE_OK);
        assert(request.visible_end == 1000 &&
               request.visible_begin == (uint32_t)floorf(offset / owned->row_height));
    } else {
        const size_t first = (size_t)floorf(offset / owned->row_height);
        assert(first < (size_t)floorf((extent - before.h) / owned->row_height));
        const cui_id first_row = cui_table_row_id(grid->id, keys[first]);
        const cui_rect row = cui_bounds(app->ui, first_row);
        const cui_rect cell =
            cui_bounds(app->ui, cui_table_cell_id(grid->id, keys[first], pinned.key));
        assert(row.h == owned->row_height &&
               fabsf(row.y - (after.y + first * row.h - offset)) < .02f);
        assert(cell.x == heading.x && cell.y == row.y);
        assert(wide_columns ? owned->state.scroll_x > 0 : owned->state.scroll_x == 0);
        cui_bridge_data_table_load_more_v1 demand;
        assert(cui_bridge_data_table_poll_load_more_v1(app, table, sizeof demand, &demand) ==
               CUI_BRIDGE_OK);
        assert(demand.visible_begin == first && demand.visible_end == count &&
               demand.last_row_key == keys[count - 1]);
        assert(cui_bridge_data_table_poll_load_more_v1(app, table, sizeof demand, &demand) ==
               CUI_BRIDGE_EMPTY);
    }
    cui_bridge_event_ex event;
    char text[64];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot);
    assert(!strcmp(text, "Reply"));
    empty(app);

    app->height -= after.h - 6;
    grid->data_table->state.resizing = 1;
    assert(cui_bridge_queue_text(app, reply + strlen("Reply")) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    cui_bridge_rect omitted;
    assert(cui_bridge_node_bounds(app, table, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_bounds(app, action, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(!owned->state.resizing && owned->state.scroll_y == offset);
    if (windowed) {
        cui_bridge_data_table_window_request_v1 request;
        assert(cui_bridge_data_table_claim_window_v1(app, table, sizeof request, &request) ==
               CUI_BRIDGE_EMPTY);
    }
    assert(fabsf(bounds(app, footer).y - app->height + 48) < .02f);
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot);
    assert(!strcmp(text, reply));
    empty(app);

    assert(cui_edit_select(edit->edit, strlen("Reply"), strlen(reply)) == CUI_EDIT_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_BACKSPACE, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(fabsf(cui_bounds(app->ui, body_id).h - 6) < .03f);
    assert(bounds(app, action).height > 0 && cui_focused(app->ui) == edit->id);
    assert(owned->state.scroll_y == offset);
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot);
    assert(!strcmp(text, "Reply"));
    empty(app);
    cui_bridge_destroy(app);
}

static void data_table_projects_scrollbar_as_trailing_editor_grows(bool shared_row) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = shared_row ? 760 : 420,
                                        .height = 340};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Inbox");
    cui_bridge_node parent = root;
    cui_bridge_node document = {0};
    if (shared_row) {
        parent = add(app, root, CUI_BRIDGE_ROW, "Review");
        document = add(app, parent, CUI_BRIDGE_TEXT_VIEW, "Document");
        assert(cui_bridge_set_visual_size(app, parent, -1, -1) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, parent, 12) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, document, -1, -1) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, document,
                                   "Review the available threads before preparing the reply.") ==
               CUI_BRIDGE_OK);
    }
    const cui_bridge_node table = add(app, parent, CUI_BRIDGE_DATA_TABLE, "Threads");
    const cui_bridge_node editor = add(app, root, CUI_BRIDGE_TEXTAREA, "Reply");
    assert(cui_bridge_set_visual_size(app, table, shared_row ? 0 : -1, -1) == CUI_BRIDGE_OK);
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .width = -1,
                                                  .min_rows = 1,
                                                  .max_rows = 4,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1};
    assert(cui_bridge_textarea_configure_layout_v1(app, editor, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, editor, "Reply") == CUI_BRIDGE_OK);
    const char *const headings[] = {"Thread"};
    const char *const values[] = {"Design", "Build", "Review", "Release"};
    const uint32_t keys[] = {1, 2, 3, 4};
    assert(cui_bridge_data_table_set_keyed(app, table, headings, 1, values, keys, 4) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    const cui_bridge_node_record *grid = bridge_node(app, table);
    const cui_bridge_node_record *edit = bridge_node(app, editor);
    const cui_id body = cui_table_body_id(grid->id), bar = cui_scrollbar_id(grid->id, true);
    const float extent = 4 * grid->data_table->row_height;
    app->height += extent + 8 - cui_bounds(app->ui, body).h;
    step_width(app, options.width);
    const cui_rect initial = cui_bounds(app->ui, body);
    assert(fabsf(initial.h - extent - 8) < .02f && cui_bounds(app->ui, bar).h == 0);
    const cui_bridge_rect initial_table = bounds(app, table);
    const cui_bridge_rect initial_document =
        shared_row ? bounds(app, document) : (cui_bridge_rect){0};
    if (shared_row) {
        assert(initial_table.width == 480);
        assert(initial_table.height == initial_document.height);
        assert(initial_document.x + initial_document.width + 12 == initial_table.x);
    }

    const char reply[] = "Reply\nMore details\nOne more point";
    cui_focus(app->ui, edit->id);
    assert(cui_edit_select(edit->edit, 5, 5) == CUI_EDIT_OK);
    assert(cui_bridge_queue_text(app, reply + 5) == CUI_BRIDGE_OK);
    step_width(app, options.width - (shared_row ? 80 : 0));
    const cui_rect resized = cui_bounds(app->ui, body);
    const cui_rect track = cui_bounds(app->ui, bar);
    assert(resized.h < extent && resized.w == initial.w);
    assert(track.y == resized.y && track.h == resized.h);
    if (shared_row) {
        const cui_bridge_rect current = bounds(app, document);
        const cui_text_view_state *reading = &bridge_node(app, document)->text_view->state;
        assert(reading->viewport.w == current.width && reading->viewport.h == current.height);
        assert(current.width == initial_document.width - 80);
        assert(bounds(app, table).height == current.height);
        assert(current.y + current.height == bounds(app, parent).y + bounds(app, parent).height);
    }
    size_t count;
    const cui_semantic *semantics = cui_semantics(app->ui, &count);
    bool has_bar = false;
    for (size_t i = 0; i < count; ++i)
        if (semantics[i].id == bar) {
            assert(semantics[i].role == CUI_ROLE_SCROLLBAR);
            has_bar = true;
        }
    assert(has_bar);

    assert(cui_edit_select(edit->edit, 5, strlen(reply)) == CUI_EDIT_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_BACKSPACE, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(fabsf(cui_bounds(app->ui, body).h - initial.h) < .02f);
    assert(cui_bounds(app->ui, bar).h == 0);
    semantics = cui_semantics(app->ui, &count);
    for (size_t i = 0; i < count; ++i)
        assert(semantics[i].id != bar);
    if (shared_row) {
        assert(bounds(app, document).width == initial_document.width);
        assert(bounds(app, table).height == initial_table.height);
    }
    cui_bridge_destroy(app);
}

static void text_views_fill_a_reading_workspace(bool side_by_side) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 640,
                                        .height = 476};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node toolbar = add(app, root, CUI_BRIDGE_ROW, "Toolbar");
    const cui_bridge_node panes =
        add(app, root, side_by_side ? CUI_BRIDGE_ROW : CUI_BRIDGE_COLUMN, "Reading panes");
    const cui_bridge_node draft = add(app, panes, CUI_BRIDGE_TEXT_VIEW, "Draft");
    const cui_bridge_node reference = add(app, panes, CUI_BRIDGE_TEXT_VIEW, "Reference");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Status");
    const cui_bridge_container_layout_v1 insets = {
        .struct_size = sizeof insets,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_top = 7,
        .padding_bottom = 9,
        .padding_left = 8,
        .padding_right = 12,
    };
    assert(cui_bridge_set_container_layout_v1(app, panes, &insets) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, panes, 10) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, toolbar, -1, 38) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, panes, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, draft, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, reference, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 30) == CUI_BRIDGE_OK);
    const cui_bridge_scrollbar_style_v1 scrollbar = {
        .struct_size = sizeof scrollbar,
        .schema_version = 1,
        .visibility = CUI_BRIDGE_SCROLLBAR_VISIBLE_V1,
        .thickness = 8,
        .min_thumb = 12,
    };
    assert(cui_bridge_set_scrollbar_style_v1(app, draft, &scrollbar) == CUI_BRIDGE_OK);
    char markdown[2600] = "Workspace review\n\n";
    for (unsigned section = 0; section < 12; ++section)
        strcat(markdown, "The report contains notes for the project owners and a summary of the "
                         "changes for the current workspace. Read it before publishing.\n\n");
    assert(cui_bridge_set_text(app, draft, markdown) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, reference, "Published reference") == CUI_BRIDGE_OK);
    const cui_bridge_node_record *record = &app->nodes[draft.slot];
    const cui_text_view_state *state = &record->text_view->state;
    const cui_id scroll = record->id ^ UINT64_C(0x891dd9c052ad9f04);
    const cui_id bar = cui_scrollbar_id(scroll, true);
    step_width(app, options.width);
    const float occupied = 32 + 38 + 30 + 16 + 16;
    const float available = options.height - occupied;
    const float initial = side_by_side ? available : (available - 10) / 2;
    const cui_bridge_rect wide = bounds(app, draft);
    assert(wide.height == initial && state->viewport.h == initial);
    assert(bounds(app, reference).height == initial && cui_bounds(app->ui, bar).h == initial);
    assert(bounds(app, footer).y == app->height - 46);
    const float content_height = state->height;
    assert(cui_bridge_text_view_select(app, draft, 0, 9) == CUI_BRIDGE_OK);
    cui_focus(app->ui, record->id);
    assert(cui_bridge_queue_scroll(app, wide.x + 24, wide.y + 24, 0, -1) == CUI_BRIDGE_OK);

    app->height = 383;
    step_width(app, 416);
    const cui_bridge_rect narrow = bounds(app, draft);
    const float inner = app->height - occupied;
    const float smaller = side_by_side ? inner : (inner - 10) / 2;
    const cui_rect track = cui_bounds(app->ui, bar);
    assert(narrow.width < wide.width && state->height > content_height);
    assert(narrow.height == smaller && state->viewport.h == smaller && track.h == smaller);
    assert(track.x + track.w == narrow.x + narrow.width && track.y == narrow.y);
    assert(bounds(app, reference).height == smaller && bounds(app, footer).y == app->height - 46);
    assert(state->scroll.y > 0 && cui_focused(app->ui) == record->id);
    assert(state->anchor == 0 && state->cursor == 9);
    empty(app);

    /* Grab the painted thumb, then remove the viewport before releasing it. */
    const cui_rect thumb =
        cui_scrollbar_thumb_ex(track, state->scroll.y, track.h, state->height, true, 12);
    const float x = thumb.x + thumb.w / 2, y = thumb.y + thumb.h / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    step_width(app, 416);
    assert(state->scroll.dragging_y);
    const float before = state->scroll.y;
    app->height = occupied + (side_by_side ? 0 : 10);
    step_width(app, 416);
    cui_bridge_rect collapsed;
    assert(cui_bridge_node_bounds(app, draft, &collapsed) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bounds(app->ui, bar).h == 0 && state->glyph_count == 0);
    assert(!state->scroll.dragging_y && !state->selecting && cui_focused(app->ui) != record->id);
    assert(state->scroll.y == before && bounds(app, footer).y == app->height - 46);

    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, x, y + 24) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y + 24) == CUI_BRIDGE_OK);
    app->height = options.height;
    step_width(app, options.width);
    assert(bounds(app, draft).height == initial && cui_bounds(app->ui, bar).h == initial);
    assert(state->height == content_height && state->scroll.y == before);
    char selection[16];
    uint32_t required;
    assert(cui_bridge_text_view_copy_selection(app, draft, selection, sizeof selection,
                                               &required) == CUI_BRIDGE_OK);
    assert(strcmp(selection, "Workspace") == 0);
    empty(app);

    assert(cui_bridge_set_visual_size(app, reference, -1, 92) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(bounds(app, reference).height == 92);
    assert(bounds(app, draft).height == (side_by_side ? available : available - 92 - 10));
    assert(cui_bridge_set_visual_size(app, reference, -1, 0) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(bounds(app, reference).height == 200);
    assert(bounds(app, draft).height == (side_by_side ? available : available - 200 - 10));

    const cui_bridge_rect reading = bounds(app, draft);
    assert(cui_bridge_queue_scroll(app, reading.x + 24, reading.y + 24, 0, -4) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const float reading_offset = state->scroll.y;
    assert(reading_offset > 48);
    step_width(app, 348);
    const cui_text_view_scroll_anchor_v1 *anchor = &record->text_view->scroll_anchor;
    assert(anchor->valid && state->scroll.y > reading_offset);
    const size_t reading_byte = anchor->rendered_byte;
    step_width(app, options.width);
    assert(anchor->valid && anchor->rendered_byte == reading_byte &&
           state->scroll.y == reading_offset);
    empty(app);

    cui_focus(app->ui, record->id);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_END, CUI_BRIDGE_MOD_CTRL,
                                0) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(state->scroll.y == state->height - state->viewport.h);
    const float line_height = state->workspace.glyphs[0].line_height;
    app->height += 64;
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_UP_ARROW, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(state->viewport.h > reading.height && state->height == content_height);
    assert(state->scroll.y == content_height - state->viewport.h - line_height);
    assert(cui_focused(app->ui) == record->id && state->anchor == 0 && state->cursor == 9);
    assert(cui_event_consumed(app->ui, 0));
    empty(app);

    const cui_bridge_rect resized = bounds(app, draft);
    const float bottom = content_height - resized.height;
    assert(cui_bridge_queue_scroll(app, resized.x + 24, resized.y + 24, 0, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_END, CUI_BRIDGE_MOD_CTRL,
                                0) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(state->scroll.y == bottom && cui_event_consumed(app->ui, 0) &&
           cui_event_consumed(app->ui, 1));
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_END, CUI_BRIDGE_MOD_CTRL,
                                0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_scroll(app, resized.x + 24, resized.y + 24, 0, 1) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(state->scroll.y == bottom - 48 && !cui_event_consumed(app->ui, 0) &&
           cui_event_consumed(app->ui, 1));
    assert(cui_focused(app->ui) == record->id && state->anchor == 0 && state->cursor == 9);
    empty(app);
    cui_bridge_destroy(app);
}

static void wrapped_heading_reserves_workspace_height(bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 640,
                                        .height = 410};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node column = nested ? add(app, root, CUI_BRIDGE_COLUMN, "Document") : root;
    if (nested) {
        const cui_bridge_container_layout_v1 insets = {
            .struct_size = sizeof insets,
            .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
            .padding_left = 6,
            .padding_right = 4,
        };
        assert(cui_bridge_set_container_layout_v1(app, column, &insets) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, column, -1, -1) == CUI_BRIDGE_OK);
    }
    const float horizontal_insets = nested ? 42 : 32;
    const cui_bridge_node heading = add(app, column, CUI_BRIDGE_LABEL, "Heading");
    const cui_bridge_node draft = add(app, column, CUI_BRIDGE_TEXT_VIEW, "Draft");
    const cui_bridge_node footer = add(app, column, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_gap(app, column, 7) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 32) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, draft, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, draft, "Workspace notes") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, heading,
                               "Review changes to workspace access before publishing the release.\n"
                               "\nInternal review") == CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT |
                  CUI_BRIDGE_TEXT_DEFAULT_WEIGHT,
        .font_size = 18,
        .line_height = 27.5f,
        .weight = CUI_BRIDGE_FONT_WEIGHT_SEMIBOLD,
    };
    assert(cui_bridge_set_text_defaults_v2(app, root, &type) == CUI_BRIDGE_OK);
    cui_bridge_label_layout_v1 layout = {
        .struct_size = sizeof layout,
        .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
        .alignment = CUI_BRIDGE_LABEL_ALIGN_CENTER_V1,
        .width = -1,
    };
    assert(cui_bridge_label_configure_layout_v1(app, heading, &layout) == CUI_BRIDGE_OK);

    float wide_height = 0, narrow_height = 0;
    const float widths[] = {640, 245, 245, 640, 245, 245, 640, 245, 640, 245, 245};
    for (size_t frame = 0; frame < sizeof widths / sizeof widths[0]; ++frame) {
        if (frame == 2)
            layout.flags = CUI_BRIDGE_LABEL_NO_WRAP_V1 | CUI_BRIDGE_LABEL_CLIP_V1;
        if (frame == 3) {
            layout.flags = CUI_BRIDGE_LABEL_WRAP_ANYWHERE_V1;
            layout.width = 166;
        }
        if (frame == 5)
            layout.width = -1;
        if (frame == 6)
            layout.flags = CUI_BRIDGE_LABEL_ELLIPSIS_V1;
        const bool clamped = frame == 8 || frame == 9;
        if (clamped) {
            cui_bridge_label_layout_v2 clamp = {.struct_size = sizeof clamp,
                                                .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V2,
                                                .alignment = CUI_BRIDGE_LABEL_ALIGN_CENTER_V1,
                                                .width = -1,
                                                .max_lines = 2};
            assert(cui_bridge_label_configure_layout_v2(app, heading, &clamp) == CUI_BRIDGE_OK);
            clamp.flags = CUI_BRIDGE_LABEL_NO_WRAP_V1;
            assert(cui_bridge_label_configure_layout_v2(app, heading, &clamp) ==
                   CUI_BRIDGE_INVALID_ARGUMENT);
        } else {
            if (frame == 10)
                layout.flags = 0;
            assert(cui_bridge_label_configure_layout_v1(app, heading, &layout) == CUI_BRIDGE_OK);
        }
        if (frame == 7) {
            cui_bridge_label_layout_v1 conflict = layout;
            conflict.flags |= CUI_BRIDGE_LABEL_WRAP_ANYWHERE_V1;
            assert(cui_bridge_label_configure_layout_v1(app, heading, &conflict) ==
                   CUI_BRIDGE_INVALID_ARGUMENT);
        }
        step_width(app, widths[frame]);
        const cui_bridge_rect label = bounds(app, heading);
        const cui_bridge_rect content = bounds(app, draft);
        const cui_bridge_rect bottom = bounds(app, footer);
        assert(label.width ==
               (layout.width > 0 ? layout.width : widths[frame] - horizontal_insets));
        assert(content.y == label.y + label.height + 7);
        assert(bottom.y == app->height - 16 - bottom.height);
        assert(content.y + content.height + 7 == bottom.y);
        if (frame == 0)
            wide_height = label.height;
        if (frame == 1)
            assert(label.height > wide_height);
        if (frame == 2)
            assert(label.height == 3 * type.line_height);
        if (frame == 3)
            narrow_height = label.height;
        if (frame == 4)
            assert(label.height == narrow_height);
        if (frame == 5)
            assert(label.height < narrow_height);
        if (frame == 10)
            assert(label.height > 2 * type.line_height &&
                   bridge_node(app, heading)->label_max_lines == 0);
        if (frame >= 6 && frame <= 9) {
            assert(label.height == type.line_height * (clamped ? 2 : 1));
            size_t count;
            const cui_semantic *semantics = cui_semantics(app->ui, &count);
            const cui_bridge_node_record *node = bridge_node(app, heading);
            bool found = false;
            for (size_t i = 0; i < count; ++i)
                if (semantics[i].id == node->id) {
                    assert(semantics[i].role == CUI_ROLE_LABEL &&
                           semantics[i].name.length == strlen(node->text) &&
                           !memcmp(semantics[i].name.data, node->text, semantics[i].name.length));
                    found = true;
                }
            assert(found);
        }
        empty(app);
    }
    const float heading_height = bounds(app, heading).height;
    app->height = heading_height + 32 + 32 + 14;
    step_width(app, 245);
    cui_bridge_rect omitted;
    assert(cui_bridge_node_bounds(app, draft, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(bounds(app, footer).y == app->height - 48);
    app->height += 72;
    step_width(app, 245);
    assert(bounds(app, draft).height == 72);
    cui_bridge_destroy(app);
}

static void fitting_heading_reserves_workspace_height(bool paragraph) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 640,
                                        .height = 460};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node heading = add(app, root, CUI_BRIDGE_LABEL, "Heading");
    const cui_bridge_node draft = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Draft");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_gap(app, root, 7) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 32) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, draft, "Workspace notes") == CUI_BRIDGE_OK);
    const cui_bridge_label_layout_v1 layout = {
        .struct_size = sizeof layout,
        .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
        .alignment = CUI_BRIDGE_LABEL_ALIGN_CENTER_V1,
    };
    if (paragraph)
        assert(cui_bridge_label_configure_layout_v1(app, heading, &layout) == CUI_BRIDGE_OK);
    const char *heading_text[] = {
        "Change request",
        "Review the updated guidelines before publishing the workspace changes.\n\nInternal review",
        "ReleaseNotesWithoutAnySpaces\nReview date and notes\n",
        "",
    };
    const float widths[] = {640, 250, 132, 160};
    float initial_height = 0;
    for (size_t i = 0; i < sizeof widths / sizeof widths[0]; ++i) {
        assert(cui_bridge_set_text(app, heading, heading_text[i]) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, draft, -1, 52) == CUI_BRIDGE_OK);
        step_width(app, widths[i]);
        const cui_rect reference = cui_bounds(app->ui, bridge_node(app, heading)->id);
        if (i == 0) {
            assert(reference.w < widths[i] - 32);
            initial_height = reference.h;
        }
        if (i == 1)
            assert(reference.h > initial_height);
        assert(cui_bridge_set_visual_size(app, draft, -1, -1) == CUI_BRIDGE_OK);
        step_width(app, widths[i]);
        const cui_rect label = cui_bounds(app->ui, bridge_node(app, heading)->id);
        const cui_bridge_rect content = bounds(app, draft);
        const cui_bridge_rect bottom = bounds(app, footer);
        assert(label.x == reference.x && label.y == reference.y);
        assert(label.w == reference.w && label.h == reference.h);
        assert(content.y == label.y + label.h + 7);
        assert(bottom.y == app->height - 48);
        assert(content.y + content.height + 7 == bottom.y);
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void input_reserves_workspace_height(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 540,
                                        .height = 400};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Search page");
    const cui_bridge_node input = add(app, root, CUI_BRIDGE_INPUT, "Filter notes");
    const cui_bridge_node draft = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Draft");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_gap(app, root, 7) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, draft, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 32) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, input, "draft") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, draft, "Workspace notes") == CUI_BRIDGE_OK);
    cui_bridge_input_layout_v1 layout = {
        .struct_size = sizeof layout,
        .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1,
        .width = -1,
    };
    assert(cui_bridge_input_configure_layout_v1(app, input, &layout) == CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 22,
        .line_height = 41,
    };
    float default_height = 0;
    for (unsigned i = 0; i < 4; ++i) {
        if (i == 1) {
            assert(cui_bridge_set_text_defaults_v2(app, root, &type) == CUI_BRIDGE_OK);
            cui_focus(app->ui, bridge_node(app, input)->id);
            assert(cui_bridge_queue_text(app, " review") == CUI_BRIDGE_OK);
        }
        if (i == 2)
            assert(cui_bridge_set_design_size(app, input, CUI_BRIDGE_SIZE_LG) == CUI_BRIDGE_OK);
        if (i == 3) {
            layout.height = 37;
            assert(cui_bridge_input_configure_layout_v1(app, input, &layout) == CUI_BRIDGE_OK);
        }
        app->height = options.height - 20 * i;
        step_width(app, options.width - 50 * i);
        const cui_bridge_rect field = bounds(app, input);
        const cui_bridge_rect content = bounds(app, draft);
        const cui_bridge_rect bottom = bounds(app, footer);
        assert(field.width == app->width - 32 && content.y == field.y + field.height + 7);
        assert(bottom.y == app->height - 48 && content.y + content.height + 7 == bottom.y);
        if (i == 0)
            default_height = field.height;
        if (i == 1) {
            assert(field.height > default_height &&
                   cui_focused(app->ui) == bridge_node(app, input)->id);
            cui_bridge_event_ex event;
            char text[64];
            uint32_t needed;
            assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) ==
                   CUI_BRIDGE_OK);
            assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == input.slot);
            assert(strstr(text, " review") && strlen(text) == strlen("draft review"));
        }
        if (i == 3)
            assert(field.height == layout.height);
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void alert_reserves_workspace_height(bool trailing, bool grouped) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 620,
                                        .height = 430};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node page = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Report");
    cui_bridge_node viewport;
    if (trailing)
        viewport = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Report details");
    const cui_bridge_node group =
        grouped ? add(app, page, CUI_BRIDGE_COLUMN, "Report notice") : page;
    const cui_bridge_node alert = add(app, group, CUI_BRIDGE_ALERT, "Report status");
    if (!trailing)
        viewport = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Report details");
    const cui_bridge_node footer = add(app, page, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_gap(app, page, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, alert, "Waiting for review") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(
               app, alert, "The workspace report is ready for everyone on the review team.") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, viewport, "Current report") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, viewport, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 30) == CUI_BRIDGE_OK);
    if (grouped) {
        const cui_bridge_container_layout_v1 layout = {
            .struct_size = sizeof layout,
            .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
            .padding_left = 7,
            .padding_right = 11,
            .padding_top = 5,
            .padding_bottom = 6,
        };
        assert(cui_bridge_set_container_layout_v1(app, group, &layout) == CUI_BRIDGE_OK);
    }

    const cui_id focus = bridge_node(app, viewport)->id;
    const float widths[] = {620, 238, 620, 238, 238, 166};
    float wide = 0, narrow = 0, scoped = 0;
    for (size_t i = 0; i < sizeof widths / sizeof *widths; ++i) {
        if (i == 3) {
            const cui_bridge_text_defaults_v2 type = {
                .struct_size = sizeof type,
                .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
                .font_size = 20,
                .line_height = 28,
            };
            assert(cui_bridge_set_text_defaults_v2(app, group, &type) == CUI_BRIDGE_OK);
        }
        if (i == 4) {
            assert(cui_bridge_set_severity_v1(app, alert, CUI_BRIDGE_SEVERITY_NEUTRAL_V1) ==
                   CUI_BRIDGE_OK);
            assert(cui_bridge_set_text(app, alert, "") == CUI_BRIDGE_OK);
        }
        if (i == 5) {
            assert(cui_bridge_set_text(app, alert, "WorkspaceReviewReport") == CUI_BRIDGE_OK);
            assert(cui_bridge_set_detail_text(app, alert, "A long caption can reflow beside it.") ==
                   CUI_BRIDGE_OK);
        }
        app->height = i == 2 ? 345 : options.height;
        step_width(app, widths[i]);
        const cui_bridge_rect notice = bounds(app, alert);
        const cui_bridge_rect block = grouped ? bounds(app, group) : notice;
        const cui_bridge_rect content = bounds(app, viewport);
        const cui_bridge_rect bottom = bounds(app, footer);
        assert(fabsf(bottom.y + bottom.height - (app->height - 16)) < .01f);
        if (grouped) {
            assert(notice.x == block.x + 7 && notice.y == block.y + 5);
            assert(fabsf(notice.y + notice.height + 6 - block.y - block.height) < .01f);
        }
        if (trailing) {
            assert(fabsf(content.y + content.height + 8 - block.y) < .01f);
            assert(fabsf(block.y + block.height + 8 - bottom.y) < .01f);
        } else {
            assert(fabsf(block.y + block.height + 8 - content.y) < .01f);
            assert(fabsf(content.y + content.height + 8 - bottom.y) < .01f);
        }
        assert(content.height > 0);
        if (i == 5)
            assert(notice.x + notice.width > widths[i] - 16);
        else
            assert(notice.x + notice.width <= content.x + content.width);
        if (i == 0) {
            wide = notice.height;
            cui_focus(app->ui, focus);
        } else {
            assert(cui_focused(app->ui) == focus);
        }
        if (i == 1) {
            narrow = notice.height;
            assert(narrow > wide);
        } else if (i == 2) {
            assert(notice.height == wide);
        } else if (i == 3) {
            scoped = notice.height;
            assert(scoped > narrow);
        } else if (i == 4) {
            assert(notice.height < scoped);
        }
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void empty_state_reserves_workspace_height(float width, bool beside_action, bool trailing) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 480,
                                        .height = 410};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node page = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Release");
    cui_bridge_node document;
    if (trailing)
        document = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Report");
    const cui_bridge_node row = beside_action ? add(app, page, CUI_BRIDGE_ROW, "Actions") : page;
    if (beside_action) {
        assert(cui_bridge_set_visual_size(app, row, -1, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, row, 8) == CUI_BRIDGE_OK);
    }
    const cui_bridge_node card = add(app, row, CUI_BRIDGE_EMPTY_VIEW, "No results");
    cui_bridge_node action = {0};
    if (beside_action) {
        action = add(app, row, CUI_BRIDGE_BUTTON, "Retry");
        assert(cui_bridge_set_text(app, action, "Retry") == CUI_BRIDGE_OK);
    }
    if (!trailing)
        document = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Report");
    const cui_bridge_node footer = add(app, page, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_gap(app, page, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, card, width, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, card, "No release checks yet") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(
               app, card, "Results will appear after the review team runs its checks.") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document, "Release notes") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 30) == CUI_BRIDGE_OK);

    float wide = 0, narrow = 0;
    const cui_id document_id = bridge_node(app, document)->id;
    const unsigned steps = width == 0 ? 5 : 4;
    for (unsigned step = 0; step < steps; ++step) {
        if (step == 2) {
            const cui_bridge_text_defaults_v2 type = {
                .struct_size = sizeof type,
                .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
                .font_size = 20,
                .line_height = 28,
            };
            assert(cui_bridge_set_text_defaults_v2(app, row, &type) == CUI_BRIDGE_OK);
        }
        if (step == 3)
            assert(cui_bridge_set_detail_text(app, card, "") == CUI_BRIDGE_OK);
        if (step == 4) {
            assert(cui_bridge_set_text(app, card, "AsynchronousReleaseVerification") ==
                   CUI_BRIDGE_OK);
            assert(cui_bridge_set_detail_text(
                       app, card, "Results will appear once checks finish.") == CUI_BRIDGE_OK);
        }
        step_width(app, step == 0 ? 480 : step == 4 ? 168 : 274);
        const cui_bridge_rect notice = bounds(app, card), content = bounds(app, document);
        const cui_bridge_rect bottom = bounds(app, footer);
        const cui_bridge_rect block = beside_action ? bounds(app, row) : notice;
        assert(bottom.y + bottom.height == app->height - 16);
        const cui_bridge_rect first = trailing ? content : block,
                              second = trailing ? block : content;
        assert(second.y == first.y + first.height + 8);
        assert(bottom.y == second.y + second.height + 8 && content.height > 0);
        if (beside_action) {
            const cui_bridge_rect button = bounds(app, action);
            assert(fabsf(button.x - (notice.x + notice.width + 8)) < .01f);
            assert(fabsf(button.x + button.width - (block.x + block.width)) < .01f);
        } else if (width != 0) {
            assert(notice.width == (width < 0 ? content.width : width));
        }
        if (step == 0) {
            wide = notice.height;
            cui_focus(app->ui, document_id);
        } else {
            assert(cui_focused(app->ui) == document_id);
        }
        if (step == 1) {
            narrow = notice.height;
            assert(width > 0 ? narrow == wide : narrow > wide);
        } else if (step == 2) {
            assert(notice.height > narrow);
            narrow = notice.height;
        } else if (step == 3) {
            assert(notice.height < narrow);
        } else if (step == 4) {
            assert(notice.width > content.width);
        }
        empty(app);
    }
    if (beside_action) {
        const float collapsed_width = 32 + 8 + bounds(app, action).width;
        step_width(app, collapsed_width);
        cui_bridge_rect omitted;
        assert(cui_bridge_node_bounds(app, card, &omitted) == CUI_BRIDGE_INVALID_STATE);
        const cui_bridge_rect bottom = bounds(app, footer);
        assert(bottom.y + bottom.height == app->height - 16);
        assert(cui_focused(app->ui) == document_id);
        step_width(app, 274);
        assert(bounds(app, card).height > 0);
        assert(cui_focused(app->ui) == document_id);
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void form_reserves_workspace_height(bool trailing, bool scaled) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 620,
                                        .height = 540};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node page = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Preferences");
    cui_bridge_node viewport;
    if (trailing)
        viewport = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Preview");
    const cui_bridge_node form = add(app, page, CUI_BRIDGE_FORM, "Account");
    const cui_bridge_node field = add(app, form, CUI_BRIDGE_ITEM, "Email");
    const cui_bridge_node input = add(app, field, CUI_BRIDGE_INPUT, "address");
    const cui_bridge_node actions = add(app, form, CUI_BRIDGE_ITEM, "Actions");
    const cui_bridge_node save = add(app, actions, CUI_BRIDGE_BUTTON, "Save");
    if (!trailing)
        viewport = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Preview");
    const cui_bridge_node footer = add(app, page, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_gap(app, page, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, field, "Email address for workspace notifications") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, field,
                                      "Use the address where you want to receive new activity and "
                                      "weekly workspace updates.") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, input, "alex@example.org") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, actions, "Changes") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, save, "Save changes") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, viewport, "Account preview") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, viewport, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, form, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 30) == CUI_BRIDGE_OK);
    const cui_bridge_input_layout_v1 input_layout = {.struct_size = sizeof input_layout,
                                                     .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1,
                                                     .width = -1};
    assert(cui_bridge_input_configure_layout_v1(app, input, &input_layout) == CUI_BRIDGE_OK);
    const cui_bridge_form_layout_v1 layout = {.struct_size = sizeof layout,
                                              .schema_version = CUI_BRIDGE_FORM_LAYOUT_V1,
                                              .label_width = 148,
                                              .inline_min_width = 420};
    assert(cui_bridge_form_configure_layout_v1(app, form, &layout) == CUI_BRIDGE_OK);
    if (scaled) {
        const cui_bridge_text_defaults_v2 type = {
            .struct_size = sizeof type,
            .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
            .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
            .font_size = 22,
            .line_height = 31,
        };
        assert(cui_bridge_set_design_size(app, form, CUI_BRIDGE_SIZE_2XL) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_text_defaults_v2(app, page, &type) == CUI_BRIDGE_OK);
    }
    const cui_id input_id = bridge_node(app, input)->id;
    const cui_id label_id = cui_form_label_id(bridge_node(app, field)->id);
    const float widths[] = {620, 452, 451, 242, 620};
    float wide = 0;
    for (size_t i = 0; i < sizeof widths / sizeof widths[0]; ++i) {
        if (i == 2) {
            cui_focus(app->ui, input_id);
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_END, 0, 0) ==
                   CUI_BRIDGE_OK);
            assert(cui_bridge_queue_text(app, ".uk") == CUI_BRIDGE_OK);
        }
        app->height = i == 4 ? 400 : options.height;
        step_width(app, widths[i]);
        const cui_bridge_rect card = bounds(app, form), contents = bounds(app, viewport);
        const cui_bridge_rect bottom = bounds(app, footer), control = bounds(app, input);
        const cui_rect label = cui_bounds(app->ui, label_id);
        assert(card.width == widths[i] - 32 && contents.height > 0);
        assert(fabsf(bottom.y + bottom.height - (app->height - 16)) < .01f);
        const cui_bridge_rect first = trailing ? contents : card;
        const cui_bridge_rect second = trailing ? card : contents;
        assert(fabsf(first.y + first.height + 8 - second.y) < .01f);
        assert(fabsf(second.y + second.height + 8 - bottom.y) < .01f);
        if (widths[i] < 452)
            assert(control.x == card.x && control.width == card.width && control.y > label.y);
        else
            assert(control.x > label.x && label.w == 148);
        if (i == 0)
            wide = card.height;
        if (i == 3)
            assert(card.height > wide);
        if (i == 4)
            assert(card.height == wide);
        if (i >= 2)
            assert(cui_focused(app->ui) == input_id);
        if (i == 2) {
            cui_bridge_event_ex notice;
            char text[64];
            uint32_t needed;
            assert(cui_bridge_poll_event_ex(app, &notice, text, sizeof text, &needed) ==
                   CUI_BRIDGE_OK);
            assert(notice.node.slot == input.slot && notice.type == CUI_BRIDGE_EVENT_CHANGE &&
                   !strcmp(text, "alex@example.org.uk"));
            size_t count;
            const cui_semantic *semantics = cui_semantics(app->ui, &count);
            const cui_semantic *edit = NULL;
            for (size_t j = 0; j < count; ++j)
                if (semantics[j].id == input_id)
                    edit = &semantics[j];
            assert(edit && edit->details.labelled_by == label_id &&
                   edit->details.description.length == strlen(bridge_node(app, field)->detail));
        }
        empty(app);
    }
    assert(cui_bridge_set_visual_size(app, form, 360, 0) == CUI_BRIDGE_OK);
    app->height = options.height;
    step_width(app, 620);
    const float fixed_height = bounds(app, form).height;
    const float viewport_height = bounds(app, viewport).height;
    step_width(app, 490);
    assert(bounds(app, form).width == 360 && bounds(app, form).height == fixed_height);
    assert(bounds(app, viewport).height == viewport_height);
    assert(bounds(app, input).y > cui_bounds(app->ui, label_id).y);
    assert(cui_focused(app->ui) == input_id);
    empty(app);
    cui_bridge_destroy(app);
}

static void popup_triggers_reserve_preview_height(bool in_row, bool trailing) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 760,
                                        .height = 520};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    app->theme.font_size = 18.5f;
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Reader");
    cui_bridge_node preview;
    if (trailing)
        preview = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Preview");
    const cui_bridge_node tools = in_row ? add(app, root, CUI_BRIDGE_ROW, "Preview options") : root;
    if (in_row) {
        assert(cui_bridge_set_visual_size(app, tools, -1, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, tools, 8) == CUI_BRIDGE_OK);
    }
    const cui_bridge_node select = add(app, tools, CUI_BRIDGE_SELECT, "Format");
    const cui_bridge_node pdf = add(app, select, CUI_BRIDGE_ITEM, "PDF");
    const cui_bridge_node combo = add(app, tools, CUI_BRIDGE_COMBOBOX, "Reviewer");
    const cui_bridge_node menu = add(app, tools, CUI_BRIDGE_MENU, "Actions");
    const cui_bridge_node split = add(app, tools, CUI_BRIDGE_DROPDOWN_BUTTON, "Export");
    if (!trailing)
        preview = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Preview");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, preview, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 30) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, preview, "## Print preview") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, select, "Format") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, pdf, "PDF") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, menu, "Actions") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, split, "Export") == CUI_BRIDGE_OK);

    const float widths[] = {760, 598, 634, 640, 615};
    float preview_height = 0;
    for (unsigned frame = 0; frame < sizeof widths / sizeof *widths; ++frame) {
        if (frame == 1) {
            const cui_bridge_text_defaults_v2 type = {
                .struct_size = sizeof type,
                .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
                .font_size = 21,
                .line_height = 48,
            };
            assert(cui_bridge_set_text_defaults_v2(app, tools, &type) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_design_size(app, select, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_design_size(app, split, CUI_BRIDGE_SIZE_LG) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_visual_size(app, combo, 152, 47) == CUI_BRIDGE_OK);
        }
        if (frame == 4)
            assert(cui_bridge_set_visual_size(app, combo, 152, 0) == CUI_BRIDGE_OK);
        if (frame == 2 || frame == 3) {
            const cui_bridge_rect hit = bounds(app, frame == 2 ? select : pdf);
            const float x = hit.x + hit.width / 2, y = hit.y + hit.height / 2;
            assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
            assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
        }
        step_width(app, widths[frame]);
        const cui_bridge_rect view = bounds(app, preview), bottom = bounds(app, footer);
        const float select_height = bounds(app, select).height,
                    combo_height = bounds(app, combo).height;
        const float menu_height = bounds(app, menu).height,
                    split_height = bounds(app, split).height;
        const float reserved = in_row ? bounds(app, tools).height
                                      : select_height + combo_height + menu_height + split_height;
        const float total = view.height + reserved + (in_row ? 16 : 40) + bottom.height;
        if (fabsf(total - (options.height - 32)) >= .02f)
            fprintf(stderr,
                    "Popup layout frame %u (row %d, trailing %d): preview %.2f, triggers "
                    "%.2f %.2f %.2f %.2f, reserved %.2f, total %.2f\n",
                    frame, in_row, trailing, view.height, select_height, combo_height, menu_height,
                    split_height, reserved, total);
        assert(view.height > 0 && fabsf(total - (options.height - 32)) < .02f);
        assert(fabsf(bottom.y + bottom.height - (options.height - 16)) < .02f);
        if (frame)
            assert(select_height >= 48 && menu_height >= 48);
        if (frame > 0 && frame < 4)
            assert(combo_height == 47);
        if (frame == 4) {
            assert(combo_height == 61.875f);
            const float gained = combo_height - (in_row ? 48 : 47);
            assert(fabsf(view.height - (preview_height - gained)) < .02f);
        }
        if (frame == 1)
            preview_height = view.height;
        if (frame == 2 || frame == 3) {
            assert(view.height == preview_height);
            assert(bridge_node(app, select)->choice_popup.overlay.open == (frame == 2));
        }
        if (frame == 4)
            assert(cui_focused(app->ui) == bridge_node(app, select)->id);
        if (frame == 3) {
            cui_bridge_event_ex event;
            char text[32];
            uint32_t needed;
            assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) ==
                   CUI_BRIDGE_OK);
            assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == select.slot &&
                   event.selected.slot == pdf.slot);
        }
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void color_picker_reserves_preview_height(bool in_row, bool trailing) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 760,
                                        .height = 560};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    app->theme.padding = 9.75f;
    app->theme.gap = 7.5f;
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Appearance");
    cui_bridge_node preview;
    if (trailing)
        preview = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Preview");
    const cui_bridge_node tools = in_row ? add(app, root, CUI_BRIDGE_ROW, "Colors") : root;
    const cui_bridge_node picker = add(app, tools, CUI_BRIDGE_COLOR_PICKER, "Accent");
    if (!trailing)
        preview = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Preview");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Footer");
    if (in_row)
        assert(cui_bridge_set_visual_size(app, tools, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, preview, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 30) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, preview, "## Theme preview") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_color_rgba(app, picker, UINT32_C(0x158a72ff)) == CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .line_height = 56,
    };
    assert(cui_bridge_set_text_defaults_v2(app, tools, &type) == CUI_BRIDGE_OK);
    const float heights[] = {560, 540, 520, 520, 520, 560};
    const cui_id red = cui_color_part_id(bridge_node(app, picker)->id, 20);
    float trigger_height = 0, inline_height = 0;
    for (unsigned frame = 0; frame < sizeof heights / sizeof *heights; ++frame) {
        if (frame == 1) {
            assert(cui_bridge_set_visual_size(app, picker, 187.5f, 0) == CUI_BRIDGE_OK);
            app->theme.font_size = 48;
            cui_focus(app->ui, red);
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_RIGHT, 0, 0) ==
                   CUI_BRIDGE_OK);
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_RIGHT, 0, 0) ==
                   CUI_BRIDGE_OK);
        } else if (frame == 2) {
            const cui_bridge_color_picker_popup_config_v1 popup = {.struct_size = sizeof popup};
            assert(cui_bridge_color_picker_set_popup_v1(app, picker, &popup) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_design_size(app, picker, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
        } else if (frame == 3) {
            const cui_bridge_rect hit = bounds(app, picker);
            const float x = hit.x + hit.width / 2, y = hit.y + hit.height / 2;
            assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
            assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
        } else if (frame == 4) {
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 0) ==
                   CUI_BRIDGE_OK);
        } else if (frame == 5) {
            assert(cui_bridge_color_picker_set_popup_v1(app, picker, NULL) == CUI_BRIDGE_OK);
        }
        app->height = heights[frame];
        step_width(app, 760 - 9 * frame);
        const cui_bridge_rect color = bounds(app, picker), view = bounds(app, preview),
                              bottom = bounds(app, footer);
        const cui_bridge_rect occupied = in_row ? bounds(app, tools) : color;
        if (fabsf(view.height + occupied.height + bottom.height + 16 - (app->height - 32)) >= .02f)
            fprintf(stderr, "ColorPicker frame %u, row %d, trailing %d: picker %.2f, pane %.2f\n",
                    frame, in_row, trailing, occupied.height, view.height);
        assert(view.height > 0);
        assert(fabsf(view.height + occupied.height + bottom.height + 16 - (app->height - 32)) <
               .02f);
        assert(fabsf(bottom.y + bottom.height - (app->height - 16)) < .02f);
        if (trailing)
            assert(fabsf(occupied.y - (view.y + view.height + 8)) < .02f);
        else
            assert(fabsf(view.y - (occupied.y + occupied.height + 8)) < .02f);
        if (frame == 1) {
            inline_height = color.height;
            cui_bridge_notification_v1 notice;
            char data[16];
            uint32_t needed;
            assert(cui_bridge_poll_value_notification_v1(
                       app, sizeof notice, CUI_BRIDGE_VALUE_COLOR_RGBA_V1, &notice, data,
                       sizeof data, &needed) == CUI_BRIDGE_OK);
            assert(notice.node.slot == picker.slot && notice.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
                   notice.payload_kind == CUI_BRIDGE_PAYLOAD_COLOR_RGBA &&
                   notice.payload.color_rgba == UINT32_C(0x168a72ff));
        }
        if (frame == 2) {
            assert(color.height >= 56 && color.height < inline_height);
            trigger_height = color.height;
        }
        if (frame == 3 || frame == 4) {
            assert(color.height == trigger_height);
            assert(bridge_node(app, picker)->color_popup->state.overlay.open == (frame == 3));
        }
        if (frame == 5)
            assert(color.height == inline_height);
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void replace_numeric_date(cui_bridge_app *app, cui_id entry, const char *text) {
    cui_focus(app->ui, entry);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL,
                                0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, text) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
}

static void date_picker_reserves_preview_height(cui_bridge_kind kind, bool in_row, bool trailing,
                                                bool numeric) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 740,
                                        .height = 520};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    app->theme.gap = 7.5f;
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Schedule");
    cui_bridge_node preview;
    if (trailing)
        preview = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Preview");
    const cui_bridge_node tools = in_row ? add(app, root, CUI_BRIDGE_ROW, "Dates") : root;
    const cui_bridge_node picker = add(app, tools, kind, "Publication");
    if (!trailing)
        preview = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Preview");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Footer");
    if (in_row) {
        assert(cui_bridge_set_visual_size(app, tools, -1, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, tools, 8) == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, preview, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 30) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, preview, "## Release preview") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, picker, "Choose a release date") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, picker, 178, 0) == CUI_BRIDGE_OK);
    const cui_bridge_node_record *node = bridge_node(app, picker);
    const bool date_time = kind == CUI_BRIDGE_DATE_TIME_PICKER;
    cui_id clear_id;
    if (date_time) {
        const cui_bridge_date_time_picker_config_v1 config = {
            .struct_size = sizeof config,
            .schema_version = CUI_BRIDGE_DATE_TIME_PICKER_CONFIG_VERSION_V1,
            .flags = CUI_BRIDGE_DATE_TIME_CLEANABLE_V1 | CUI_BRIDGE_DATE_TIME_TWELVE_HOUR_V1,
        };
        const cui_bridge_date_time_v1 value = {.date = {2026, 7, 15}, .time = {16, 30, 0}};
        assert(cui_bridge_date_time_picker_configure_v1(app, picker, &config, NULL) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_date_time_picker_set_value_v1(app, picker, &value) == CUI_BRIDGE_OK);
        clear_id = node->date_time->clear_id;
    } else {
        const cui_bridge_date_picker_actions_config_v1 config = {
            .struct_size = sizeof config,
            .schema_version = CUI_BRIDGE_DATE_PICKER_ACTIONS_VERSION_V1,
            .cleanable = 1,
        };
        const cui_bridge_date_presentation_v1 display = {
            .struct_size = sizeof display,
            .schema_version = CUI_BRIDGE_DATE_PRESENTATION_VERSION_V1,
            .locale = CUI_BRIDGE_DATE_LOCALE_DE_V1,
            .pattern = "%d %B %Y",
            .pattern_length = sizeof "%d %B %Y" - 1,
        };
        assert(cui_bridge_set_date_presentation_v1(app, picker, &display) == CUI_BRIDGE_OK);
        assert(cui_bridge_date_picker_set_actions_v1(app, picker, &config, NULL) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_date(app, picker, (cui_bridge_date){2026, 7, 15}) == CUI_BRIDGE_OK);
        clear_id = node->date_actions->clear_id;
    }
    if (numeric) {
        const cui_bridge_date_picker_entry_config_v1 entry = {
            .struct_size = sizeof entry,
            .schema_version = CUI_BRIDGE_DATE_PICKER_ENTRY_VERSION_V1,
            .invalid_message = "Enter a calendar date with a valid day, month and year.",
            .invalid_message_length =
                sizeof "Enter a calendar date with a valid day, month and year." - 1,
        };
        assert(cui_bridge_date_picker_set_entry_v1(app, picker, &entry) == CUI_BRIDGE_OK);
    }
    const cui_id entry_id = numeric ? bridge_date_entry_id(node) : 0;
    float valid_span = 0;
    for (unsigned frame = 0; frame < (numeric ? 6u : 4u); ++frame) {
        if (frame == 1) {
            const cui_bridge_text_defaults_v2 type = {
                .struct_size = sizeof type,
                .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                .fields = CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
                .line_height = 49,
            };
            assert(cui_bridge_set_text_defaults_v2(app, tools, &type) == CUI_BRIDGE_OK);
        } else if (frame == 2 && !numeric) {
            const cui_rect hit = cui_bounds(app->ui, clear_id);
            const float x = hit.x + hit.w / 2, y = hit.y + hit.h / 2;
            assert(hit.w > 0 && hit.h > 0);
            assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
            assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
        } else if (frame == 2 || frame == 4) {
            replace_numeric_date(app, entry_id, frame == 2 ? "31.02.2026" : "20.07.2026");
        } else if (numeric && frame == 3) {
            assert(cui_bridge_set_visual_size(app, picker, 124, 0) == CUI_BRIDGE_OK);
        }
        app->height = 520 - 5 * frame;
        step_width(app, 740 - 13 * frame);
        const cui_bridge_rect trigger = bounds(app, picker), view = bounds(app, preview),
                              bottom = bounds(app, footer);
        const cui_rect clear = cui_bounds(app->ui, clear_id);
        const cui_rect entry = numeric ? cui_bounds(app->ui, entry_id) : (cui_rect){0};
        const float first = numeric ? entry.y : trigger.y;
        const float last = clear.h > 0 ? fmaxf(clear.y + clear.h, trigger.y + trigger.height)
                                       : trigger.y + trigger.height;
        const float occupied = in_row ? bounds(app, tools).height : last - first;
        /* A trailing control that changed its content schedules a fresh frame. */
        if (!trailing || (frame != 2 && frame != 4)) {
            if (fabsf(view.height + occupied + bottom.height + 16 - (app->height - 32)) >= .02f)
                fprintf(stderr,
                        "Date picker %d frame %u, row %d, trailing %d, numeric %d: "
                        "picker %.2f, pane %.2f\n",
                        kind, frame, in_row, trailing, numeric, occupied, view.height);
            assert(view.height > 0);
            assert(fabsf(view.height + occupied + bottom.height + 16 - (app->height - 32)) < .02f);
            assert(fabsf(bottom.y + bottom.height - (app->height - 16)) < .02f);
        }
        if (frame == 1)
            valid_span = trigger.y - first;
        if (frame)
            assert(trigger.height >= 49);
        if (numeric && (frame == 2 || frame == 3))
            assert(trigger.y - first > valid_span + 24);
        if (numeric && frame >= 4)
            assert(fabsf(trigger.y - first - valid_span) < .02f);
        if (!numeric)
            assert((clear.w > 0) == (frame < 2));
        if ((!numeric && frame == 2) || (numeric && frame == 4)) {
            cui_bridge_notification_v1 notice;
            char data[64];
            uint32_t needed;
            assert(cui_bridge_poll_value_notification_v1(
                       app, sizeof notice,
                       date_time ? CUI_BRIDGE_VALUE_DATE_TIME_V1 : CUI_BRIDGE_VALUE_DATE_V1,
                       &notice, data, sizeof data, &needed) == CUI_BRIDGE_OK);
            assert(notice.kind == CUI_BRIDGE_NOTIFY_CHANGE && notice.node.slot == picker.slot);
            if (date_time)
                assert(notice.payload_kind == CUI_BRIDGE_PAYLOAD_DATE_TIME &&
                       !notice.payload.date_time.date.year);
            else
                assert(notice.payload_kind == CUI_BRIDGE_PAYLOAD_DATE &&
                       notice.payload.date.day == (numeric ? 20 : 0));
        }
        empty(app);
    }
    const cui_bridge_rect closed = bounds(app, picker);
    const float view_height = bounds(app, preview).height;
    const float x = closed.x + closed.width / 2, y = closed.y + closed.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step_width(app, app->width);
    assert(bridge_popup_overlay(bridge_node(app, picker))->open);
    assert(bounds(app, preview).height == view_height &&
           bounds(app, picker).height == closed.height);
    empty(app);
    cui_bridge_destroy(app);
}

static void calendar_reserves_grid_height(bool in_row, bool trailing) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 640,
                                        .height = 520};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    app->theme.padding = 9.75f;
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Schedule");
    cui_bridge_node preview;
    if (trailing)
        preview = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Preview");
    const cui_bridge_node tools = in_row ? add(app, root, CUI_BRIDGE_ROW, "Dates") : root;
    const cui_bridge_node calendar = add(app, tools, CUI_BRIDGE_CALENDAR, "Calendar");
    if (!trailing)
        preview = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Preview");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Footer");
    if (in_row)
        assert(cui_bridge_set_visual_size(app, tools, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, preview, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 30) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, preview, "## Schedule preview") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_date(app, calendar, (cui_bridge_date){2026, 7, 15}) == CUI_BRIDGE_OK);
    const cui_bridge_date_presentation_v1 display = {
        .struct_size = sizeof display,
        .schema_version = CUI_BRIDGE_DATE_PRESENTATION_VERSION_V1,
        .locale = CUI_BRIDGE_DATE_LOCALE_DE_V1,
    };
    assert(cui_bridge_set_date_presentation_v1(app, calendar, &display) == CUI_BRIDGE_OK);
    const cui_id id = bridge_node(app, calendar)->id;
    const cui_date target = {2024, 2, 29};
    const cui_id actions[] = {0, cui_calendar_navigation_id(id, 5), cui_calendar_year_id(id, 2024),
                              cui_calendar_month_id(id, 2), cui_calendar_day_id(id, target)};
    const cui_calendar_view views[] = {CUI_CALENDAR_DAYS, CUI_CALENDAR_YEARS, CUI_CALENDAR_MONTHS,
                                       CUI_CALENDAR_DAYS, CUI_CALENDAR_DAYS};
    const float grid_heights[] = {278.4f, 252, 171.2f, 278.4f, 278.4f};
    for (unsigned phase = 0; phase < sizeof actions / sizeof *actions; ++phase) {
        if (phase == 1)
            assert(cui_bridge_set_text_defaults_v1(app, tools, 22, 37, 0) == CUI_BRIDGE_OK);
        if (actions[phase]) {
            const cui_rect hit = cui_bounds(app->ui, actions[phase]);
            assert(hit.w > 0 && hit.h > 0);
            const float x = hit.x + hit.w / 2, y = hit.y + hit.h / 2;
            assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
            assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
        }
        app->height = 520 - 7 * phase;
        step_width(app, 640 - 23 * phase);
        assert(bridge_node(app, calendar)->calendar_state.view == views[phase]);
        const cui_bridge_rect grid = bounds(app, calendar);
        assert(fabsf(grid.height - grid_heights[phase]) < .02f);
        assert(fabsf(grid.width - 254) < .02f);
        if (trailing && phase > 0 && phase < 4) {
            assert(cui_get_redraw_schedule(app->ui).immediate);
            step_width(app, app->width);
        }
        const cui_bridge_rect document = bounds(app, preview), bottom = bounds(app, footer);
        assert(document.height > 0);
        assert(fabsf(document.height + grid.height + bottom.height + 16 - (app->height - 32)) <
               .02f);
        assert(fabsf(bottom.y + bottom.height - (app->height - 16)) < .02f);
        if (phase == 4) {
            cui_bridge_notification_v1 notice;
            char data[32];
            uint32_t required;
            assert(cui_bridge_poll_value_notification_v1(app, sizeof notice,
                                                         CUI_BRIDGE_VALUE_DATE_V1, &notice, data,
                                                         sizeof data, &required) == CUI_BRIDGE_OK);
            assert(notice.kind == CUI_BRIDGE_NOTIFY_CHANGE && notice.node.slot == calendar.slot &&
                   notice.payload_kind == CUI_BRIDGE_PAYLOAD_DATE);
            assert(notice.payload.date.year == target.year &&
                   notice.payload.date.month == target.month &&
                   notice.payload.date.day == target.day);
        }
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void media_header_reserves_preview_height(bool in_row, bool trailing) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 760,
                                        .height = 520};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node page = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Story");
    cui_bridge_node preview;
    if (trailing)
        preview = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Story preview");
    const cui_bridge_node section = in_row ? add(app, page, CUI_BRIDGE_ROW, "Story header") : page;
    if (in_row) {
        assert(cui_bridge_set_visual_size(app, section, -1, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, section, 8) == CUI_BRIDGE_OK);
    }
    const cui_bridge_node avatar = add(app, section, CUI_BRIDGE_AVATAR, "Author");
    const cui_bridge_node label = add(app, section, CUI_BRIDGE_LABEL, "Story title");
    const cui_bridge_node icon = add(app, section, CUI_BRIDGE_ICON, "Status");
    const cui_bridge_node image = add(app, section, CUI_BRIDGE_IMAGE, "Cover");
    if (!trailing)
        preview = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Story preview");
    const cui_bridge_node footer = add(app, page, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_gap(app, page, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, preview, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 28) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, avatar, "Dana Walsh") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, icon, "check") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, preview, "## Article contents") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, label,
                               "The field notes, interviews and photography from our summer trip "
                               "through the mountains") == CUI_BRIDGE_OK);
    const cui_bridge_label_layout_v1 layout = {.struct_size = sizeof layout,
                                               .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
                                               .width = in_row && trailing ? 0 : -1};
    assert(cui_bridge_label_configure_layout_v1(app, label, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text_defaults_v1(app, section, 22, 28, 0) == CUI_BRIDGE_OK);

    float wide_header = 0;
    const float widths[] = {760, 360, 760, 760};
    for (size_t frame = 0; frame < sizeof widths / sizeof *widths; ++frame) {
        if (frame == 2) {
            uint8_t pixels[3 * 94 * 4];
            memset(pixels, 255, sizeof pixels);
            assert(cui_bridge_set_image_rgba(app, image, pixels, 3, 94, 12, sizeof pixels) ==
                   CUI_BRIDGE_OK);
            assert(cui_bridge_set_design_size(app, avatar, CUI_BRIDGE_SIZE_LG) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_visual_size(app, icon, 28, 48) == CUI_BRIDGE_OK);
        } else if (frame == 3) {
            const char svg[] = "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 12 12'>"
                               "<path d='M0 0h12v12z'/></svg>";
            const cui_bridge_icon_limits_v1 limits = {.struct_size = sizeof limits,
                                                      .schema_version = 1};
            cui_bridge_icon_handle_v1 handle;
            assert(cui_bridge_icon_create_v1(app, &limits, &handle) == CUI_BRIDGE_OK);
            assert(cui_bridge_icon_set_source_v1(app, handle, CUI_BRIDGE_ICON_DATA_V1, svg,
                                                 sizeof svg - 1) == CUI_BRIDGE_OK);
            const cui_bridge_icon_options_v1 presentation = {
                .struct_size = sizeof presentation,
                .schema_version = 1,
                .flags = CUI_BRIDGE_ICON_CONSTRAINTS_V1,
                .constraints = {.struct_size = sizeof presentation.constraints,
                                .schema_version = 1,
                                .flags = CUI_BRIDGE_ICON_MIN_HEIGHT_V1,
                                .min_height = 116}};
            assert(cui_bridge_icon_configure_node_v1(app, icon, handle, &presentation, "Status",
                                                     6) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_visual_size(app, image, 48, 52) == CUI_BRIDGE_OK);
        }
        step_width(app, widths[frame]);
        const cui_bridge_rect view = bounds(app, preview), bottom = bounds(app, footer);
        const cui_bridge_rect portrait = bounds(app, avatar), title = bounds(app, label),
                              symbol = bounds(app, icon), cover = bounds(app, image);
        const float reserved = in_row
                                   ? bounds(app, section).height
                                   : portrait.height + title.height + symbol.height + cover.height;
        assert(view.height > 0 && fabsf(view.height + reserved + (in_row ? 16 : 40) +
                                        bottom.height - (options.height - 32)) < .01f);
        assert(fabsf(bottom.y + bottom.height - (options.height - 16)) < .01f);
        assert(portrait.height == (frame >= 2 ? 80 : 40));
        assert(symbol.height == (frame == 3 ? 116 : frame == 2 ? 48 : 22));
        assert(cover.height == (frame == 3 ? 52 : frame == 2 ? 94 : 64));
        if (in_row && (frame == 1 || !trailing)) {
            const float used_width = portrait.width + title.width + symbol.width + cover.width;
            assert(fabsf(used_width + 24 - (widths[frame] - 32)) < .01f);
            assert(fabsf(title.x - (portrait.x + portrait.width + 8)) < .01f);
        }
        if (!frame)
            wide_header = reserved;
        else if (frame == 1)
            assert(reserved > wide_header);
        if (frame == 3) {
            cui_bridge_icon_result_v1 icon_result = {.struct_size = sizeof icon_result,
                                                     .schema_version = 1};
            assert(cui_bridge_icon_get_node_result_v1(app, icon, &icon_result) == CUI_BRIDGE_OK);
            assert(icon_result.icon_error == CUI_ICON_OK &&
                   icon_result.frame_sequence == app->last_core_frame);
        }
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void status_captions_reserve_workspace(cui_bridge_kind kind, bool beside, bool trailing) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 900,
                                        .height = 440};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node page =
        add(app, (cui_bridge_node){0}, beside ? CUI_BRIDGE_ROW : CUI_BRIDGE_COLUMN, "Workspace");
    const char caption[] = "Synchronizing workspace";
    cui_bridge_node view;
    if (trailing)
        view = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Reading pane");
    const cui_bridge_node status_scope = add(app, page, CUI_BRIDGE_COLUMN, "Status style");
    const cui_bridge_node indicator = add(app, status_scope, kind, "Sync status");
    if (!trailing)
        view = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Reading pane");
    assert(cui_bridge_set_text(app, indicator, caption) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, view, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, page, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(
               app, view,
               "Publish the latest notes and review the changes made by the workspace members "
               "before synchronizing the selected projects. You can continue reading while the "
               "draft is uploaded to the workspace.") == CUI_BRIDGE_OK);
    const float widths[] = {900, 620, 900, 900, 900};
    float initial_document_height = 0, initial_width = 0;
    for (size_t frame = 0; frame < sizeof widths / sizeof *widths; ++frame) {
        const float size = frame == 1 ? 24 : 16;
        const float line = frame == 1 ? 38 : 22;
        const cui_bridge_text_defaults_v2 typography = {
            .struct_size = sizeof typography,
            .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
            .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
            .font_size = size,
            .line_height = line,
        };
        if (frame == 3) {
            const char *updated = kind == CUI_BRIDGE_MARKER ? "Synchronizing\nPlease wait" : "";
            assert(cui_bridge_set_text(app, indicator, updated) == CUI_BRIDGE_OK);
        } else if (frame == 4) {
            const cui_bridge_text_defaults_v2 native = {
                .struct_size = sizeof native, .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2};
            assert(cui_bridge_set_text_defaults_v2(app, status_scope, &native) == CUI_BRIDGE_OK);
        } else {
            assert(cui_bridge_set_text_defaults_v2(app, status_scope, &typography) ==
                   CUI_BRIDGE_OK);
        }
        app->height = options.height - 30 * (frame == 1);
        step_width(app, widths[frame]);
        const cui_bridge_rect b = bounds(app, view);
        cui_rect caption_box;
        assert(
            cui_core_completed_box_bounds(app->ui, bridge_node(app, indicator)->id, &caption_box));
        const cui_bridge_rect a = {caption_box.x, caption_box.y, caption_box.w, caption_box.h};
        if (frame < 3)
            assert(a.height == line);
        else if (kind == CUI_BRIDGE_MARKER && frame == 3)
            assert(a.height == line * 2);
        else if (kind == CUI_BRIDGE_SHIMMER)
            assert(a.width == 0);
        assert(b.width > 0 && b.height > 0);
        const cui_text_view_state *document = &bridge_node(app, view)->text_view->state;
        assert(document->viewport.w == b.width && document->viewport.h == b.height);
        if (beside) {
            const cui_bridge_rect first = trailing ? b : a, second = trailing ? a : b;
            assert(fabsf(first.x + first.width + 8 - second.x) < .01f);
            assert(fabsf(a.width + b.width + 8 - (widths[frame] - 32)) < .01f);
            assert(b.height == app->height - 32);
        } else {
            const cui_bridge_rect first = trailing ? b : a, second = trailing ? a : b;
            assert(fabsf(first.y + first.height + 8 - second.y) < .01f);
            assert(fabsf(a.height + b.height + 8 - (app->height - 32)) < .01f);
        }
        if (frame == 0) {
            initial_width = a.width;
            initial_document_height = document->height;
        } else if (frame == 1) {
            assert(document->height > initial_document_height);
            assert(kind == CUI_BRIDGE_MARKER ? a.width == initial_width : a.width > initial_width);
        } else if (frame == 2) {
            assert(document->height == initial_document_height && a.width == initial_width);
        }
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void passive_status_reserves_preview_height(bool in_row, bool trailing) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 740,
                                        .height = 480};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    app->theme.font_size = 18.5f;
    const cui_bridge_node page = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Review");
    cui_bridge_node preview;
    if (trailing)
        preview = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Preview");
    const cui_bridge_node section = in_row ? add(app, page, CUI_BRIDGE_ROW, "Review status") : page;
    if (in_row) {
        assert(cui_bridge_set_visual_size(app, section, -1, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, section, 8) == CUI_BRIDGE_OK);
    }
    const cui_bridge_node badge = add(app, section, CUI_BRIDGE_BADGE, "Draft badge");
    const cui_bridge_node tag = add(app, section, CUI_BRIDGE_TAG, "Review tag");
    const cui_bridge_node key = add(app, section, CUI_BRIDGE_KBD, "Preview shortcut");
    const cui_bridge_node spinner = add(app, section, CUI_BRIDGE_SPINNER, "Synchronizing");
    if (!trailing)
        preview = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Preview");
    const cui_bridge_node footer = add(app, page, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_gap(app, page, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, preview, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 28) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, preview, "Review preview") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, badge, in_row ? "Draft" : "Draft is ready for review") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, tag, in_row ? "Indexing" : "Checking workspace notes") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, key, in_row ? "F1" : "Ctrl Shift Return") == CUI_BRIDGE_OK);

    cui_bridge_kbd_style_v1 style = {
        .struct_size = sizeof style,
        .schema_version = 1,
        .fields = CUI_BRIDGE_KBD_STYLE_FONT_SIZE | CUI_BRIDGE_KBD_STYLE_LINE_HEIGHT |
                  CUI_BRIDGE_KBD_STYLE_PADDING | CUI_BRIDGE_KBD_STYLE_WRAP,
        .font_size = 21,
        .line_height = 28,
        .padding_x = 6.75f,
        .padding_y = 3.25f,
    };
    const cui_bridge_spinner_config_v1 loading = {.struct_size = sizeof loading,
                                                  .schema_version = CUI_BRIDGE_SPINNER_V1,
                                                  .size = CUI_BRIDGE_SPINNER_LARGE,
                                                  .rem_size = 24,
                                                  .easing = CUI_BRIDGE_SPINNER_LINEAR};
    assert(cui_bridge_spinner_configure_v1(app, spinner, &loading) == CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 scoped = {
        .struct_size = sizeof scoped,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 23,
        .line_height = 33,
    };
    assert(cui_bridge_set_text_defaults_v2(app, section, &scoped) == CUI_BRIDGE_OK);
    float wide_badge = 0, wide_tag = 0;
    const float widths[] = {740, in_row ? 520 : 176, 740, 740};
    for (size_t frame = 0; frame < sizeof widths / sizeof widths[0]; ++frame) {
        if (frame == 1) {
            if (!in_row)
                style.fields |= CUI_BRIDGE_KBD_STYLE_FILL;
            assert(cui_bridge_set_kbd_style_v1(app, key, &style) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_design_size(app, spinner, CUI_BRIDGE_SIZE_3XL) == CUI_BRIDGE_OK);
        } else if (frame == 2) {
            assert(cui_bridge_set_kbd_stroke_v1(app, key, CUI_BRIDGE_MOD_CTRL,
                                                CUI_BRIDGE_KBD_PLAIN_V1, "K", 1, NULL,
                                                0) == CUI_BRIDGE_OK);
        } else if (frame == 3) {
            assert(cui_bridge_set_text(app, badge, "") == CUI_BRIDGE_OK);
            assert(cui_bridge_set_text(app, tag, "") == CUI_BRIDGE_OK);
        }
        step_width(app, widths[frame]);
        const cui_bridge_rect view = bounds(app, preview), bottom = bounds(app, footer);
        const cui_bridge_rect badge_box = bounds(app, badge), tag_box = bounds(app, tag);
        const cui_bridge_rect key_box = bounds(app, key), motion = bounds(app, spinner);
        const float reserved =
            in_row ? bounds(app, section).height
                   : badge_box.height + tag_box.height + key_box.height + motion.height;
        const float gaps = in_row ? 16 : 40;
        assert(view.height > 0 &&
               fabsf(view.height + reserved + gaps + bottom.height - (options.height - 32)) < .01f);
        assert(fabsf(bottom.y + bottom.height - (options.height - 16)) < .01f);
        if (!frame) {
            wide_badge = badge_box.height;
            wide_tag = tag_box.height;
            assert(motion.height == 36);
        } else if (frame == 1 && !in_row) {
            assert(badge_box.height > wide_badge && tag_box.height > wide_tag &&
                   key_box.height > style.line_height && key_box.width == view.width);
        } else if (frame != 3) {
            assert(badge_box.height == wide_badge && tag_box.height == wide_tag);
        }
        cui_bridge_spinner_presentation_v1 sample = {.struct_size = sizeof sample,
                                                     .schema_version = CUI_BRIDGE_SPINNER_V1};
        assert(cui_bridge_spinner_get_presentation_v1(app, spinner, &sample) == CUI_BRIDGE_OK);
        assert(sample.frame_sequence == app->last_core_frame);
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void choices_reserve_workspace_height(bool form_fields, bool in_row, bool trailing) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 760,
                                        .height = 840};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    app->theme.font_size = 18.5f;
    const cui_bridge_node page = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Preferences");
    cui_bridge_node viewport;
    if (trailing)
        viewport = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Preview");
    const cui_bridge_node section = form_fields ? add(app, page, CUI_BRIDGE_FORM, "Notifications")
                                    : in_row    ? add(app, page, CUI_BRIDGE_ROW, "Options")
                                                : page;
    assert(cui_bridge_set_gap(app, page, 8) == CUI_BRIDGE_OK);
    if (section.slot != page.slot)
        assert(cui_bridge_set_visual_size(app, section, -1, 0) == CUI_BRIDGE_OK);
    if (in_row)
        assert(cui_bridge_set_gap(app, section, 6) == CUI_BRIDGE_OK);
    if (form_fields) {
        const cui_bridge_form_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_FORM_LAYOUT_V1,
                                                  .label_width = 148,
                                                  .inline_min_width = 420};
        assert(cui_bridge_form_configure_layout_v1(app, section, &layout) == CUI_BRIDGE_OK);
    }
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 20,
        .line_height = 33,
    };
    assert(cui_bridge_set_text_defaults_v2(app, page, &type) == CUI_BRIDGE_OK);
    const cui_bridge_kind kinds[] = {CUI_BRIDGE_CHECKBOX, CUI_BRIDGE_SWITCH, CUI_BRIDGE_TOGGLE,
                                     CUI_BRIDGE_RADIO};
    const char *names[] = {"Updates", "Digest", "Alerts", "Mentions"};
    const char *labels[] = {"Email every update from the projects you follow",
                            "Send a summary of new activity every Friday",
                            "Show a badge while there are unread messages",
                            "Notify me when a teammate mentions me in a review"};
    cui_bridge_node choices[4];
    for (size_t i = 0; i < 4; ++i) {
        char field_key[32];
        snprintf(field_key, sizeof field_key, "%s field", names[i]);
        const cui_bridge_node parent =
            form_fields ? add(app, section, CUI_BRIDGE_ITEM, field_key) : section;
        if (form_fields)
            assert(cui_bridge_set_text(app, parent, names[i]) == CUI_BRIDGE_OK);
        choices[i] = add(app, parent, kinds[i], names[i]);
        assert(cui_bridge_set_text(app, choices[i],
                                   in_row ? (i == 2 ? "" : names[i]) : labels[i]) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_design_size(app, choices[i], CUI_BRIDGE_SIZE_LG) == CUI_BRIDGE_OK);
    }
    const cui_bridge_radio_paint_v1 paint = {.struct_size = sizeof paint,
                                             .schema_version = 1,
                                             .fields = CUI_BRIDGE_RADIO_ROOT_PADDING |
                                                       CUI_BRIDGE_RADIO_ROOT_GAP |
                                                       CUI_BRIDGE_RADIO_INDICATOR_EXTENT,
                                             .root_padding = 7.75f,
                                             .root_gap = 13.5f,
                                             .indicator_extent = 31.5f};
    assert(cui_bridge_radio_set_paint_v1(app, choices[3], CUI_BRIDGE_RADIO_PAINT_BASE, &paint) ==
           CUI_BRIDGE_OK);
    if (!trailing)
        viewport = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Preview");
    const cui_bridge_node footer = add(app, page, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_text(app, viewport, "Notification preview") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, viewport, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 30) == CUI_BRIDGE_OK);
    const cui_id switch_id = bridge_node(app, choices[1])->id;
    float wide_heights[4] = {0};
    const float widths[] = {760, in_row ? 560 : 242, 760};
    for (size_t frame = 0; frame < sizeof widths / sizeof widths[0]; ++frame) {
        if (frame == 1) {
            cui_focus(app->ui, switch_id);
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_SPACE, 0, 0) ==
                   CUI_BRIDGE_OK);
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_SPACE, 0, 0) ==
                   CUI_BRIDGE_OK);
        }
        step_width(app, widths[frame]);
        const cui_bridge_rect view = bounds(app, viewport), bottom = bounds(app, footer);
        float reserved = 0;
        for (size_t i = 0; i < 4; ++i) {
            const cui_bridge_rect control = bounds(app, choices[i]);
            if (frame == 0)
                wide_heights[i] = control.height;
            else if (frame == 1 && !in_row)
                assert(control.height > wide_heights[i]);
            else
                assert(fabsf(control.height - wide_heights[i]) < .01f);
            reserved += control.height;
        }
        if (section.slot != page.slot)
            reserved = bounds(app, section).height;
        const float gaps = section.slot == page.slot ? 40 : 16;
        assert(view.height > 0 &&
               fabsf(view.height + reserved + bottom.height + gaps - (app->height - 32)) < .01f);
        assert(fabsf(bottom.y + bottom.height - (app->height - 16)) < .01f);
        if (frame == 1) {
            assert(cui_focused(app->ui) == switch_id);
            cui_bridge_event_ex event;
            char payload[16];
            uint32_t needed;
            assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
                   CUI_BRIDGE_OK);
            assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == choices[1].slot &&
                   event.checked);
        }
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void form_reserves_editing_height(bool trailing) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 340,
                                        .height = 420};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node page = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Draft");
    cui_bridge_node viewport;
    if (trailing)
        viewport = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Preview");
    const cui_bridge_node form = add(app, page, CUI_BRIDGE_FORM, "Notes form");
    const cui_bridge_node field = add(app, form, CUI_BRIDGE_ITEM, "Message field");
    const cui_bridge_node row = add(app, field, CUI_BRIDGE_ROW, "Editing lane");
    const cui_bridge_node textarea = add(app, row, CUI_BRIDGE_TEXTAREA, "Message");
    (void)add(app, row, CUI_BRIDGE_BUTTON, "Save");
    if (!trailing)
        viewport = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Preview");
    const cui_bridge_node footer = add(app, page, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_gap(app, page, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 6) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, field, "Message") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, textarea, "Draft") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, viewport, "Published preview") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, form, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, row, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, viewport, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 30) == CUI_BRIDGE_OK);
    const cui_bridge_textarea_layout_v1 layout = {
        .struct_size = sizeof layout,
        .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
        .width = -1,
        .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
        .min_rows = 1,
        .max_rows = 6,
    };
    assert(cui_bridge_textarea_configure_layout_v1(app, textarea, &layout) == CUI_BRIDGE_OK);
    step_width(app, 340);
    const float original_viewport = bounds(app, viewport).height;
    const float original_form = bounds(app, form).height;
    const cui_id editor = bridge_node(app, textarea)->id;
    cui_focus(app->ui, editor);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_END, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, " with enough new text to fill multiple editing rows.") ==
           CUI_BRIDGE_OK);
    step_width(app, 260);
    assert(cui_focused(app->ui) == editor);
    assert(bounds(app, form).height > original_form);
    cui_bridge_event_ex notice;
    char text[96];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &notice, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(notice.node.slot == textarea.slot && notice.type == CUI_BRIDGE_EVENT_CHANGE &&
           !strcmp(text, "Draft with enough new text to fill multiple editing rows."));
    empty(app);
    const cui_bridge_rect card = bounds(app, form), contents = bounds(app, viewport);
    const cui_bridge_rect bottom = bounds(app, footer);
    assert(contents.height < original_viewport);
    assert(fabsf(contents.height + card.height - original_viewport - original_form) < .02f);
    assert(fabsf(bottom.y + bottom.height - (app->height - 16)) < .02f);
    if (trailing)
        assert(fabsf(card.y - (contents.y + contents.height + 8)) < .02f);
    cui_bridge_destroy(app);
}

static void group_box_reserves_workspace_height(bool trailing, float width, bool editor) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 620,
                                        .height = 460};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node page = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Review");
    cui_bridge_node viewport;
    if (trailing)
        viewport = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Preview");
    const bool in_row = trailing && width > 0;
    const cui_bridge_node shell = in_row ? add(app, page, CUI_BRIDGE_ROW, "Tool row") : page;
    if (in_row) {
        assert(cui_bridge_set_visual_size(app, shell, -1, 0) == CUI_BRIDGE_OK);
        (void)add(app, shell, CUI_BRIDGE_BUTTON, "?");
    }
    const cui_bridge_node group = add(app, shell, CUI_BRIDGE_GROUP_BOX, "Tools");
    const cui_bridge_node caption = add(app, group, CUI_BRIDGE_LABEL, "Details");
    const cui_bridge_node row = editor ? add(app, group, CUI_BRIDGE_ROW, "Actions") : group;
    const cui_bridge_node publish = add(app, row, CUI_BRIDGE_BUTTON, "Publish");
    cui_bridge_node note = {0};
    if (editor) {
        note = add(app, row, CUI_BRIDGE_TEXTAREA, "Notes");
        const cui_bridge_textarea_layout_v1 layout = {
            .struct_size = sizeof layout,
            .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
            .width = -1,
            .rows = 1,
            .min_rows = 1,
            .max_rows = 6,
            .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
        };
        assert(cui_bridge_set_visual_size(app, row, -1, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, row, 6) == CUI_BRIDGE_OK);
        assert(cui_bridge_textarea_configure_layout_v1(app, note, &layout) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, note, "Send these edits for review before publication.") ==
               CUI_BRIDGE_OK);
    }
    if (!trailing)
        viewport = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Preview");
    const cui_bridge_node footer = add(app, page, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_gap(app, page, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, group, "Publishing and access review") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, caption, "Share the final report with the workspace team.") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, group, width, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, viewport, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 30) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, viewport, "Report preview") == CUI_BRIDGE_OK);

    const cui_id action = bridge_node(app, publish)->id;
    const bool edit_on_resize = editor && !trailing;
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 20,
        .line_height = 28,
    };
    const float widths[] = {620, 242, 620, 242, 158};
    const size_t frames = width == 0 ? 5 : 4;
    float wide = 0, narrow = 0, wide_editor = 0;
    for (size_t i = 0; i < frames; ++i) {
        if (i == 1) {
            cui_focus(app->ui, action);
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
                   CUI_BRIDGE_OK);
        }
        if (i == 3) {
            assert(cui_bridge_set_text_defaults_v2(app, page, &type) == CUI_BRIDGE_OK);
            if (edit_on_resize) {
                cui_focus(app->ui, bridge_node(app, note)->id);
                assert(cui_bridge_queue_text(app, "Updated approval notes for tomorrow. ") ==
                       CUI_BRIDGE_OK);
            }
        }
        if (i == 4)
            assert(
                cui_bridge_set_text(app, caption, "WorkspacePublicationReviewAccess and report") ==
                CUI_BRIDGE_OK);
        app->height = i == 2 ? 360 : options.height;
        step_width(app, widths[i]);

        const cui_bridge_rect card = bounds(app, group);
        if (in_row) {
            const cui_bridge_rect section = bounds(app, shell);
            assert(section.y == card.y && section.height == card.height);
            assert(section.width == widths[i] - 32 && card.width == width);
        }
        const cui_bridge_rect content = bounds(app, viewport);
        const cui_bridge_rect bottom = bounds(app, footer);
        assert(fabsf(bottom.y + bottom.height - (app->height - 16)) < .01f);
        assert(card.width > 0 && content.height > 0);
        if (i == 4)
            assert(card.width > widths[i] - 32);
        else
            assert(card.width <= widths[i] - 32 || card.width == width);
        if (width < 0)
            assert(card.width == widths[i] - 32);
        if (trailing) {
            assert(fabsf(content.y + content.height + 8 - card.y) < .01f);
            assert(fabsf(card.y + card.height + 8 - bottom.y) < .01f);
        } else {
            assert(fabsf(card.y + card.height + 8 - content.y) < .01f);
            assert(fabsf(content.y + content.height + 8 - bottom.y) < .01f);
        }
        if (i == 0) {
            wide = card.height;
            if (editor)
                wide_editor = bounds(app, note).height;
        } else {
            assert(cui_focused(app->ui) ==
                   (i == 3 && edit_on_resize ? bridge_node(app, note)->id : action));
        }
        if (i == 1) {
            narrow = card.height;
            if (width <= 0)
                assert(narrow > wide);
            if (editor) {
                assert(bounds(app, note).height > wide_editor);
                assert(bounds(app, note).x + bounds(app, note).width ==
                       card.x + card.width - truncf(app->theme.padding));
            }
            cui_bridge_event event;
            assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_OK);
            assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == publish.slot);
        } else if (i == 2) {
            assert(card.height == wide);
        } else if (i == 3) {
            assert(card.height > narrow);
            if (edit_on_resize) {
                cui_bridge_event_ex event;
                char text[128];
                uint32_t required;
                assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &required) ==
                       CUI_BRIDGE_OK);
                assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == note.slot);
                assert(strstr(text, "Updated approval notes for tomorrow. "));
            }
        }
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void preview_row_reserves_workspace_height(cui_bridge_kind kind, bool previews_first) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 660,
                                        .height = 420};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node page = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Reports");
    cui_bridge_node previews, report;
    if (previews_first) {
        previews = add(app, page, CUI_BRIDGE_ROW, "Previews");
        report = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Full report");
    } else {
        report = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Full report");
        previews = add(app, page, CUI_BRIDGE_ROW, "Previews");
    }
    const cui_bridge_node draft = add(app, previews, CUI_BRIDGE_TEXT_VIEW, "Draft preview");
    const cui_bridge_node history = add(app, previews, kind, "History");
    if (kind == CUI_BRIDGE_DATA_TABLE) {
        const char *headers[] = {"Revision"};
        const char *cells[] = {"Initial revision"};
        const uint32_t keys[] = {101};
        assert(cui_bridge_data_table_set_keyed(app, history, headers, 1, cells, keys, 1) ==
               CUI_BRIDGE_OK);
        const cui_bridge_data_table_group_v1 group = {0, 1, "History"};
        assert(cui_bridge_data_table_configure_groups_v1(app, history, &group, 1, sizeof group) ==
               CUI_BRIDGE_OK);
        cui_bridge_node summary;
        assert(cui_bridge_data_table_footer_live_content_create_v1(app, history, 24, "Summary",
                                                                   &summary) == CUI_BRIDGE_OK);
    } else {
        const cui_bridge_kind item = kind == CUI_BRIDGE_MESSAGE_SCROLLER ? CUI_BRIDGE_MESSAGE
                                     : kind == CUI_BRIDGE_SCROLLABLE     ? CUI_BRIDGE_LABEL
                                                                         : CUI_BRIDGE_ITEM;
        const cui_bridge_node revision = add(app, history, item, "Initial revision");
        assert(cui_bridge_set_text(app, revision, "Initial revision") == CUI_BRIDGE_OK);
    }
    const cui_bridge_node footer = add(app, page, CUI_BRIDGE_ROW, "Actions");
    const cui_bridge_node publish = add(app, footer, CUI_BRIDGE_BUTTON, "Publish");
    const cui_bridge_container_layout_v1 padding = {.struct_size = sizeof padding,
                                                    .schema_version =
                                                        CUI_BRIDGE_CONTAINER_LAYOUT_V1,
                                                    .padding_left = 6,
                                                    .padding_right = 7,
                                                    .padding_top = 5,
                                                    .padding_bottom = 6};
    assert(cui_bridge_set_container_layout_v1(app, previews, &padding) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, previews, 10) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, page, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, previews, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, draft, -1, 125) == CUI_BRIDGE_OK);
    const float history_height = kind == CUI_BRIDGE_DATA_TABLE     ? 110
                                 : kind == CUI_BRIDGE_VIRTUAL_LIST ? 0
                                                                   : 160;
    assert(cui_bridge_set_visual_size(app, history, 160, history_height) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, report, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 32) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, draft, "The draft shows the summary in a separate view.") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, report, "The full report stays in the main reading pane.") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, publish, "Publish") == CUI_BRIDGE_OK);
    const float widths[] = {660, 380, 215, 660};
    const float heights[] = {420, 460, 350, 480};
    for (size_t i = 0; i < sizeof widths / sizeof *widths; ++i) {
        if (i == 1)
            assert(cui_bridge_set_visual_size(app, draft, -1, 180) == CUI_BRIDGE_OK);
        app->height = heights[i];
        step_width(app, widths[i]);
        const cui_bridge_rect row = bounds(app, previews), view = bounds(app, report);
        const cui_bridge_rect past = bounds(app, history), bottom = bounds(app, footer);
        assert(row.width == widths[i] - 32 && past.width == 160);
        assert(kind == CUI_BRIDGE_DATA_TABLE ? past.height > 160 : past.height == 160);
        const float draft_height = i == 2 ? 0 : i > 0 ? 180 : 125;
        assert(row.height == fmaxf(draft_height, past.height) + 11);
        assert(bottom.y == heights[i] - 16 - 32);
        assert(view.height == heights[i] - 32 - 16 - 32 - row.height);
        if (previews_first)
            assert(view.y == row.y + row.height + 8 && bottom.y == view.y + view.height + 8);
        else
            assert(row.y == view.y + view.height + 8 && bottom.y == row.y + row.height + 8);
        if (i == 2) {
            cui_rect hidden = cui_bounds(app->ui, bridge_node(app, draft)->id);
            assert(hidden.w == 0 && hidden.h == 0);
        } else {
            const cui_bridge_rect preview = bounds(app, draft);
            assert(preview.height == draft_height && preview.width == row.width - 183 &&
                   past.x == preview.x + preview.width + 10);
        }
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void status_bar_reserves_workspace_height(bool nested, bool wrapped, bool with_title) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 620,
                                        .height = 410};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root");
    const cui_bridge_node page = nested ? add(app, root, CUI_BRIDGE_COLUMN, "Workspace") : root;
    if (nested)
        assert(cui_bridge_set_visual_size(app, page, -1, -1) == CUI_BRIDGE_OK);
    cui_bridge_node title = {0}, header_group = {0}, subtitle = {0};
    if (with_title) {
        if (nested) {
            header_group = add(app, page, CUI_BRIDGE_COLUMN, "Window header");
            assert(cui_bridge_set_visual_size(app, header_group, -1, 0) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_gap(app, header_group, 4) == CUI_BRIDGE_OK);
        }
        const cui_bridge_node parent = nested ? header_group : page;
        title = add(app, parent, CUI_BRIDGE_TITLE_BAR, "Window title bar");
        const cui_bridge_node name = add(app, title, CUI_BRIDGE_ITEM, "Window title");
        assert(cui_bridge_set_text(app, name, "Release workspace") == CUI_BRIDGE_OK);
        if (nested) {
            subtitle = add(app, parent, CUI_BRIDGE_LABEL, "Release status");
            assert(cui_bridge_set_text(app, subtitle,
                                       "Review changes and publish when all checks pass.") ==
                   CUI_BRIDGE_OK);
        }
    }
    const cui_bridge_node viewport = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Report");
    const cui_bridge_node shell =
        wrapped ? add(app, page, CUI_BRIDGE_COLUMN, "Report footer") : page;
    cui_bridge_node caption = {0};
    if (wrapped) {
        const cui_bridge_container_layout_v1 padding = {
            .struct_size = sizeof padding,
            .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
            .padding_left = 7,
            .padding_right = 11,
            .padding_top = 5,
            .padding_bottom = 6,
        };
        caption = add(app, shell, CUI_BRIDGE_LABEL, "Footer caption");
        assert(cui_bridge_set_text(app, caption, "Activity and storage") == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, shell, -1, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_container_layout_v1(app, shell, &padding) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, shell, 4) == CUI_BRIDGE_OK);
    }
    const cui_bridge_node bar = add(app, shell, CUI_BRIDGE_STATUS_BAR, "Report status");
    const cui_bridge_node left = add(app, bar, CUI_BRIDGE_ITEM, "Branch");
    const cui_bridge_node center = add(app, bar, CUI_BRIDGE_ITEM, "Sync");
    const cui_bridge_node right = add(app, bar, CUI_BRIDGE_ITEM, "Position");
    const cui_bridge_node mode = add(app, bar, CUI_BRIDGE_ITEM, "Mode");
    assert(cui_bridge_set_text(app, viewport, "Current report") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, viewport, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, page, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_step_status(app, center, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_step_status(app, right, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_step_status(app, mode, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, left, "main") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, center, "Syncing pending workspace changes") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, right, "Ln 42") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, mode, "Ready") == CUI_BRIDGE_OK);
    const cui_id viewport_id = bridge_node(app, viewport)->id;
    float wide_height = 0;
    const float widths[] = {620, 254, 620, 314, 620, 314};
    for (size_t i = 0; i < sizeof widths / sizeof *widths; ++i) {
        if (i == 1)
            assert(cui_bridge_set_text(app, center, "SyncingWorkspaceChangesWithoutNetwork") ==
                   CUI_BRIDGE_OK);
        if (i == 2) {
            assert(cui_bridge_set_text(app, center, "Syncing pending workspace changes") ==
                   CUI_BRIDGE_OK);
            const cui_bridge_text_defaults_v2 type = {
                .struct_size = sizeof type,
                .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
                .font_size = 20,
                .line_height = 28,
            };
            assert(cui_bridge_set_text_defaults_v2(app, root, &type) == CUI_BRIDGE_OK);
        }
        if (i == 5) {
            assert(cui_bridge_set_text(app, left, "review\nrequested") == CUI_BRIDGE_OK);
            assert(cui_bridge_set_text(app, center, "") == CUI_BRIDGE_OK);
        }
        const float narrow_height = with_title && nested ? 378 : 310;
        app->height = i == 3 ? narrow_height : 410;
        step_width(app, widths[i]);
        const cui_bridge_rect footer = bounds(app, bar), content = bounds(app, viewport);
        const cui_bridge_rect area = wrapped ? bounds(app, shell) : footer;
        if (with_title) {
            const cui_bridge_rect header = bounds(app, title);
            assert(header.y == 16 && header.height == 34);
            assert(header.x == 16 && header.width == widths[i] - 32);
            const cui_bridge_rect group = nested ? bounds(app, header_group) : header;
            assert(content.y == group.y + group.height + 8);
            if (nested) {
                const cui_bridge_rect caption = bounds(app, subtitle);
                assert(caption.y == header.y + header.height + 4);
                assert(caption.y + caption.height == group.y + group.height);
                if (i == 3)
                    assert(caption.height > 28);
            }
        }
        assert(fabsf(area.y + area.height - (app->height - 16)) < .01f);
        assert(fabsf(content.y + content.height + 8 - area.y) < .01f);
        assert(area.x == 16 && area.width == widths[i] - 32 && content.height > 0);
        if (wrapped) {
            const cui_bridge_rect heading = bounds(app, caption);
            assert(heading.y == area.y + 5 && footer.y == heading.y + heading.height + 4);
            assert(footer.x == area.x + 7 && footer.width == area.width - 18);
            assert(fabsf(footer.y + footer.height + 6 - area.y - area.height) < .01f);
        }
        const cui_bridge_rect a = bounds(app, left);
        const cui_bridge_rect c = bounds(app, right), d = bounds(app, mode);
        assert(a.x >= footer.x && c.x + c.width <= d.x + .01f);
        assert(d.x + d.width <= footer.x + footer.width);
        if (i < 5) {
            const cui_bridge_rect b = bounds(app, center);
            assert(a.x + a.width <= b.x + .01f && b.x + b.width <= c.x + .01f);
            if (i == 3)
                assert(b.height > 28);
        } else {
            cui_bridge_rect omitted;
            assert(cui_bridge_node_bounds(app, center, &omitted) == CUI_BRIDGE_INVALID_STATE);
            assert(a.height >= 56 && a.x + a.width <= c.x + .01f);
        }
        if (i == 0 || i == 2) {
            wide_height = footer.height;
        } else if (i == 4) {
            assert(footer.height == wide_height);
        } else {
            assert(footer.height > wide_height);
        }
        if (i == 2)
            cui_focus(app->ui, viewport_id);
        if (i >= 3)
            assert(cui_focused(app->ui) == viewport_id);
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void toolbar_reserves_workspace_height(bool after_viewport) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 580,
                                        .height = 410};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node page = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Reports");
    cui_bridge_node viewport;
    if (after_viewport)
        viewport = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Report details");
    const cui_bridge_node toolbar = add(app, page, CUI_BRIDGE_TOOLBAR, "Report tools");
    if (!after_viewport)
        viewport = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Report details");
    const cui_bridge_node caption = add(app, toolbar, CUI_BRIDGE_ITEM, "Stage");
    const cui_bridge_node actions = add(app, toolbar, CUI_BRIDGE_ITEM, "Actions");
    const cui_bridge_node save = add(app, actions, CUI_BRIDGE_BUTTON, "Save");
    const cui_bridge_node filter = add(app, actions, CUI_BRIDGE_INPUT, "Filter");
    const cui_bridge_node footer = add(app, page, CUI_BRIDGE_ROW, "Status");
    assert(cui_bridge_set_text(app, caption, "Draft") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, save, "Save report") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, viewport, "Current report") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, page, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, viewport, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 30) == CUI_BRIDGE_OK);
    cui_bridge_input_layout_v1 field_layout = {.struct_size = sizeof field_layout,
                                               .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1,
                                               .width = 120};
    assert(cui_bridge_input_configure_layout_v1(app, filter, &field_layout) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const float original_height = bounds(app, toolbar).height;
    assert(original_height > 0 && bounds(app, footer).y == options.height - 46);
    empty(app);

    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 21,
        .line_height = 38,
    };
    const cui_id save_id = bridge_node(app, save)->id;
    const cui_id filter_id = bridge_node(app, filter)->id;
    assert(cui_bridge_set_text_defaults_v2(app, page, &type) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, toolbar, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, caption, "Ready\nfor review") == CUI_BRIDGE_OK);
    cui_focus(app->ui, save_id);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    cui_id tall_frame = 0;
    for (unsigned i = 0; i < 3; ++i) {
        if (i == 1) {
            assert(cui_bridge_set_text(app, caption, "") == CUI_BRIDGE_OK);
            field_layout.height = 96;
            assert(cui_bridge_input_configure_layout_v1(app, filter, &field_layout) ==
                   CUI_BRIDGE_OK);
            cui_focus(app->ui, filter_id);
            assert(cui_bridge_queue_text(app, "Draft") == CUI_BRIDGE_OK);
        }
        if (i == 2) {
            field_layout.height = 0;
            assert(cui_bridge_input_configure_layout_v1(app, filter, &field_layout) ==
                   CUI_BRIDGE_OK);
            const cui_bridge_kind kind =
                after_viewport ? CUI_BRIDGE_CLIPBOARD : CUI_BRIDGE_NUMBER_INPUT;
            const cui_bridge_node extra = add(app, actions, kind, "Publish setup");
            assert(cui_bridge_set_design_size(app, extra, CUI_BRIDGE_SIZE_6XL) == CUI_BRIDGE_OK);
            const cui_id id = bridge_node(app, extra)->id;
            tall_frame = after_viewport ? id : cui_numeric_part_id(id, 0);
            if (after_viewport)
                assert(cui_bridge_clipboard_set_value_v1(app, extra, "Report draft") ==
                       CUI_BRIDGE_OK);
            else
                assert(cui_bridge_set_visual_size(app, extra, 146, 0) == CUI_BRIDGE_OK);
        }
        app->height = 366 - 34 * i;
        step_width(app, i == 2 ? 490 : 400 - 52 * i);
        const cui_bridge_rect tools = bounds(app, toolbar);
        const cui_bridge_rect pane = bounds(app, viewport);
        const cui_bridge_rect bottom = bounds(app, footer);
        if (i == 2) {
            const float tallest = cui_bounds(app->ui, tall_frame).h;
            assert(tallest > 2 * type.line_height && tools.height > tallest);
        } else
            assert(tools.height >= (i ? field_layout.height : 2 * type.line_height));
        assert(tools.height > original_height && pane.height > 0);
        const cui_bridge_rect first = after_viewport ? pane : tools;
        const cui_bridge_rect second = after_viewport ? tools : pane;
        assert(first.y == 16 && second.y == first.y + first.height + 8);
        assert(bottom.y == second.y + second.height + 8 && bottom.y == app->height - 46);
        assert(cui_focused(app->ui) == (i ? filter_id : save_id));
        if (i == 2) {
            empty(app);
            continue;
        }
        cui_bridge_event_ex event;
        char text[64];
        uint32_t needed;
        assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
        if (i == 1)
            assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == filter.slot &&
                   strcmp(text, "Draft") == 0);
        else
            assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == save.slot);
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void action_row_reserves_workspace_height(bool nested, bool stacked, bool fitting) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 640,
                                        .height = 420};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node page = nested ? add(app, root, CUI_BRIDGE_COLUMN, "Reports") : root;
    if (nested)
        assert(cui_bridge_set_visual_size(app, page, -1, -1) == CUI_BRIDGE_OK);
    const cui_bridge_node reading = stacked ? add(app, page, CUI_BRIDGE_COLUMN, "Reading") : page;
    cui_bridge_node viewport;
    if (nested)
        viewport = add(app, reading, CUI_BRIDGE_TEXT_VIEW, "Report");
    const cui_bridge_node row = add(app, page, CUI_BRIDGE_ROW, "Report actions");
    if (!nested)
        viewport = add(app, reading, CUI_BRIDGE_TEXT_VIEW, "Report");
    const cui_bridge_node label = add(app, row, CUI_BRIDGE_LABEL, "Current report");
    const cui_bridge_node group = add(app, row, CUI_BRIDGE_BUTTON_GROUP, "Actions");
    const cui_bridge_node save = add(app, group, CUI_BRIDGE_BUTTON, "Save");
    const cui_bridge_node share = add(app, group, CUI_BRIDGE_BUTTON, "Share");
    const cui_bridge_node filter = add(app, row, CUI_BRIDGE_INPUT, "Filter");
    const cui_bridge_node footer = add(app, page, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_text(app, label,
                               "Workspace access changes need review from the whole team") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, save, "Save") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, share, "Share") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, viewport, "## Report contents") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, page, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 10) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, viewport, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, row, stacked ? 720 : -1, 0) == CUI_BRIDGE_OK);
    if (stacked) {
        assert(nested);
        assert(cui_bridge_set_visual_size(app, reading, -1, -1) == CUI_BRIDGE_OK);
        const cui_bridge_responsive_pane_v1 pane = {.pane = row, .minimum = 720, .grow = 1};
        assert(cui_bridge_set_responsive_panes_v1(app, page, &pane, 1) == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_set_visual_size(app, footer, -1, 26) == CUI_BRIDGE_OK);
    const cui_bridge_container_layout_v1 padding = {
        .struct_size = sizeof padding,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .align_y = CUI_BRIDGE_CONTAINER_ALIGN_CENTER_V1,
        .padding_left = 5,
        .padding_right = 7,
        .padding_top = 4.75f,
        .padding_bottom = 6.5f,
    };
    assert(cui_bridge_set_container_layout_v1(app, row, &padding) == CUI_BRIDGE_OK);
    const cui_bridge_button_group_shell_v1 shell = {
        .struct_size = sizeof shell,
        .schema_version = 1,
        .padding = 3.5f,
    };
    assert(cui_bridge_button_group_set_shell_v1(app, group, &shell) == CUI_BRIDGE_OK);
    const cui_bridge_input_layout_v1 field = {
        .struct_size = sizeof field,
        .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1,
        .width = 95,
    };
    assert(cui_bridge_input_configure_layout_v1(app, filter, &field) == CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 17,
        .line_height = 29,
    };
    assert(cui_bridge_set_text_defaults_v2(app, row, &type) == CUI_BRIDGE_OK);
    cui_bridge_label_layout_v1 label_layout = {
        .struct_size = sizeof label_layout,
        .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
        .alignment = CUI_BRIDGE_LABEL_ALIGN_START_V1,
        .width = fitting ? 0 : -1,
    };
    const cui_id save_id = bridge_node(app, save)->id;
    const cui_id filter_id = bridge_node(app, filter)->id;
    float original_height = 0;
    for (unsigned i = 0; i < 4; ++i) {
        if (i == 1) {
            cui_focus(app->ui, save_id);
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
                   CUI_BRIDGE_OK);
        } else if (i == 2) {
            label_layout.width = -1;
            label_layout.flags = CUI_BRIDGE_LABEL_ELLIPSIS_V1;
            assert(cui_bridge_button_group_configure_v1(
                       app, group, CUI_BRIDGE_BUTTON_GROUP_VERTICAL_V1, 0) == CUI_BRIDGE_OK);
            cui_focus(app->ui, filter_id);
            assert(cui_bridge_queue_text(app, "Review") == CUI_BRIDGE_OK);
        } else if (i == 3) {
            if (!stacked)
                assert(cui_bridge_set_visual_size(app, row, 0, 0) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_text(app, label, "Reviewed") == CUI_BRIDGE_OK);
        }
        assert(cui_bridge_label_configure_layout_v1(app, label, i == 3 ? NULL : &label_layout) ==
               CUI_BRIDGE_OK);
        app->height = options.height - 15 * i;
        step_width(app, i == 0 || i == 3 ? options.width : 350);
        const cui_bridge_rect tools = bounds(app, row), content = bounds(app, viewport);
        const cui_bridge_rect title = bounds(app, label), actions = bounds(app, group);
        const cui_bridge_rect search = bounds(app, filter), bottom = bounds(app, footer);
        assert(title.height > 0 && actions.height > 0 && search.height > 0);
        assert(fabsf(tools.height -
                     (fmaxf(title.height, fmaxf(actions.height, search.height)) + 10)) < .02f);
        const cui_bridge_rect first = nested ? content : tools, second = nested ? tools : content;
        assert(first.y == 16 && fabsf(second.y - first.y - first.height - 8) < .02f);
        assert(fabsf(bottom.y - second.y - second.height - 8) < .02f);
        assert(bottom.y == app->height - 42 && content.height > 0);
        assert(title.x + title.width <= actions.x && actions.x + actions.width <= search.x);
        if (i == 0)
            original_height = title.height;
        if (i == 1) {
            assert(title.height > original_height);
            if (fitting) {
                assert(fabsf(title.x + title.width + 10 - actions.x) < .02f);
                assert(fabsf(search.x + search.width + 7 - tools.x - tools.width) < .02f);
            }
        }
        if (i == 2) {
            assert(title.height == type.line_height);
            assert(actions.height == bounds(app, save).height + bounds(app, share).height + 6);
        }
        if (i == 1 || i == 2) {
            cui_bridge_event_ex event;
            char value[24];
            uint32_t needed;
            assert(cui_bridge_poll_event_ex(app, &event, value, sizeof value, &needed) ==
                   CUI_BRIDGE_OK);
            if (i == 1)
                assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == save.slot &&
                       cui_focused(app->ui) == save_id);
            else
                assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == filter.slot &&
                       !strcmp(value, "Review") && cui_focused(app->ui) == filter_id);
        }
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void fitting_labels_share_space_beside_actions(cui_bridge_kind status_kind) {
    const bool configured = status_kind == CUI_BRIDGE_LABEL;
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 1440,
                                        .height = 420};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node header = add(app, root, CUI_BRIDGE_ROW, "Release summary");
    const cui_bridge_node badge = add(app, header, status_kind, "Status");
    const cui_bridge_node title = add(app, header, CUI_BRIDGE_LABEL, "Release");
    const cui_bridge_node note = add(app, header, CUI_BRIDGE_LABEL, "Milestone");
    const cui_bridge_node save = add(app, header, CUI_BRIDGE_BUTTON, "Save");
    const cui_bridge_node viewport = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Details");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_text(app, badge, "New") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, title, "Review the current release and settings") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, note, "The workspace will be ready for everyone next week") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, save, "Save") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, viewport, "# Release notes") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, header, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, viewport, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 24) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, header, 10) == CUI_BRIDGE_OK);
    const cui_bridge_container_layout_v1 padding = {
        .struct_size = sizeof padding,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_left = 6,
        .padding_right = 7,
        .padding_top = 4,
        .padding_bottom = 5,
    };
    assert(cui_bridge_set_container_layout_v1(app, header, &padding) == CUI_BRIDGE_OK);
    const cui_bridge_label_layout_v1 label = {.struct_size = sizeof label,
                                              .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1};
    if (configured) {
        assert(cui_bridge_label_configure_layout_v1(app, badge, &label) == CUI_BRIDGE_OK);
        assert(cui_bridge_label_configure_layout_v1(app, title, &label) == CUI_BRIDGE_OK);
        assert(cui_bridge_label_configure_layout_v1(app, note, &label) == CUI_BRIDGE_OK);
    }
    const cui_bridge_text_defaults_v2 typography = {
        .struct_size = sizeof typography,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 16,
        .line_height = 26,
    };
    assert(cui_bridge_set_text_defaults_v2(app, header, &typography) == CUI_BRIDGE_OK);

    step_width(app, options.width);
    const cui_bridge_rect wide_header = bounds(app, header);
    const cui_bridge_rect wide_badge = bounds(app, badge);
    const float wide_action_width = bounds(app, save).width;
    const cui_bridge_rect wide_title = bounds(app, title), wide_note = bounds(app, note);
    assert(wide_title.height == typography.line_height &&
           wide_note.height == typography.line_height);
    const float shrink = 32;
    const float medium_width = 32 + 6 + 7 + 3 * 10 + wide_badge.width + wide_title.width +
                               wide_note.width + wide_action_width - shrink;
    assert(wide_note.width - wide_title.width > shrink);
    step_width(app, medium_width);
    assert(fabsf(bounds(app, title).width - wide_title.width) < .02f);
    assert(fabsf(bounds(app, note).width - wide_note.width + shrink) < .02f);
    assert(bounds(app, footer).y == options.height - 16 - 24);

    const cui_id action = bridge_node(app, save)->id;
    cui_focus(app->ui, action);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);

    const float word_minimum =
        bridge_measure(NULL, cui_string("workspace"), typography.font_size).width;
    const float narrow_width = configured ? 330
                                          : 32 + 6 + 7 + 3 * 10 + wide_badge.width +
                                                wide_action_width + 2 * word_minimum - 4;
    step_width(app, narrow_width);
    const cui_bridge_rect narrow = bounds(app, header), contents = bounds(app, viewport);
    const cui_bridge_rect badge_box = bounds(app, badge), action_box = bounds(app, save);
    const cui_bridge_rect title_box = bounds(app, title), note_box = bounds(app, note);
    const cui_bridge_rect bottom = bounds(app, footer);
    assert(narrow.height > wide_header.height && narrow.width < wide_header.width);
    assert(bottom.y == options.height - 16 - 24);
    assert(fabsf(contents.y - narrow.y - narrow.height - 8) < .02f);
    assert(fabsf(bottom.y - contents.y - contents.height - 8) < .02f);
    assert(fabsf(badge_box.width - wide_badge.width) < .02f);
    assert(fabsf(action_box.width - wide_action_width) < .02f);
    const float labels_width = narrow.width - 6 - 7 - 3 * 10 - badge_box.width - action_box.width;
    const float note_width = configured ? labels_width / 2 : word_minimum;
    assert(fabsf(note_box.width - note_width) < .02f);
    assert(fabsf(title_box.width - (labels_width - note_width)) < .02f);
    assert(fabsf(action_box.x + action_box.width + 7 - narrow.x - narrow.width) < .02f);
    assert(title_box.height > wide_title.height && note_box.height > wide_note.height);
    assert(fabsf(narrow.height - fmaxf(title_box.height, note_box.height) - 9) < .02f);
    assert(cui_focused(app->ui) == action);
    cui_bridge_event_ex event;
    char payload[32];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == save.slot);
    empty(app);

    cui_bridge_text_defaults_v2 taller_type = typography;
    taller_type.line_height = 34;
    assert(cui_bridge_set_text_defaults_v2(app, header, &taller_type) == CUI_BRIDGE_OK);
    step_width(app, narrow_width);
    const cui_bridge_rect styled = bounds(app, header), fitted = bounds(app, viewport);
    assert(styled.height > narrow.height && fitted.height < contents.height);
    assert(fabsf(fitted.y - styled.y - styled.height - 8) < .02f);
    assert(bounds(app, footer).y == bottom.y);
    assert(cui_focused(app->ui) == action);
    empty(app);

    assert(cui_bridge_set_text_defaults_v2(app, header, &typography) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(bounds(app, header).height == wide_header.height);
    assert(bounds(app, title).width == wide_title.width &&
           bounds(app, note).width == wide_note.width);
    assert(cui_focused(app->ui) == action);
    empty(app);
    cui_bridge_destroy(app);
}

static void fitting_title_column_reserves_workspace_height(bool configured) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 780,
                                        .height = 410};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node page = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node header = add(app, page, CUI_BRIDGE_ROW, "Report header");
    const cui_bridge_node copy = add(app, header, CUI_BRIDGE_COLUMN, "Report summary");
    const cui_bridge_node title = add(app, copy, CUI_BRIDGE_LABEL, "Title");
    const cui_bridge_node summary = add(app, copy, CUI_BRIDGE_LABEL, "Subtitle");
    const cui_bridge_node flag = add(app, header, CUI_BRIDGE_LABEL, "Status");
    const cui_bridge_node publish = add(app, header, CUI_BRIDGE_BUTTON, "Publish");
    const cui_bridge_node document = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Document");
    const cui_bridge_node footer = add(app, page, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_text(app, title, "Review your quarterly statement") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, summary, "You can publish the current report to your team") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, flag, "Draft") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, publish, "Publish report") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document, "## Quarterly statement") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, header, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 22) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, page, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, header, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, copy, 4) == CUI_BRIDGE_OK);
    const cui_bridge_container_layout_v1 insets = {
        .struct_size = sizeof insets,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_left = 5,
        .padding_right = 7,
        .padding_top = 6,
        .padding_bottom = 3,
    };
    assert(cui_bridge_set_container_layout_v1(app, copy, &insets) == CUI_BRIDGE_OK);
    const cui_bridge_label_layout_v1 paragraph = {
        .struct_size = sizeof paragraph,
        .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
    };
    assert(cui_bridge_label_configure_layout_v1(app, flag, &paragraph) == CUI_BRIDGE_OK);
    if (configured) {
        assert(cui_bridge_label_configure_layout_v1(app, title, &paragraph) == CUI_BRIDGE_OK);
        assert(cui_bridge_label_configure_layout_v1(app, summary, &paragraph) == CUI_BRIDGE_OK);
    }
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 16,
        .line_height = 26,
    };
    assert(cui_bridge_set_text_defaults_v2(app, copy, &type) == CUI_BRIDGE_OK);

    step_width(app, options.width);
    const cui_bridge_rect wide_copy = bounds(app, copy), wide_doc = bounds(app, document);
    const cui_bridge_rect wide_flag = bounds(app, flag), wide_action = bounds(app, publish);
    const cui_bridge_rect wide_title = bounds(app, title), wide_summary = bounds(app, summary);
    const cui_bridge_rect end = bounds(app, footer);
    assert(wide_copy.width < bounds(app, header).width - wide_flag.width - wide_action.width - 24);
    assert(wide_title.height == type.line_height && wide_summary.height == type.line_height);
    assert(wide_copy.height == 2 * type.line_height + 13);

    const cui_id publish_id = bridge_node(app, publish)->id;
    cui_focus(app->ui, publish_id);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, 385);
    const cui_bridge_rect row = bounds(app, header), text = bounds(app, copy);
    const cui_bridge_rect heading = bounds(app, title), subtitle = bounds(app, summary);
    const cui_bridge_rect badge = bounds(app, flag), action = bounds(app, publish);
    const cui_bridge_rect view = bounds(app, document);
    assert(text.width < wide_copy.width && text.height > wide_copy.height);
    assert(heading.height > wide_title.height && subtitle.height > wide_summary.height);
    assert(fabsf(text.height - heading.height - subtitle.height - 13) < .02f);
    assert(fabsf(text.width - (row.width - wide_flag.width - wide_action.width - 24)) < .02f);
    assert(fabsf(badge.width - wide_flag.width) < .02f);
    assert(fabsf(action.width - wide_action.width) < .02f);
    assert(fabsf(action.x + action.width - row.x - row.width) < .02f);
    assert(fabsf(view.y - row.y - text.height - 8) < .02f && view.height < wide_doc.height);
    assert(fabsf(end.y - view.y - view.height - 8) < .02f && bounds(app, footer).y == end.y);
    assert(cui_focused(app->ui) == publish_id);
    cui_bridge_event_ex event;
    char payload[32];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == publish.slot);
    empty(app);

    cui_bridge_text_defaults_v2 taller = type;
    taller.line_height += 8;
    assert(cui_bridge_set_text_defaults_v2(app, copy, &taller) == CUI_BRIDGE_OK);
    step_width(app, 385);
    const cui_bridge_rect taller_text = bounds(app, copy), smaller_view = bounds(app, document);
    assert(taller_text.height > text.height && taller_text.width == text.width);
    assert(smaller_view.height < view.height && bounds(app, footer).y == end.y);
    assert(fabsf(smaller_view.y - bounds(app, header).y - taller_text.height - 8) < .02f);
    assert(cui_focused(app->ui) == publish_id);
    empty(app);

    assert(cui_bridge_set_text_defaults_v2(app, copy, &type) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(bounds(app, copy).width == wide_copy.width &&
           bounds(app, copy).height == wide_copy.height);
    assert(bounds(app, document).height == wide_doc.height && bounds(app, footer).y == end.y);
    assert(cui_focused(app->ui) == publish_id);
    empty(app);
    cui_bridge_destroy(app);
}

static void fitting_title_reserves_popup_control_widths(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 1360,
                                        .height = 420};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node row = add(app, root, CUI_BRIDGE_ROW, "Export options");
    const cui_bridge_node title = add(app, row, CUI_BRIDGE_LABEL, "Title");
    const cui_bridge_node format = add(app, row, CUI_BRIDGE_SELECT, "Format");
    const cui_bridge_node pdf = add(app, format, CUI_BRIDGE_ITEM, "PDF");
    const cui_bridge_node review = add(app, row, CUI_BRIDGE_COMBOBOX, "Reviewer");
    const cui_bridge_node menu = add(app, row, CUI_BRIDGE_MENU, "Actions");
    const cui_bridge_node export = add(app, row, CUI_BRIDGE_DROPDOWN_BUTTON, "Export");
    const cui_bridge_node document = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Report");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Footer");
    const cui_bridge_label_layout_v1 layout = {
        .struct_size = sizeof layout,
        .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
        .alignment = CUI_BRIDGE_LABEL_ALIGN_START_V1,
    };
    cui_bridge_text_defaults_v2 typography = {
        .struct_size = sizeof typography,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 18,
        .line_height = 24,
    };
    assert(cui_bridge_set_text(
               app, title, "Review account permissions before exporting the workspace report") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, format, "Format") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, pdf, "PDF") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, menu, "Actions") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, export, "Export") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document, "## Report") == CUI_BRIDGE_OK);
    assert(cui_bridge_label_configure_layout_v1(app, title, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 10) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, row, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, review, 128, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 26) == CUI_BRIDGE_OK);

    const float widths[] = {options.width, 800, 860, options.width};
    for (unsigned pass = 0; pass < sizeof widths / sizeof *widths; ++pass) {
        if (pass == 1) {
            assert(cui_bridge_set_selected(app, format, pdf) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_text(app, pdf, "Portable document") == CUI_BRIDGE_OK);
            typography.font_size = 20;
            typography.line_height = 30;
        }
        if (pass == 2) {
            const cui_bridge_rect trigger = bounds(app, format);
            const float x = trigger.x + trigger.width / 2, y = trigger.y + trigger.height / 2;
            assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
            assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
        }
        if (pass == 3)
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 0) ==
                   CUI_BRIDGE_OK);
        assert(cui_bridge_set_text_defaults_v2(app, row, &typography) == CUI_BRIDGE_OK);
        step_width(app, widths[pass]);
        const cui_bridge_rect heading = bounds(app, title), header = bounds(app, row);
        const cui_bridge_rect choice = bounds(app, format), query = bounds(app, review);
        const cui_bridge_rect actions = bounds(app, menu), split = bounds(app, export);
        const cui_bridge_rect body = bounds(app, document), bottom = bounds(app, footer);
        assert(fabsf(choice.x - (heading.x + heading.width + 10)) < .02f);
        assert(fabsf(query.x - (choice.x + choice.width + 10)) < .02f);
        assert(fabsf(actions.x - (query.x + query.width + 10)) < .02f);
        assert(fabsf(split.x - (actions.x + actions.width + 10)) < .02f);
        if (pass == 1 || pass == 2) {
            assert(fabsf(header.x + header.width - (split.x + split.width)) < .02f);
            assert(heading.height > typography.line_height);
        } else {
            assert(heading.height == typography.line_height);
            assert(split.x + split.width < header.x + header.width);
        }
        const float controls =
            fmaxf(fmaxf(choice.height, query.height), fmaxf(actions.height, split.height));
        assert(fabsf(header.height - fmaxf(heading.height, controls)) < .02f);
        assert(fabsf(body.y - (header.y + header.height + 8)) < .02f);
        assert(body.height > 0 && fabsf(bottom.y - (body.y + body.height + 8)) < .02f);
        if (fabsf(bottom.y - (app->height - 42)) >= .02f)
            fprintf(stderr, "Export header frame %u: header %.2f, body %.2f, footer y %.2f\n", pass,
                    header.height, body.height, bottom.y);
        assert(fabsf(bottom.y - (app->height - 42)) < .02f);
        assert(bridge_node(app, format)->choice_popup.overlay.open == (pass == 2));
        if (pass == 3)
            assert(cui_focused(app->ui) == bridge_node(app, format)->id);
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void fitting_title_reserves_grouped_editor_width(cui_bridge_kind kind) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 920,
                                        .height = 420};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node row = add(app, root, CUI_BRIDGE_ROW, "Filters");
    const cui_bridge_node label = add(app, row, CUI_BRIDGE_LABEL, "Review");
    const cui_bridge_node editor = add(app, row, kind, "Filter");
    const cui_bridge_node content = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Report");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Footer");

    const bool numeric = kind == CUI_BRIDGE_NUMBER_INPUT;
    const cui_id id = bridge_node(app, editor)->id;
    const cui_id frame = numeric ? cui_numeric_part_id(id, 0) : id;
    const cui_id field = numeric ? id : bridge_input_group_field_id(id);
    if (numeric)
        assert(cui_bridge_set_value(app, editor, 12) == CUI_BRIDGE_OK);
    else {
        const cui_bridge_node action = add(app, editor, CUI_BRIDGE_ITEM, "Apply");
        assert(cui_bridge_set_text(app, action, "Apply") == CUI_BRIDGE_OK);
        assert(cui_bridge_set_step_status(app, action, CUI_INPUT_GROUP_BLOCK_END) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, editor, 184, 0) == CUI_BRIDGE_OK);
    }

    assert(cui_bridge_set_text(app, label,
                               "Review workspace changes before publishing the quarterly report") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, content, "## Report") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 10) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, row, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, content, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 24) == CUI_BRIDGE_OK);
    const cui_bridge_label_layout_v1 layout = {.struct_size = sizeof layout,
                                               .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
                                               .alignment = CUI_BRIDGE_LABEL_ALIGN_START_V1};
    assert(cui_bridge_label_configure_layout_v1(app, label, &layout) == CUI_BRIDGE_OK);

    step_width(app, options.width);
    const cui_bridge_rect wide_title = bounds(app, label);
    const cui_rect wide_editor = cui_bounds(app->ui, frame);
    assert(wide_title.height > 0 && wide_editor.w > 0);
    assert(wide_title.x + wide_title.width + 10 < options.width - 16 - wide_editor.w);
    cui_focus(app->ui, field);

    step_width(app, 388);
    const cui_bridge_rect tools = bounds(app, row), title = bounds(app, label);
    const cui_rect narrow_editor = cui_bounds(app->ui, frame);
    const cui_bridge_rect document = bounds(app, content), bottom = bounds(app, footer);
    assert(title.height > wide_title.height && narrow_editor.w == wide_editor.w);
    assert(fabsf(title.x + title.width + 10 - narrow_editor.x) < .02f);
    assert(fabsf(narrow_editor.x + narrow_editor.w - tools.x - tools.width) < .02f);
    assert(fabsf(tools.height - fmaxf(title.height, narrow_editor.h)) < .02f);
    assert(document.y == tools.y + tools.height + 8 && document.height > 0);
    assert(bottom.y == document.y + document.height + 8 && bottom.y == options.height - 40);
    assert(cui_focused(app->ui) == field);
    empty(app);

    step_width(app, options.width);
    assert(bounds(app, label).height == wide_title.height);
    assert(cui_bounds(app->ui, frame).w == wide_editor.w && cui_focused(app->ui) == field);
    empty(app);
    cui_bridge_destroy(app);
}

static void stacked_header_reserves_workspace_height(bool row, bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 640,
                                        .height = 420};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    cui_bridge_node main = root;
    if (nested) {
        const cui_bridge_node shell = add(app, root, CUI_BRIDGE_ROW, "Workspace shell");
        const cui_bridge_node sidebar = add(app, shell, CUI_BRIDGE_COLUMN, "Sidebar");
        const cui_bridge_node account = add(app, sidebar, CUI_BRIDGE_LABEL, "Account");
        main = add(app, shell, CUI_BRIDGE_COLUMN, "Reports");
        assert(cui_bridge_set_visual_size(app, shell, -1, -1) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, sidebar, 180, -1) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, main, -1, -1) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, shell, 12) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, account, "Account") == CUI_BRIDGE_OK);
    }
    const cui_bridge_node header =
        add(app, main, row ? CUI_BRIDGE_ROW : CUI_BRIDGE_COLUMN, "Responsive header");
    const cui_bridge_node title_pane = add(app, header, CUI_BRIDGE_COLUMN, "Heading pane");
    const cui_bridge_node title = add(app, title_pane, CUI_BRIDGE_LABEL, "Title");
    const cui_bridge_node tools = add(app, header, CUI_BRIDGE_ROW, "Report actions");
    const cui_bridge_node save = add(app, tools, CUI_BRIDGE_BUTTON, "Save");
    const cui_bridge_node document = add(app, main, CUI_BRIDGE_TEXT_VIEW, "Current document");
    const cui_bridge_node footer = add(app, main, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_text(app, title, "Quarterly report for all workspace members") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, save, "Save report") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document, "## Budget overview") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, main, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, header, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, header, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 26) == CUI_BRIDGE_OK);
    const cui_bridge_responsive_pane_v2 panes[] = {
        {.pane = title_pane, .minimum = 260, .grow = 1},
        {.pane = tools, .minimum = 142, .flags = CUI_BRIDGE_RESPONSIVE_FIT_CONTENT_V2},
    };
    assert(cui_bridge_set_responsive_panes_v2(app, header, panes, 2) == CUI_BRIDGE_OK);
    const cui_bridge_label_layout_v2 label = {.struct_size = sizeof label,
                                              .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V2,
                                              .alignment = CUI_BRIDGE_LABEL_ALIGN_START_V1,
                                              .width = -1,
                                              .max_lines = 2};
    assert(cui_bridge_label_configure_layout_v2(app, title, &label) == CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .line_height = 22,
    };
    assert(cui_bridge_set_text_defaults_v2(app, root, &type) == CUI_BRIDGE_OK);
    const cui_id save_id = bridge_node(app, save)->id;

    const float wide = options.width + (nested ? 192 : 0);
    const float narrow = 260 + (nested ? 192 : 0);
    for (unsigned i = 0; i < 3; ++i) {
        const bool stacked = i == 1;
        if (stacked) {
            cui_focus(app->ui, save_id);
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
                   CUI_BRIDGE_OK);
        }
        step_width(app, stacked ? narrow : wide);
        const cui_bridge_rect heading = bounds(app, title_pane), actions = bounds(app, tools);
        const cui_bridge_rect area = bounds(app, header), viewport = bounds(app, document);
        const cui_bridge_rect end = bounds(app, footer);
        assert(area.width == (stacked ? 228 : options.width - 32));
        assert(fabsf(area.height - (stacked ? heading.height + 12 + actions.height
                                            : fmaxf(heading.height, actions.height))) < .02f);
        assert(fabsf(viewport.y - area.y - area.height - 8) < .02f);
        assert(fabsf(end.y - viewport.y - viewport.height - 8) < .02f);
        assert(end.y == options.height - 42 && viewport.height > 0);
        assert(bounds(app, title).height == (stacked ? 44 : 22));
        if (stacked) {
            assert(heading.x == actions.x && heading.width == actions.width &&
                   actions.y == heading.y + heading.height + 12);
            cui_bridge_event_ex event;
            char value[24];
            uint32_t needed;
            assert(cui_bridge_poll_event_ex(app, &event, value, sizeof value, &needed) ==
                   CUI_BRIDGE_OK);
            assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == save.slot &&
                   cui_focused(app->ui) == save_id);
        } else
            assert(actions.x == heading.x + heading.width + 12 && actions.y == heading.y);
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void fitting_column_reserves_workspace_height(bool below_document, float details_width,
                                                     bool natural_width) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 640,
                                        .height = 420};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Workspace");
    const cui_bridge_node sidebar = add(app, root, CUI_BRIDGE_COLUMN, "Navigation");
    const cui_bridge_node main = add(app, root, CUI_BRIDGE_COLUMN, "Report");
    assert(cui_bridge_set_visual_size(app, sidebar, 128, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, main, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, main, 8) == CUI_BRIDGE_OK);

    cui_bridge_node document = {0};
    if (below_document)
        document = add(app, main, CUI_BRIDGE_TEXT_VIEW, "Current document");
    const cui_bridge_node panel = add(app, main, CUI_BRIDGE_COLUMN, "Report summary");
    const cui_bridge_node title = add(app, panel, CUI_BRIDGE_LABEL, "Title");
    const cui_bridge_node tools = add(app, panel, CUI_BRIDGE_ROW, "Actions");
    cui_bridge_node note = {0};
    if (below_document) {
        const cui_bridge_node details = add(app, tools, CUI_BRIDGE_COLUMN, "Review details");
        note = add(app, details, CUI_BRIDGE_LABEL, "Approval note");
        assert(cui_bridge_set_visual_size(app, details, details_width, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(
                   app, note, details_width == 0 ? "Owner\napproval" : "Owner approval required") ==
               CUI_BRIDGE_OK);
    }
    const cui_bridge_node save = add(app, tools, CUI_BRIDGE_BUTTON, "Save");
    if (!below_document)
        document = add(app, main, CUI_BRIDGE_TEXT_VIEW, "Current document");
    const cui_bridge_node footer = add(app, main, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_text(app, title, "Review the report before sending it to the team") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, save, "Save report") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document, "## Budget overview") == CUI_BRIDGE_OK);
    if (!natural_width) {
        assert(cui_bridge_set_visual_size(app, panel, -1, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, tools, -1, 0) == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_set_visual_size(app, document, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 26) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, panel, 6) == CUI_BRIDGE_OK);
    const cui_bridge_container_layout_v1 insets = {
        .struct_size = sizeof insets,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_left = 9,
        .padding_right = 7,
        .padding_top = 5,
        .padding_bottom = 6,
    };
    assert(cui_bridge_set_container_layout_v1(app, panel, &insets) == CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 typography = {
        .struct_size = sizeof typography,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .line_height = 23,
    };
    assert(cui_bridge_set_text_defaults_v2(app, panel, &typography) == CUI_BRIDGE_OK);
    const cui_bridge_label_layout_v1 label = {.struct_size = sizeof label,
                                              .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
                                              .width = natural_width ? 0 : -1};
    assert(cui_bridge_label_configure_layout_v1(app, title, &label) == CUI_BRIDGE_OK);
    if (below_document) {
        cui_bridge_label_layout_v1 note_layout = label;
        if (details_width == 0)
            note_layout.width = 0;
        assert(cui_bridge_label_configure_layout_v1(app, note, &note_layout) == CUI_BRIDGE_OK);
    }
    const cui_id save_id = bridge_node(app, save)->id;

    for (unsigned i = 0; i < 3; ++i) {
        const bool narrow = i == 1;
        if (narrow) {
            cui_focus(app->ui, save_id);
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
                   CUI_BRIDGE_OK);
        }
        step_width(app, narrow ? 420 : options.width);
        const cui_bridge_rect area = bounds(app, panel), heading = bounds(app, title);
        const cui_bridge_rect actions = bounds(app, tools), viewport = bounds(app, document);
        const cui_bridge_rect end = bounds(app, footer);
        assert(heading.width == area.width - 16);
        assert(narrow ? heading.height >= 46 : heading.height == 23);
        if (natural_width)
            assert(narrow ? area.width == viewport.width : area.width < viewport.width);
        if (below_document) {
            const float note_height = bounds(app, note).height;
            assert(actions.height == fmaxf(note_height, bounds(app, save).height));
            assert(narrow || details_width >= 0 ? note_height >= 46 : note_height == 23);
        }
        assert(area.height == heading.height + actions.height + 17);
        const cui_bridge_rect first = below_document ? viewport : area;
        const cui_bridge_rect second = below_document ? area : viewport;
        assert(first.y == 16 && second.y == first.y + first.height + 8);
        assert(end.y == second.y + second.height + 8);
        assert(end.y == options.height - 42 && viewport.height > 0);
        if (narrow) {
            cui_bridge_event_ex event;
            char value[24];
            uint32_t needed;
            assert(cui_bridge_poll_event_ex(app, &event, value, sizeof value, &needed) ==
                   CUI_BRIDGE_OK);
            assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == save.slot &&
                   cui_focused(app->ui) == save_id);
        }
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void wrapped_button_group_reserves_workspace_height(bool nested, bool responsive) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 760,
                                        .height = 420};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node main = nested ? add(app, root, CUI_BRIDGE_COLUMN, "Reports") : root;
    if (nested)
        assert(cui_bridge_set_visual_size(app, main, -1, -1) == CUI_BRIDGE_OK);
    cui_bridge_node action_pane = main;
    if (responsive) {
        const cui_bridge_node header = add(app, main, CUI_BRIDGE_ROW, "Header");
        action_pane = add(app, header, CUI_BRIDGE_COLUMN, "Actions");
        const cui_bridge_node info = add(app, header, CUI_BRIDGE_COLUMN, "Info");
        assert(cui_bridge_set_visual_size(app, header, -1, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, info, -1, 24) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, header, 12) == CUI_BRIDGE_OK);
        const cui_bridge_responsive_pane_v1 panes[] = {
            {.pane = action_pane, .minimum = 300, .grow = 1},
            {.pane = info, .minimum = 140},
        };
        assert(cui_bridge_set_responsive_panes_v1(app, header, panes, 2) == CUI_BRIDGE_OK);
    }
    const cui_bridge_node group = add(app, action_pane, CUI_BRIDGE_BUTTON_GROUP, "Review actions");
    const char *captions[] = {"Save", "Share", "Archive", "Publish"};
    cui_bridge_node buttons[4];
    for (unsigned i = 0; i < 4; ++i) {
        buttons[i] = add(app, group, CUI_BRIDGE_BUTTON, captions[i]);
        assert(cui_bridge_set_text(app, buttons[i], captions[i]) == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_set_design_size(app, buttons[1], CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, buttons[3], CUI_BRIDGE_SIZE_LG) == CUI_BRIDGE_OK);
    const cui_bridge_node document = add(app, main, CUI_BRIDGE_TEXT_VIEW, "Current document");
    const cui_bridge_node footer = add(app, main, CUI_BRIDGE_ROW, "Footer");
    const cui_bridge_button_group_shell_v1 shell = {.struct_size = sizeof shell,
                                                    .schema_version = 1,
                                                    .padding = 4.5f,
                                                    .segment_width = 116,
                                                    .row_gap = 6.5f};
    assert(cui_bridge_button_group_set_shell_v1(app, group, &shell) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document, "## Quarterly budget") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, main, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 26) == CUI_BRIDGE_OK);
    const cui_id publish_id = bridge_node(app, buttons[3])->id;

    for (unsigned i = 0; i < 3; ++i) {
        const bool wrapped = i == 1;
        if (wrapped) {
            cui_focus(app->ui, publish_id);
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
                   CUI_BRIDGE_OK);
        }
        step_width(app, wrapped ? 280 : options.width);
        const cui_bridge_rect area = bounds(app, group), viewport = bounds(app, document);
        const cui_bridge_rect end = bounds(app, footer);
        const cui_bridge_rect save = bounds(app, buttons[0]), share = bounds(app, buttons[1]);
        const cui_bridge_rect archive = bounds(app, buttons[2]), publish = bounds(app, buttons[3]);
        assert((archive.y >= save.y + save.height) == wrapped);
        const float top = fmaxf(save.height, share.height),
                    bottom = fmaxf(archive.height, publish.height);
        assert(fabsf(area.height - (wrapped ? top + 6 + bottom : fmaxf(top, bottom)) - 8) < .02f);
        const float info_height = responsive && wrapped ? 36 : 0;
        assert(fabsf(viewport.y - area.y - area.height - info_height - 8) < .02f);
        assert(fabsf(end.y - viewport.y - viewport.height - 8) < .02f);
        assert(end.y == options.height - 42 && viewport.height > 0);
        if (wrapped) {
            cui_bridge_event_ex event;
            char value[24];
            uint32_t needed;
            assert(cui_bridge_poll_event_ex(app, &event, value, sizeof value, &needed) ==
                   CUI_BRIDGE_OK);
            assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == buttons[3].slot &&
                   cui_focused(app->ui) == publish_id);
        }
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void grouped_editors_reserve_workspace_height(bool nested) {
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend = CUI_BRIDGE_BACKEND_NONE,
                                  .width = 540,
                                  .height = 420};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Packing");
    const cui_bridge_node page = nested ? add(app, root, CUI_BRIDGE_COLUMN, "Pane") : root;
    if (nested) {
        const cui_bridge_container_layout_v1 layout = {
            .struct_size = sizeof layout,
            .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
            .padding_left = 5,
            .padding_right = 6,
            .padding_top = 3,
            .padding_bottom = 4,
        };
        assert(cui_bridge_set_visual_size(app, page, -1, -1) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_container_layout_v1(app, page, &layout) == CUI_BRIDGE_OK);
    }
    const cui_bridge_node group = add(app, page, CUI_BRIDGE_INPUT_GROUP, "Filter packages");
    const cui_bridge_node apply = add(app, group, CUI_BRIDGE_ITEM, "Apply");
    const cui_bridge_node reset = add(app, group, CUI_BRIDGE_ITEM, "Reset");
    const cui_bridge_node help = add(app, group, CUI_BRIDGE_ITEM, "Help");
    const cui_bridge_node content = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Packages");
    const cui_bridge_node number = add(app, page, CUI_BRIDGE_NUMBER_INPUT, "Quantity");
    const cui_bridge_node footer = add(app, page, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_text(app, apply, "Apply") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, reset, "Reset") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, help, "Help") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, number, "Quantity") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, content, "Packing instructions") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_step_status(app, apply, CUI_INPUT_GROUP_INLINE_END) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_step_status(app, reset, CUI_INPUT_GROUP_BLOCK_END) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_step_status(app, help, CUI_INPUT_GROUP_BLOCK_END) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, page, 7) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, group, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, content, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, number, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 32) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, number, 12) == CUI_BRIDGE_OK);
    const cui_id group_field = bridge_input_group_field_id(bridge_node(app, group)->id);
    const cui_id number_id = bridge_node(app, number)->id;
    const cui_id number_frame = cui_numeric_part_id(number_id, 0);
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 21,
        .line_height = 40,
    };

    step_width(app, options.width);
    const float group_height = bounds(app, group).height;
    const float number_height = cui_bounds(app->ui, number_frame).h;
    const float footer_inset = nested ? 52 : 48;
    assert(bounds(app, footer).y == options.height - footer_inset);
    empty(app);

    assert(cui_bridge_set_text_defaults_v2(app, page, &type) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_step_status(app, help, CUI_INPUT_GROUP_BLOCK_START) == CUI_BRIDGE_OK);
    cui_focus(app->ui, group_field);
    assert(cui_bridge_queue_text(app, "Review") == CUI_BRIDGE_OK);
    app->height = 374;
    step_width(app, 366);
    const cui_bridge_rect filters = bounds(app, group);
    const cui_bridge_rect work = bounds(app, content);
    const cui_rect quantity = cui_bounds(app->ui, number_frame);
    const float content_width = nested ? 323 : 334;
    assert(filters.width == content_width && quantity.w == content_width);
    assert(filters.height > group_height && quantity.h > number_height);
    assert(bounds(app, help).y == filters.y);
    assert(bounds(app, reset).y + bounds(app, reset).height == filters.y + filters.height);
    assert(work.y == filters.y + filters.height + 7);
    assert(quantity.y == work.y + work.height + 7);
    assert(bounds(app, footer).y == app->height - footer_inset);
    assert(bounds(app, footer).y == quantity.y + quantity.h + 7);
    assert(cui_focused(app->ui) == group_field);
    cui_bridge_event_ex event;
    char text[64];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == group.slot);
    assert(strcmp(text, "Review") == 0);
    empty(app);

    cui_focus(app->ui, number_id);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_UP_ARROW, 0, 0) ==
           CUI_BRIDGE_OK);
    app->height = 332;
    step_width(app, 280);
    assert(cui_focused(app->ui) == number_id);
    assert(bounds(app, footer).y == app->height - footer_inset);
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == number.slot);
    assert(bridge_node(app, number)->value == 13);
    empty(app);
    cui_bridge_destroy(app);
}

static void textarea_reserves_workspace_height(bool grouped, bool sidebar, bool editing_row) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 580,
                                        .height = editing_row ? 500 : 410};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root =
        add(app, (cui_bridge_node){0}, sidebar ? CUI_BRIDGE_ROW : CUI_BRIDGE_COLUMN, "Workspace");
    cui_bridge_node page = root;
    const float rail = 144, gap = 8;
    if (sidebar) {
        const cui_bridge_node navigation = add(app, root, CUI_BRIDGE_COLUMN, "Navigation");
        assert(cui_bridge_set_visual_size(app, navigation, rail, -1) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, root, gap) == CUI_BRIDGE_OK);
        page = add(app, root, CUI_BRIDGE_COLUMN, "Report");
        assert(cui_bridge_set_visual_size(app, page, -1, -1) == CUI_BRIDGE_OK);
    }
    const cui_bridge_node header = grouped ? add(app, page, CUI_BRIDGE_COLUMN, "Draft") : page;
    cui_bridge_node form = header;
    cui_bridge_node caption = {0};
    if (grouped) {
        caption = add(app, header, CUI_BRIDGE_LABEL, "Caption");
        form = add(app, header, editing_row ? CUI_BRIDGE_ROW : CUI_BRIDGE_COLUMN, "Draft form");
        assert(cui_bridge_set_text(app, caption, "Draft title") == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, header, 5) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, header, -1, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, form, -1, 0) == CUI_BRIDGE_OK);
    }
    const cui_bridge_node editor = add(app, form, CUI_BRIDGE_TEXTAREA, "Draft heading");
    cui_bridge_node field = {0};
    const float field_gap = 8;
    cui_bridge_input_layout_v1 reference_field = {.struct_size = sizeof reference_field,
                                                  .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1,
                                                  .width = 96,
                                                  .height = 76};
    if (editing_row) {
        assert(grouped);
        field = add(app, form, CUI_BRIDGE_INPUT, "Ticket number");
        assert(cui_bridge_set_gap(app, form, field_gap) == CUI_BRIDGE_OK);
        assert(cui_bridge_input_configure_layout_v1(app, field, &reference_field) == CUI_BRIDGE_OK);
    }
    const cui_bridge_node document = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Reading pane");
    const cui_bridge_node reference_pane =
        grouped ? add(app, page, CUI_BRIDGE_COLUMN, "Reference pane") : page;
    const cui_bridge_node notes = add(app, reference_pane, CUI_BRIDGE_TEXTAREA, "Reference");
    const cui_bridge_node footer = add(app, page, CUI_BRIDGE_ROW, "Footer");
    if (grouped) {
        const cui_bridge_container_layout_v1 inset = {
            .struct_size = sizeof inset,
            .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
            .padding_left = 7,
            .padding_right = 11,
            .padding_top = 5,
            .padding_bottom = 6,
        };
        assert(cui_bridge_set_container_layout_v1(app, header, &inset) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_container_layout_v1(app, reference_pane, &inset) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, reference_pane, -1, 0) == CUI_BRIDGE_OK);
    }
    const cui_bridge_textarea_layout_v1 growing = {
        .struct_size = sizeof growing,
        .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
        .width = -1,
        .min_rows = 1,
        .max_rows = editing_row ? 12 : 8,
        .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
    };
    const cui_bridge_textarea_layout_v1 fixed = {
        .struct_size = sizeof fixed,
        .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
        .width = -1,
        .height = 48,
    };
    const char *initial = "Review access settings and the account migration before sharing.";
    const char *addition = "\nAdd changelog\nConfirm title";
    assert(cui_bridge_set_gap(app, page, 7) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 32) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, editor, initial) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document, "Workspace notes") == CUI_BRIDGE_OK);
    assert(cui_bridge_textarea_configure_layout_v1(app, editor, &growing) == CUI_BRIDGE_OK);
    assert(cui_bridge_textarea_configure_layout_v1(app, notes, &fixed) == CUI_BRIDGE_OK);

    const cui_bridge_node_record *edit = bridge_node(app, editor);
    const float reserved_width = sidebar ? rail + gap : 0;
    const float widths[] = {580 + reserved_width, 280 + reserved_width, 230 + reserved_width,
                            580 + reserved_width};
    float previous_height = 0;
    for (size_t i = 0; i < sizeof widths / sizeof widths[0]; ++i) {
        if (editing_row && i == 1) {
            reference_field.width = 112;
            assert(cui_bridge_input_configure_layout_v1(app, field, &reference_field) ==
                   CUI_BRIDGE_OK);
        }
        if (i == 2) {
            assert(cui_edit_select(edit->edit, strlen(initial), strlen(initial)) == CUI_EDIT_OK);
            cui_focus(app->ui, edit->id);
            assert(cui_bridge_queue_text(app, addition) == CUI_BRIDGE_OK);
        }
        step_width(app, widths[i]);
        const cui_bridge_rect draft = bounds(app, editor);
        const cui_bridge_rect content = bounds(app, document);
        const cui_bridge_rect reference = bounds(app, notes);
        const cui_bridge_rect bottom = bounds(app, footer);
        const cui_bridge_rect top_area = grouped ? bounds(app, header) : draft;
        const cui_bridge_rect reference_area = grouped ? bounds(app, reference_pane) : reference;
        const float controls_width = editing_row ? reference_field.width + field_gap : 0;
        assert(draft.width ==
               widths[i] - 32 - reserved_width - (grouped ? 18 : 0) - controls_width);
        assert(content.y == top_area.y + top_area.height + 7);
        assert(reference_area.y == content.y + content.height + 7 &&
               reference.height == fixed.height);
        assert(bottom.y == reference_area.y + reference_area.height + 7 &&
               bottom.y == app->height - 48);
        if (grouped) {
            const cui_bridge_rect label = bounds(app, caption);
            assert(label.y == top_area.y + 5 && draft.y == label.y + label.height + 5);
            assert(reference.y == reference_area.y + 5 &&
                   reference.width == draft.width + controls_width);
        }
        if (editing_row) {
            const cui_bridge_rect other = bounds(app, field), row = bounds(app, form);
            assert(other.width == reference_field.width && other.height == reference_field.height);
            assert(other.y == draft.y && other.x == draft.x + draft.width + field_gap);
            assert(row.height == fmaxf(draft.height, other.height));
            if (i == 0)
                assert(draft.height < other.height);
            if (i == 2)
                assert(draft.height > other.height);
        }
        if (i == 1 || i == 2)
            assert(draft.height > previous_height);
        if (i == 3)
            assert(draft.height < previous_height);
        previous_height = draft.height;
        if (i == 2) {
            assert(cui_focused(app->ui) == edit->id);
            cui_bridge_event_ex event;
            char text[120];
            uint32_t needed;
            assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) ==
                   CUI_BRIDGE_OK);
            assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot);
            assert(strcmp(text + strlen(initial), addition) == 0);
        }
        empty(app);
    }
    const float top_height = bounds(app, grouped ? header : editor).height;
    const float reference_height = bounds(app, grouped ? reference_pane : notes).height;
    app->height = top_height + 32 + reference_height + 32 + 21;
    step_width(app, widths[3]);
    cui_bridge_rect omitted;
    assert(cui_bridge_node_bounds(app, document, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(bounds(app, footer).y == app->height - 48 && cui_focused(app->ui) == edit->id);
    app->height = options.height;
    step_width(app, widths[3]);
    assert(bounds(app, document).height > 0 && bounds(app, footer).y == app->height - 48);
    assert(cui_focused(app->ui) == edit->id);
    empty(app);
    cui_bridge_destroy(app);
}

static void trailing_textarea_reserves_workspace_height(cui_bridge_kind kind, bool grouped,
                                                        float viewport_width) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 544,
                                        .height = 440};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node viewport = add(app, root, kind, "Reading pane");
    const cui_bridge_node composer = grouped ? add(app, root, CUI_BRIDGE_COLUMN, "Composer") : root;
    const cui_bridge_node editor = add(app, composer, CUI_BRIDGE_TEXTAREA, "Reply");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Footer");
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .width = -1,
                                                  .min_rows = 1,
                                                  .max_rows = 6,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1};
    const char *message = "Review the workspace settings and share a summary of the changes.";
    assert(cui_bridge_set_gap(app, root, 7) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, viewport, viewport_width, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 32) == CUI_BRIDGE_OK);
    if (grouped) {
        assert(cui_bridge_set_visual_size(app, composer, -1, 0) == CUI_BRIDGE_OK);
        const cui_bridge_text_defaults_v2 type = {
            .struct_size = sizeof type,
            .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
            .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
            .font_size = 18,
            .line_height = 26,
        };
        assert(cui_bridge_set_text_defaults_v2(app, composer, &type) == CUI_BRIDGE_OK);
    }
    cui_bridge_node last_action = {0};
    if (kind == CUI_BRIDGE_SCROLLABLE) {
        assert(cui_bridge_set_scroll_extent(app, viewport, 0, 900) == CUI_BRIDGE_OK);
        const cui_bridge_node spacer = add(app, viewport, CUI_BRIDGE_ROW, "Older notes");
        assert(cui_bridge_set_visual_size(app, spacer, -1, 850) == CUI_BRIDGE_OK);
        last_action = add(app, viewport, CUI_BRIDGE_BUTTON, "Open the latest note");
    } else
        assert(cui_bridge_set_text(app, viewport, "Workspace notes") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, editor, message) == CUI_BRIDGE_OK);
    assert(cui_bridge_textarea_configure_layout_v1(app, editor, &layout) == CUI_BRIDGE_OK);

    const float widths[] = {544, 240, 544};
    float first_height = 0;
    for (size_t i = 0; i < sizeof widths / sizeof widths[0]; ++i) {
        step_width(app, widths[i]);
        const cui_bridge_rect body = bounds(app, viewport);
        const cui_bridge_rect draft = bounds(app, editor);
        const cui_bridge_rect bottom = bounds(app, footer);
        assert(body.y == 16 && draft.y == body.y + body.height + 7);
        if (viewport_width > 0)
            assert(body.width == viewport_width);
        assert(bottom.y == draft.y + draft.height + 7 && fabsf(bottom.y - app->height + 48) < .02f);
        if (i == 0)
            first_height = draft.height;
        else if (i == 1)
            assert(draft.height > first_height);
        else
            assert(draft.height == first_height);
        empty(app);
    }
    const char *long_draft = "One\nTwo\nThree\nFour\nFive\nSix\nSeven\nEight\nNine";
    assert(cui_bridge_set_text(app, editor, long_draft) == CUI_BRIDGE_OK);
    step_width(app, widths[0]);
    const float capped = bounds(app, editor).height;
    assert(fabsf(bounds(app, footer).y - app->height + 48) < .02f);
    assert(cui_bridge_set_text(app, editor, "One\nTwo\nThree\nFour\nFive\nSix") == CUI_BRIDGE_OK);
    step_width(app, widths[0]);
    assert(bounds(app, editor).height == capped &&
           fabsf(bounds(app, footer).y - app->height + 48) < .02f);

    assert(cui_bridge_set_text(app, editor, message) == CUI_BRIDGE_OK);
    step_width(app, widths[0]);
    const cui_bridge_node_record *editing = bridge_node(app, editor);
    assert(cui_edit_select(editing->edit, strlen(message), strlen(message)) == CUI_EDIT_OK);
    cui_focus(app->ui, editing->id);
    assert(cui_bridge_queue_text(app, "\nAdd the next steps") == CUI_BRIDGE_OK);
    step_width(app, widths[0]);
    assert(bounds(app, editor).height > first_height && cui_focused(app->ui) == editing->id);
    cui_bridge_event_ex event;
    char text[128];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot);
    assert(!strcmp(text + strlen(message), "\nAdd the next steps"));
    const cui_bridge_rect pane_after_edit = bounds(app, viewport);
    const cui_bridge_rect draft_after_edit = bounds(app, editor);
    assert(fabsf(bounds(app, footer).y - app->height + 48) < .02f);
    assert(pane_after_edit.y + pane_after_edit.height + 7 == draft_after_edit.y);
    if (kind == CUI_BRIDGE_SCROLLABLE) {
        const cui_bridge_rect pane = pane_after_edit;
        const cui_id owner = bridge_node(app, viewport)->id;
        assert(fabsf(cui_bounds(app->ui, cui_scrollbar_id(owner, true)).h - pane.height) < .02f);
        size_t count;
        const cui_semantic *nodes = cui_semantics(app->ui, &count);
        bool found = false;
        for (size_t i = 0; i < count; ++i)
            if (nodes[i].id == owner) {
                found = true;
                assert(fabsf(nodes[i].details.scroll_max_y - (900 - pane.height)) < .02f);
            }
        assert(found);
    }
    empty(app);
    step_width(app, widths[0]);
    assert(fabsf(bounds(app, footer).y - app->height + 48) < .02f &&
           cui_focused(app->ui) == editing->id);
    empty(app);
    if (kind == CUI_BRIDGE_SCROLLABLE) {
        const cui_bridge_rect before = bounds(app, viewport);
        const cui_bridge_node_record *scroll = bridge_node(app, viewport);
        assert(cui_edit_select(editing->edit, strlen(message),
                               strlen(message) + strlen("\nAdd the next steps")) == CUI_EDIT_OK);
        assert(cui_bridge_queue_scroll(app, before.x + 24, before.y + 24, 0, -100) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_BACKSPACE, 0, 0) ==
               CUI_BRIDGE_OK);
        step_width(app, widths[0]);
        const cui_bridge_rect after = bounds(app, viewport);
        const cui_bridge_rect note = bounds(app, last_action);
        assert(after.height > before.height && bounds(app, editor).height == first_height);
        assert(fabsf(bounds(app, footer).y - app->height + 48) < .02f);
        assert(note.y >= after.y && note.y + note.height <= after.y + after.height);
        assert(fabsf(note.y - (after.y + 850 - scroll->scroll_state.y)) < .02f);
        assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
        assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == viewport.slot);
        assert(fabs(event.value - (900 - after.height)) < .02 && event.value == scroll->value);
        assert(event.value == scroll->scroll_state.y);
        assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
        assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot);
        assert(!strcmp(text, message));
        empty(app);

        const float full_window_height = app->height;
        app->nodes[viewport.slot].scroll_state.dragging_y = true;
        app->height = 32 + 2 * 7 + 32 + first_height + 8;
        assert(cui_bridge_queue_text(app, "\nAdd the next steps") == CUI_BRIDGE_OK);
        step_width(app, widths[0]);
        cui_bridge_rect omitted;
        assert(cui_bridge_node_bounds(app, viewport, &omitted) == CUI_BRIDGE_INVALID_STATE);
        const cui_id note_id = bridge_node(app, last_action)->id;
        cui_rect inactive;
        assert(!cui_core_completed_box_bounds(app->ui, note_id, &inactive));
        size_t count;
        const cui_semantic *nodes = cui_semantics(app->ui, &count);
        for (size_t i = 0; i < count; ++i)
            assert(nodes[i].id != scroll->id && nodes[i].id != note_id);
        assert(cui_bounds(app->ui, cui_scrollbar_id(scroll->id, true)).h == 0);
        assert(!scroll->scroll_state.dragging_y);
        assert(scroll->value == scroll->scroll_state.y);
        assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
        assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot);
        assert(!strcmp(text + strlen(message), "\nAdd the next steps"));
        empty(app);
        const float saved_offset = scroll->scroll_state.y;
        assert(!cui_accessibility_action_supported(app->ui, note_id, CUI_ACCESSIBILITY_ACTIVATE));
        assert(cui_edit_select(editing->edit, strlen(message),
                               strlen(message) + strlen("\nAdd the next steps")) == CUI_EDIT_OK);
        assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_BACKSPACE, 0, 0) ==
               CUI_BRIDGE_OK);
        step_width(app, widths[0]);
        const cui_bridge_rect reopened = bounds(app, viewport);
        assert(reopened.height == 8 && bounds(app, editor).y == reopened.y + 15);
        assert(cui_bounds(app->ui, cui_scrollbar_id(scroll->id, true)).h == reopened.height);
        assert(scroll->scroll_state.y == saved_offset && cui_focused(app->ui) == editing->id);
        assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
        assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
               !strcmp(text, message));
        empty(app);

        app->height = full_window_height;
        step_width(app, widths[0]);
        assert(bounds(app, viewport).height == after.height && cui_focused(app->ui) == editing->id);
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void trailing_editor_fits_scroll_axes(bool vertical, bool beside_document) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 560,
                                        .height = 440};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node row =
        beside_document ? add(app, root, CUI_BRIDGE_ROW, "Review panels") : root;
    const cui_bridge_node pane = add(app, row, CUI_BRIDGE_SCROLLABLE, "Timeline");
    const cui_bridge_node action = add(app, pane, CUI_BRIDGE_BUTTON, "Open clip");
    const cui_bridge_node editor = add(app, root, CUI_BRIDGE_TEXTAREA, "Notes");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, pane, beside_document ? 0 : -1, -1) == CUI_BRIDGE_OK);
    cui_bridge_node document = {0};
    if (beside_document) {
        document = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Review");
        assert(cui_bridge_set_visual_size(app, row, -1, -1) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, document, -1, -1) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, row, 8) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, document, "Notes on the selected sequence.") ==
               CUI_BRIDGE_OK);
    }
    assert(cui_bridge_set_visual_size(app, footer, -1, 26) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_scroll_extent(app, pane, 1000, vertical ? 900 : 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_scrollable_set_keyboard_v1(app, pane, 1) == CUI_BRIDGE_OK);
    uint32_t axes = CUI_BRIDGE_SCROLLABLE_HORIZONTAL_V1;
    if (vertical)
        axes |= CUI_BRIDGE_SCROLLABLE_VERTICAL_V1;
    assert(cui_bridge_scrollable_set_axes_v1(app, pane, axes) == CUI_BRIDGE_OK);
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .width = -1,
                                                  .min_rows = 1,
                                                  .max_rows = 6,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1};
    assert(cui_bridge_textarea_configure_layout_v1(app, editor, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, editor, "Draft\nOne\nTwo\nThree") == CUI_BRIDGE_OK);

    step_width(app, options.width);
    empty(app);
    const cui_bridge_rect before = bounds(app, pane), child = bounds(app, action);
    const float tall_editor = bounds(app, editor).height;
    const cui_bridge_node_record *scroll = bridge_node(app, pane);
    const cui_bridge_node_record *edit = bridge_node(app, editor);
    cui_focus(app->ui, edit->id);
    assert(cui_edit_select(edit->edit, 5, strlen("Draft\nOne\nTwo\nThree")) == CUI_EDIT_OK);
    assert(cui_bridge_queue_scroll(app, before.x + 32, before.y + 32, -100, -100) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_BACKSPACE, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width + 60);

    const cui_bridge_rect after = bounds(app, pane), draft = bounds(app, editor);
    const cui_bridge_rect bottom = bounds(app, footer), moved = bounds(app, action);
    const cui_rect x_bar = cui_bounds(app->ui, cui_scrollbar_id(scroll->id, false));
    const cui_rect y_bar = cui_bounds(app->ui, cui_scrollbar_id(scroll->id, true));
    assert(after.height > before.height && draft.y == after.y + after.height + 8);
    if (beside_document) {
        const cui_bridge_rect shell = bounds(app, row), reading = bounds(app, document);
        assert(after.width == BRIDGE_SCROLLABLE_DEFAULT_WIDTH);
        assert(reading.x == after.x + after.width + 8 &&
               reading.width + after.width + 8 == shell.width);
        assert(reading.y == after.y && reading.height == after.height);
    }
    assert(bottom.y == draft.y + draft.height + 8 && bottom.y == options.height - 42);
    assert(x_bar.x == after.x && x_bar.h > 0 && x_bar.y + x_bar.h == after.y + after.height);
    assert(x_bar.w == after.width - y_bar.w);
    if (vertical) {
        assert(y_bar.x == after.x + x_bar.w && y_bar.y == after.y &&
               y_bar.h == after.height - x_bar.h);
        assert(scroll->scroll_state.y == 900 - y_bar.h);
    } else {
        assert(y_bar.h == 0 && scroll->scroll_state.y == 0);
    }
    assert(scroll->scroll_state.x == 1000 - x_bar.w);
    assert(moved.x == child.x - scroll->scroll_state.x &&
           moved.y == child.y - scroll->scroll_state.y);
    size_t count;
    const cui_semantic *nodes = cui_semantics(app->ui, &count);
    bool owner_found = false;
    for (size_t i = 0; i < count; ++i) {
        if (nodes[i].id != scroll->id)
            continue;
        owner_found = true;
        assert(nodes[i].details.focusable && nodes[i].details.scrollable);
        assert(nodes[i].details.scroll_x == scroll->scroll_state.x &&
               nodes[i].details.scroll_max_x == 1000 - x_bar.w);
        assert(nodes[i].details.scroll_y == scroll->scroll_state.y &&
               nodes[i].details.scroll_max_y == (vertical ? 900 - y_bar.h : 0));
    }
    assert(owner_found);

    cui_bridge_event_ex event;
    char payload[64];
    uint32_t needed;
    if (vertical) {
        assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
               CUI_BRIDGE_OK);
        assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == pane.slot &&
               event.value == scroll->scroll_state.y);
    }
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(payload, "Draft"));
    empty(app);

    app->height = 32 + 16 + 26 + tall_editor + 12;
    assert(cui_bridge_queue_text(app, "\nOne\nTwo\nThree") == CUI_BRIDGE_OK);
    step_width(app, options.width + 60);
    const cui_bridge_rect short_pane = bounds(app, pane);
    const cui_rect short_x_bar = cui_bounds(app->ui, cui_scrollbar_id(scroll->id, false));
    const cui_rect short_y_bar = cui_bounds(app->ui, cui_scrollbar_id(scroll->id, true));
    assert(short_pane.height == 12 && short_x_bar.h == 6 && short_x_bar.y == short_pane.y + 6);
    assert(short_x_bar.w == x_bar.w && short_y_bar.w == y_bar.w);
    assert(short_y_bar.h == (vertical ? 6 : 0));
    assert(bounds(app, footer).y == app->height - 42);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(payload, "Draft\nOne\nTwo\nThree"));
    empty(app);
    cui_bridge_destroy(app);
}

static void flow_scroll_applies_deferred_horizontal_input(void) {
    cui_context *ui = cui_create((cui_config){.width = 200, .height = 160});
    assert(ui);
    const cui_theme theme = cui_theme_light();
    const cui_scroll_options options = {
        .width = 160, .height = 110, .content_width = 400, .horizontal = true};
    cui_scroll_state scroll = {0};

    for (int frame = 0; frame < 2; ++frame) {
        if (frame)
            assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                                   .x = 24,
                                                   .y = 24,
                                                   .dx = -20,
                                                   .scroll_precise = true}));
        assert(cui_begin_frame(ui, 200, 160, .016f));
        cui_begin_box(ui, 10, (cui_box){.width = 160, .height = 110});
        cui_scroll_private_begin_flow_y(ui, 20, &theme, &scroll, options, (cui_scroll_key_route){0},
                                        false);
        cui_begin_box(ui, 30, (cui_box){.width = 100, .height = 80});
        cui_interact(ui, 30, CUI_ROLE_GROUP, cui_string("Child scroll"), false, false, 0);
        cui_set_semantic_details(ui, 30,
                                 (cui_semantic_details){.scrollable = true, .scroll_max_x = 100});
        cui_end_box(ui);
        if (frame) {
            assert(scroll.x == 0 && cui_event_target(ui, 0) == 30);
            assert(cui_defer_scroll_event(ui, 0, 30));
        }
        assert(cui_scroll_private_end_flow_y(ui, 20, &theme, &scroll, options,
                                             (cui_scroll_y_projection){0}));
        cui_end_box(ui);
        cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        assert(scroll.x == (frame ? 20 : 0));
        assert(cui_bounds(ui, 30).x == -scroll.x);
    }
    cui_destroy(ui);
}

static void horizontal_virtual_list_fits_above_editor(bool stacked) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 560,
                                        .height = 440};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    cui_bridge_node stack = root;
    cui_bridge_node document = {0};
    if (stacked) {
        stack = add(app, root, CUI_BRIDGE_COLUMN, "Panels");
        document = add(app, stack, CUI_BRIDGE_TEXT_VIEW, "Shot list");
        assert(cui_bridge_set_visual_size(app, stack, -1, -1) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, document, -1, -1) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, stack, 8) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, document, "Notes on the selected sequence.") ==
               CUI_BRIDGE_OK);
    }
    const cui_bridge_node list = add(app, stack, CUI_BRIDGE_VIRTUAL_LIST, "Timeline");
    const cui_bridge_node editor = add(app, root, CUI_BRIDGE_TEXTAREA, "Notes");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, list, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 26) == CUI_BRIDGE_OK);
    assert(cui_bridge_virtual_list_set_axis_v1(app, list, CUI_BRIDGE_VIRTUAL_LIST_HORIZONTAL) ==
           CUI_BRIDGE_OK);
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .width = -1,
                                                  .min_rows = 1,
                                                  .max_rows = 6,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1};
    assert(cui_bridge_textarea_configure_layout_v1(app, editor, &layout) == CUI_BRIDGE_OK);
    const char *notes = "Review\nCut 1\nCut 2\nCut 3";
    assert(cui_bridge_set_text(app, editor, notes) == CUI_BRIDGE_OK);
    cui_bridge_virtual_list_row_v1 rows[30];
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        char label[16];
        snprintf(label, sizeof label, "Clip %02u", (unsigned)i);
        rows[i] = (cui_bridge_virtual_list_row_v1){add(app, list, CUI_BRIDGE_ITEM, label),
                                                   i % 2 ? 94.75f : 78.5f};
        assert(cui_bridge_set_text(app, rows[i].item, label) == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_virtual_list_set_rows_v1(app, list, sizeof rows[0], rows,
                                               sizeof rows / sizeof rows[0]) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, list, 800.5) == CUI_BRIDGE_OK);

    step_width(app, options.width);
    empty(app);
    const cui_bridge_rect before = bounds(app, list);
    const cui_bridge_node_record *timeline = bridge_node(app, list);
    const cui_bridge_node_record *edit = bridge_node(app, editor);
    const cui_id bar = cui_scrollbar_id(timeline->id, false);
    cui_focus(app->ui, edit->id);
    assert(cui_edit_select(edit->edit, strlen("Review"), strlen(notes)) == CUI_EDIT_OK);
    assert(cui_queue_event(app->ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                                .x = before.x + 24,
                                                .y = before.y + 24,
                                                .dx = -80,
                                                .scroll_precise = true}));
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_BACKSPACE, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width + 60);

    const cui_bridge_rect after = bounds(app, list);
    const cui_rect track = cui_bounds(app->ui, bar);
    const cui_size viewport = timeline->virtual_state.last_viewport;
    assert(after.height > before.height && viewport.height > before.height);
    if (stacked) {
        const cui_bridge_rect reading = bounds(app, document);
        assert(reading.height == after.height && reading.y + reading.height + 8 == after.y);
    }
    assert(track.w == after.width && track.y == after.y + viewport.height);
    assert(track.h > 0 && track.y + track.h == after.y + after.height);
    assert(bounds(app, editor).y == after.y + after.height + 8);
    assert(bounds(app, footer).y == options.height - 42);
    assert(timeline->virtual_state.scroll.x == 880.5f && viewport.width == after.width);
    const cui_virtual_view window =
        cui_virtual_viewport(timeline->virtual_list, 880.5, after.width, 1);
    assert(window.begin > 0 && window.end < sizeof rows / sizeof rows[0]);
    cui_bridge_rect row;
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        const bool mounted = i >= window.begin && i < window.end;
        assert(cui_bridge_virtual_list_item_bounds(app, list, rows[i].item, &row) ==
               (mounted ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE));
        if (mounted) {
            const double start = cui_virtual_offset(timeline->virtual_list, i);
            assert(fabsf(row.x - (float)(after.x + start - 880.5)) < .02f);
            assert(row.y == after.y && row.width == rows[i].extent &&
                   row.height == viewport.height);
        }
    }
    /* The fitted enclosing group hides items wholly outside its semantic clip. */
    const size_t reveal = window.begin + (stacked ? 1 : 0);
    const cui_id first = cui_virtual_item_id(timeline->id, bridge_node(app, rows[reveal].item)->id);
    assert(cui_accessibility_action_supported(app->ui, first, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));

    cui_bridge_event_ex event;
    char payload[64];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == list.slot &&
           event.value == 880.5);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(payload, "Review"));
    empty(app);

    bridge_node(app, list)->virtual_state.scroll.dragging_x = true;
    app->height -= (stacked ? bounds(app, stack).height : after.height) - 8;
    assert(cui_bridge_queue_text(app, notes + strlen("Review")) == CUI_BRIDGE_OK);
    step_width(app, options.width + 60);
    assert(cui_bridge_node_bounds(app, list, &row) == CUI_BRIDGE_INVALID_STATE);
    assert(!cui_accessibility_action_supported(app->ui, first, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    assert(cui_bounds(app->ui, bar).h == 0 && !timeline->virtual_state.scroll.dragging_x);
    assert(timeline->value == 880.5);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot);
    empty(app);

    app->height = options.height;
    step_width(app, options.width + 60);
    assert(bounds(app, list).height == before.height && timeline->value == 880.5);
    assert(cui_focused(app->ui) == edit->id);
    empty(app);
    assert(cui_queue_accessibility_action(app->ui, first, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    step_width(app, options.width + 60);
    empty(app);
    step_width(app, options.width + 60);
    assert(timeline->value == cui_virtual_offset(timeline->virtual_list, reveal));
    assert(cui_bridge_virtual_list_item_bounds(app, list, rows[reveal].item, &row) ==
           CUI_BRIDGE_OK);
    assert(fabsf(row.x - bounds(app, list).x) < .02f && cui_focused(app->ui) == edit->id);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == list.slot &&
           event.value == timeline->value);
    empty(app);

    const cui_bridge_scrollbar_style_v1 hidden = {.struct_size = sizeof hidden,
                                                  .schema_version = 1,
                                                  .visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1};
    assert(cui_bridge_set_scrollbar_style_v1(app, list, &hidden) == CUI_BRIDGE_OK);
    step_width(app, options.width + 60);
    assert(cui_bounds(app->ui, bar).h == 0);
    assert(timeline->virtual_state.last_viewport.height == bounds(app, list).height);
    assert(cui_bridge_virtual_list_item_bounds(app, list, rows[reveal].item, &row) ==
           CUI_BRIDGE_OK);
    assert(row.height == bounds(app, list).height);
    empty(app);
    cui_bridge_destroy(app);
}

static void stacked_panes_fit_around_a_trailing_editor(bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 620,
                                        .height = 490};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node stack = nested ? add(app, root, CUI_BRIDGE_COLUMN, "Reference") : root;
    const cui_bridge_node guide = add(app, stack, CUI_BRIDGE_TEXT_VIEW, "Guide");
    const cui_bridge_node inbox = add(app, stack, CUI_BRIDGE_VIRTUAL_LIST, "Inbox");
    const cui_bridge_node editor = add(app, root, CUI_BRIDGE_TEXTAREA, "Reply");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Footer");
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    if (nested) {
        assert(cui_bridge_set_gap(app, stack, 12) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, stack, -1, -1) == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_set_visual_size(app, guide, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, inbox, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 26) == CUI_BRIDGE_OK);
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .width = -1,
                                                  .min_rows = 1,
                                                  .max_rows = 6,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1};
    assert(cui_bridge_textarea_configure_layout_v1(app, editor, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, editor, "Draft") == CUI_BRIDGE_OK);

    char document[1600] = "Workspace guide\n\n";
    for (unsigned i = 0; i < 18; ++i)
        strcat(document, "Check account permissions before publishing this release.\n\n");
    assert(cui_bridge_set_text(app, guide, document) == CUI_BRIDGE_OK);
    cui_bridge_virtual_list_row_v1 rows[24];
    for (unsigned i = 0; i < sizeof rows / sizeof *rows; ++i) {
        char name[16];
        snprintf(name, sizeof name, "Message %02u", i);
        rows[i] = (cui_bridge_virtual_list_row_v1){add(app, inbox, CUI_BRIDGE_ITEM, name), 30};
        assert(cui_bridge_set_text(app, rows[i].item, name) == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_virtual_list_set_rows_v1(app, inbox, sizeof *rows, rows,
                                               sizeof rows / sizeof *rows) == CUI_BRIDGE_OK);

    step_width(app, options.width);
    empty(app);
    const float initial_view_height = bounds(app, inbox).height;
    const float initial_edit_height = bounds(app, editor).height;
    cui_text_view_state *view = &bridge_node(app, guide)->text_view->state;
    const cui_bridge_node_record *list = bridge_node(app, inbox);
    const cui_bridge_node_record *edit = bridge_node(app, editor);
    assert(cui_bridge_text_view_select(app, guide, 0, 9) == CUI_BRIDGE_OK);
    cui_focus(app->ui, edit->id);
    assert(cui_edit_select(edit->edit, 5, 5) == CUI_EDIT_OK);

    const char extra[] = "\nOne\nTwo\nThree\nFour";
    const float gap = nested ? 12 : 8;
    float expanded_edit_height = 0;
    for (unsigned pass = 0; pass < 4; ++pass) {
        const bool expand_editor = pass % 2 == 0;
        if (pass == 2)
            app->height = 32 + 16 + gap + 26 + expanded_edit_height;
        if (expand_editor) {
            assert(cui_bridge_queue_text(app, extra) == CUI_BRIDGE_OK);
        } else {
            assert(cui_edit_select(edit->edit, 5, 5 + strlen(extra)) == CUI_EDIT_OK);
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_BACKSPACE, 0, 0) ==
                   CUI_BRIDGE_OK);
        }
        step_width(app, options.width - (expand_editor ? 112 : 0));
        const cui_bridge_rect draft = bounds(app, editor), bottom = bounds(app, footer);
        assert(fabsf(bottom.y - (draft.y + draft.height + 8)) < .02f &&
               bottom.y == app->height - 42);
        assert(view->anchor == 0 && view->cursor == 9 && cui_focused(app->ui) == edit->id);
        const cui_rect track = cui_bounds(app->ui, cui_scrollbar_id(list->id, true));
        if (pass == 2) {
            cui_bridge_rect missing;
            assert(cui_bridge_node_bounds(app, guide, &missing) == CUI_BRIDGE_INVALID_STATE);
            assert(cui_bridge_node_bounds(app, inbox, &missing) == CUI_BRIDGE_INVALID_STATE);
            assert(track.h == 0);
            size_t count;
            const cui_semantic *semantics = cui_semantics(app->ui, &count);
            const cui_id guide_id = bridge_node(app, guide)->id;
            for (size_t i = 0; i < count; ++i)
                assert(semantics[i].id != guide_id && semantics[i].id != list->id);
        } else {
            const cui_bridge_rect reading = bounds(app, guide), messages = bounds(app, inbox);
            const float expected = (app->height - 32 - 16 - gap - 26 - draft.height) / 2;
            assert(fabsf(reading.height - expected) < .02f &&
                   fabsf(messages.height - expected) < .02f);
            assert(fabsf(messages.y - (reading.y + reading.height + gap)) < .02f);
            assert(fabsf(draft.y - (messages.y + messages.height + 8)) < .02f);
            assert(view->viewport.h == reading.height && view->viewport.w == reading.width);
            assert(list->virtual_state.last_viewport.height == messages.height);
            assert(fabsf(track.h - messages.height) < .02f);
            const cui_virtual_view window = cui_virtual_viewport(
                list->virtual_list, list->virtual_state.scroll.y, messages.height, 1);
            assert(window.begin == 0 && window.end > 0 && window.end < sizeof rows / sizeof *rows);
            for (size_t i = 0; i < sizeof rows / sizeof *rows; ++i) {
                cui_bridge_rect row;
                assert(cui_bridge_virtual_list_item_bounds(app, inbox, rows[i].item, &row) ==
                       (i < window.end ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE));
            }
            if (pass == 0) {
                expanded_edit_height = draft.height;
                assert(draft.height > initial_edit_height && messages.height < initial_view_height);
            } else {
                assert(draft.height == initial_edit_height);
                assert(pass == 1 ? messages.height == initial_view_height : messages.height > 0);
            }
        }
        cui_bridge_event_ex event;
        char payload[64];
        uint32_t needed;
        assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
               CUI_BRIDGE_OK);
        assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot);
        assert(!strcmp(payload, expand_editor ? "Draft\nOne\nTwo\nThree\nFour" : "Draft"));
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void trailing_textarea_updates_virtual_window(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 544,
                                        .height = 440};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node list = add(app, root, CUI_BRIDGE_VIRTUAL_LIST, "Inbox");
    const cui_bridge_node editor = add(app, root, CUI_BRIDGE_TEXTAREA, "Reply");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Footer");
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .width = -1,
                                                  .min_rows = 1,
                                                  .max_rows = 5,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1};
    assert(cui_bridge_set_gap(app, root, 7) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, list, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 32) == CUI_BRIDGE_OK);
    assert(cui_bridge_textarea_configure_layout_v1(app, editor, &layout) == CUI_BRIDGE_OK);

    cui_bridge_virtual_list_row_v1 rows[40];
    float total = 0;
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        char name[16];
        snprintf(name, sizeof name, "Message %02u", (unsigned)i);
        const float height = i % 2 ? 46.5f : 25.25f;
        rows[i] = (cui_bridge_virtual_list_row_v1){add(app, list, CUI_BRIDGE_ITEM, name), height};
        assert(cui_bridge_set_text(app, rows[i].item, name) == CUI_BRIDGE_OK);
        total += height;
    }
    assert(cui_bridge_virtual_list_set_rows_v1(app, list, sizeof rows[0], rows,
                                               sizeof rows / sizeof rows[0]) == CUI_BRIDGE_OK);
    const char *reply = "Reply\nFirst note\nSecond note\nThird note";
    assert(cui_bridge_set_text(app, editor, reply) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    empty(app);

    const cui_bridge_rect before = bounds(app, list);
    const cui_bridge_node_record *edit = bridge_node(app, editor);
    const cui_bridge_node_record *inbox = bridge_node(app, list);
    assert(cui_edit_select(edit->edit, strlen("Reply"), strlen(reply)) == CUI_EDIT_OK);
    cui_focus(app->ui, edit->id);
    assert(cui_bridge_queue_scroll(app, before.x + 24, before.y + 24, 0, -100) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_BACKSPACE, 0, 0) ==
           CUI_BRIDGE_OK);
    const cui_frame_v2_options frame = {
        .size = sizeof frame,
        .support = {.size = sizeof(cui_draw_v2_support),
                    .abi_version = CUI_DRAW_ABI_V2,
                    .background_output = CUI_BACKGROUND_OUTPUT_SRGBA8_CENTER_V1,
                    .max_commands = 1024}};
    cui_draw_list_v2 draw;
    assert(cui_bridge_step_draw_v2(app, .016f, &frame, &draw) == CUI_BRIDGE_OK);
    const cui_bridge_rect after = bounds(app, list);
    assert(after.height > before.height &&
           inbox->virtual_state.last_viewport.height == after.height);
    assert(fabsf(bounds(app, footer).y - app->height + 48) < .02f);
    const float offset = inbox->virtual_state.scroll.y;
    assert(fabsf(offset - (total - after.height)) < .02f && inbox->value == offset);
    const cui_rect track = cui_bounds(app->ui, cui_scrollbar_id(inbox->id, true));
    assert(fabsf(track.h - after.height) < .02f);

    const cui_virtual_view window =
        cui_virtual_viewport(inbox->virtual_list, offset, after.height, 1);
    assert(window.begin > 0 && window.end == sizeof rows / sizeof rows[0]);
    cui_bridge_rect row;
    size_t count;
    const cui_semantic *semantics = cui_semantics(app->ui, &count);
    bool found_list = false;
    for (size_t n = 0; n < count; ++n)
        if (semantics[n].id == inbox->id) {
            found_list = true;
            assert(semantics[n].details.focusable && semantics[n].details.scroll_y == offset);
            assert(fabsf(semantics[n].details.scroll_max_y - (total - after.height)) < .02f);
        }
    assert(found_list);
    size_t newly_visible = 0;
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        const bool mounted = i >= window.begin && i < window.end;
        assert(cui_bridge_virtual_list_item_bounds(app, list, rows[i].item, &row) ==
               (mounted ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE));
        size_t found = 0;
        for (size_t n = 0; n < count; ++n)
            if (semantics[n].role == CUI_ROLE_LISTITEM &&
                semantics[n].details.parent == inbox->id &&
                semantics[n].details.pos_in_set == i + 1)
                ++found;
        assert(found == (size_t)mounted);
        if (mounted) {
            const float top = (float)cui_virtual_offset(inbox->virtual_list, i);
            assert(fabsf(row.y - (after.y + top - offset)) < .02f && row.height == rows[i].extent);
        }
        const char *name = bridge_node(app, rows[i].item)->text;
        const size_t length = strlen(name);
        bool painted = false;
        for (size_t n = 0; n < draw.count; ++n) {
            if (draw.commands[n].kind != CUI_DRAW_TEXT)
                continue;
            const cui_str text = draw.commands[n].payload.legacy.text;
            painted |= text.length == length && !memcmp(text.data, name, length);
        }
        const double end = cui_virtual_offset(inbox->virtual_list, i + 1);
        if (mounted && end > offset + 20 && end <= total - before.height) {
            assert(painted);
            ++newly_visible;
        }
        if (!mounted)
            assert(!painted);
    }
    assert(newly_visible > 0);

    cui_bridge_event_ex event;
    char text[128];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == list.slot);
    assert(event.value == offset);
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot);
    assert(!strcmp(text, "Reply"));
    empty(app);

    const cui_id first_mounted =
        cui_virtual_item_id(inbox->id, bridge_node(app, rows[window.begin].item)->id);
    const cui_id outside_window =
        cui_virtual_item_id(inbox->id, bridge_node(app, rows[window.begin - 1].item)->id);
    assert(cui_accessibility_action_supported(app->ui, first_mounted,
                                              CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    assert(!cui_accessibility_action_supported(app->ui, outside_window,
                                               CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));

    app->nodes[list.slot].virtual_state.scroll.dragging_y = true;
    app->height = app->height - after.height + 8;
    assert(cui_bridge_queue_text(app, reply + strlen("Reply")) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(cui_bridge_node_bounds(app, list, &row) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_virtual_list_item_bounds(app, list, rows[39].item, &row) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bounds(app->ui, cui_scrollbar_id(inbox->id, true)).h == 0);
    assert(!inbox->virtual_state.scroll.dragging_y && inbox->virtual_state.scroll.y == offset);
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot);
    empty(app);
    assert(cui_edit_select(edit->edit, strlen("Reply"), strlen(reply)) == CUI_EDIT_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_BACKSPACE, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    const cui_bridge_rect reopened = bounds(app, list);
    assert(reopened.height == 8 && inbox->virtual_state.last_viewport.height == reopened.height);
    assert(cui_bounds(app->ui, cui_scrollbar_id(inbox->id, true)).h == reopened.height);
    assert(inbox->virtual_state.scroll.y == offset && cui_focused(app->ui) == edit->id);
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(text, "Reply"));
    empty(app);

    assert(cui_bridge_set_text(app, editor, reply) == CUI_BRIDGE_OK);
    app->height = options.height;
    step_width(app, options.width);
    assert(bounds(app, list).height == before.height && cui_focused(app->ui) == edit->id);
    assert(inbox->virtual_state.scroll.y == offset);
    empty(app);

    assert(
        cui_queue_accessibility_action(app->ui, first_mounted, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    step_width(app, options.width);
    empty(app);
    step_width(app, options.width);
    assert(inbox->virtual_state.scroll.y == cui_virtual_offset(inbox->virtual_list, window.begin));
    assert(cui_bridge_virtual_list_item_bounds(app, list, rows[window.begin].item, &row) ==
           CUI_BRIDGE_OK);
    assert(fabsf(row.y - bounds(app, list).y) < .02f && cui_focused(app->ui) == edit->id);
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == list.slot);
    assert(event.value == inbox->virtual_state.scroll.y);
    empty(app);
    cui_bridge_destroy(app);
}

static void trailing_textarea_repaints_document_links(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 544,
                                        .height = 440};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node view = add(app, root, CUI_BRIDGE_TEXT_VIEW, "Report");
    const cui_bridge_node editor = add(app, root, CUI_BRIDGE_TEXTAREA, "Reply");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Footer");
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .width = -1,
                                                  .min_rows = 1,
                                                  .max_rows = 5,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1};
    assert(cui_bridge_set_gap(app, root, 7) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, view, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 32) == CUI_BRIDGE_OK);
    assert(cui_bridge_textarea_configure_layout_v1(app, editor, &layout) == CUI_BRIDGE_OK);
    const char *reply = "Reply\nFirst note\nSecond note\nThird note";
    assert(cui_bridge_set_text(app, editor, reply) == CUI_BRIDGE_OK);
    char markdown[1024] = "";
    size_t used = 0;
    for (unsigned i = 0; i < 24; ++i) {
        const int added =
            snprintf(markdown + used, sizeof markdown - used, "[Report%02u](/report/%u)\n\n", i, i);
        assert(added > 0 && (size_t)added < sizeof markdown - used);
        used += (size_t)added;
    }
    assert(cui_bridge_set_text(app, view, markdown) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text_view_format(app, view, CUI_TEXT_VIEW_MARKDOWN) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    empty(app);

    const cui_bridge_rect before = bounds(app, view);
    const cui_bridge_node_record *edit = bridge_node(app, editor);
    assert(cui_edit_select(edit->edit, strlen("Reply"), strlen(reply)) == CUI_EDIT_OK);
    cui_focus(app->ui, edit->id);
    assert(cui_bridge_queue_scroll(app, before.x + 24, before.y + 24, 0, -100) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_BACKSPACE, 0, 0) ==
           CUI_BRIDGE_OK);
    const cui_frame_v2_options frame = {
        .size = sizeof frame,
        .support = {.size = sizeof(cui_draw_v2_support),
                    .abi_version = CUI_DRAW_ABI_V2,
                    .background_output = CUI_BACKGROUND_OUTPUT_SRGBA8_CENTER_V1,
                    .max_commands = 1024}};
    cui_draw_list_v2 draw;
    assert(cui_bridge_step_draw_v2(app, .016f, &frame, &draw) == CUI_BRIDGE_OK);
    const cui_bridge_node_record *reading = bridge_node(app, view);
    const cui_text_view_state *s = &reading->text_view->state;
    const cui_bridge_rect after = bounds(app, view);
    const cui_id scroll = reading->id ^ UINT64_C(0x891dd9c052ad9f04);
    const cui_rect track = cui_bounds(app->ui, cui_scrollbar_id(scroll, true));
    assert(after.height > before.height && s->viewport.h == after.height);
    assert(fabsf(bounds(app, footer).y - app->height + 48) < .02f);
    assert(fabsf(track.h - after.height) < .02f);
    assert(fabsf(s->scroll.y - (s->height - after.height)) < .02f);
    size_t count, visible = 0, newly_visible = 0;
    const cui_semantic *nodes = cui_semantics(app->ui, &count);
    bool scroll_found = false, document_found = false;
    for (size_t i = 0; i < count; ++i) {
        if (nodes[i].id == scroll) {
            assert(nodes[i].details.scroll_y == s->scroll.y);
            assert(fabsf(nodes[i].details.scroll_max_y - (s->height - after.height)) < .02f);
            scroll_found = true;
        }
        if (nodes[i].id == reading->id) {
            assert(nodes[i].details.focusable && !nodes[i].tab_stop_disabled);
            document_found = true;
        }
    }
    assert(scroll_found && document_found);
    assert(s->block_count == 24);
    for (size_t j = 0; j < s->block_count; ++j) {
        const cui_text_view_block *block = &s->workspace.blocks[j];
        const float bottom = block->bounds.y + block->bounds.h;
        const bool expected = bottom > s->scroll.y && block->bounds.y < s->scroll.y + after.height;
        const char *name = s->workspace.rendered + block->text.begin;
        const size_t length = block->text.end - block->text.begin;
        assert(length == 8);
        bool linked = false;
        for (size_t i = 0; i < count; ++i)
            if (nodes[i].role == CUI_ROLE_LINK && nodes[i].name.length == length &&
                !memcmp(nodes[i].name.data, name, length))
                linked = true;
        assert(linked == expected);
        if (!expected)
            continue;
        bool painted = false;
        for (size_t i = 0; i < draw.count; ++i) {
            if (draw.commands[i].kind != CUI_DRAW_TEXT)
                continue;
            const cui_str text = draw.commands[i].payload.legacy.text;
            if (text.length == length && !memcmp(text.data, name, length))
                painted = true;
        }
        assert(painted);
        visible++;
        newly_visible += bottom <= s->height - before.height;
    }
    assert(newly_visible > 0 && visible > newly_visible && cui_focused(app->ui) == edit->id);
    cui_bridge_event_ex event;
    char text[64];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot);
    assert(!strcmp(text, "Reply"));
    empty(app);

    const float offset = s->scroll.y;
    assert(cui_bridge_text_view_select(app, view, 0, strlen("Report00")) == CUI_BRIDGE_OK);
    app->height = 32 + 2 * 7 + 32 + bounds(app, editor).height + 8;
    assert(cui_bridge_queue_text(app, reply + strlen("Reply")) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    cui_bridge_rect omitted;
    assert(cui_bridge_node_bounds(app, view, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bounds(app->ui, cui_scrollbar_id(scroll, true)).h == 0);
    nodes = cui_semantics(app->ui, &count);
    for (size_t i = 0; i < count; ++i)
        assert(nodes[i].id != scroll && nodes[i].id != reading->id &&
               nodes[i].role != CUI_ROLE_LINK);
    assert(s->scroll.y == offset && s->anchor == 0 && s->cursor == strlen("Report00"));
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(text, reply));
    empty(app);
    assert(cui_edit_select(edit->edit, strlen("Reply"), strlen(reply)) == CUI_EDIT_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_BACKSPACE, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    const cui_bridge_rect reopened = bounds(app, view);
    assert(reopened.height == 8 && s->viewport.h == reopened.height);
    assert(cui_bounds(app->ui, cui_scrollbar_id(scroll, true)).h == reopened.height);
    assert(s->scroll.y == offset && s->anchor == 0 && s->cursor == strlen("Report00"));
    assert(cui_focused(app->ui) == edit->id);
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(text, "Reply"));
    empty(app);

    app->height = options.height;
    step_width(app, options.width);
    assert(bounds(app, view).height > 0 && s->scroll.y == offset &&
           cui_focused(app->ui) == edit->id);
    empty(app);
    cui_bridge_destroy(app);
}

static void stacked_editor_reserves_workspace_height(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 672,
                                        .height = 500};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Workspace");
    const cui_bridge_node rail = add(app, root, CUI_BRIDGE_COLUMN, "Navigation");
    const cui_bridge_node page = add(app, root, CUI_BRIDGE_COLUMN, "Report");
    const cui_bridge_node header = add(app, page, CUI_BRIDGE_ROW, "Responsive editor");
    const cui_bridge_node draft = add(app, header, CUI_BRIDGE_COLUMN, "Draft pane");
    const cui_bridge_node editor = add(app, draft, CUI_BRIDGE_TEXTAREA, "Draft");
    const cui_bridge_node metadata = add(app, header, CUI_BRIDGE_COLUMN, "Metadata pane");
    const cui_bridge_node field = add(app, metadata, CUI_BRIDGE_INPUT, "Ticket number");
    const cui_bridge_node document = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Preview");
    const cui_bridge_node footer = add(app, page, CUI_BRIDGE_ROW, "Footer");
    const float rail_width = 144, rail_gap = 8, pane_gap = 12, page_gap = 7;
    const cui_bridge_responsive_pane_v1 panes[] = {
        {.pane = draft, .minimum = 260, .grow = 1},
        {.pane = metadata, .minimum = 142},
    };
    const cui_bridge_container_layout_v1 padding = {
        .struct_size = sizeof padding,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_left = 7,
        .padding_right = 11,
        .padding_top = 5,
        .padding_bottom = 6,
    };
    const cui_bridge_textarea_layout_v1 textarea = {
        .struct_size = sizeof textarea,
        .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
        .width = -1,
        .min_rows = 1,
        .max_rows = 12,
        .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
    };
    const cui_bridge_input_layout_v1 input = {.struct_size = sizeof input,
                                              .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1,
                                              .width = -1,
                                              .height = 76};
    const char *initial = "Review access and account settings before sending the report.";
    const char *addition = "\nUpdate the checklist\nConfirm access\nSend the final report";
    assert(cui_bridge_set_visual_size(app, rail, rail_width, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, page, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, header, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 32) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, rail_gap) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, page, page_gap) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, header, pane_gap) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_container_layout_v1(app, header, &padding) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_responsive_panes_v1(app, header, panes, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_textarea_configure_layout_v1(app, editor, &textarea) == CUI_BRIDGE_OK);
    assert(cui_bridge_input_configure_layout_v1(app, field, &input) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, editor, initial) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document, "Workspace report") == CUI_BRIDGE_OK);
    const cui_bridge_node_record *edit = bridge_node(app, editor);
    const float widths[] = {672, 590, 380, 672};
    float previous_height = 0;
    for (unsigned i = 0; i < sizeof widths / sizeof widths[0]; ++i) {
        const bool stacked = i == 1 || i == 2;
        if (i == 1) {
            cui_focus(app->ui, edit->id);
            assert(cui_edit_select(edit->edit, strlen(initial), strlen(initial)) == CUI_EDIT_OK);
            assert(cui_bridge_queue_text(app, addition) == CUI_BRIDGE_OK);
        }
        step_width(app, widths[i]);
        const cui_bridge_rect area = bounds(app, header), notes = bounds(app, editor);
        const cui_bridge_rect ticket = bounds(app, field), preview = bounds(app, document);
        const cui_bridge_rect bottom = bounds(app, footer);
        const float page_width = widths[i] - 32 - rail_width - rail_gap;
        const float inner_width = page_width - padding.padding_left - padding.padding_right;
        const float vertical_pad = padding.padding_top + padding.padding_bottom;
        const float ticket_width = stacked ? inner_width : panes[1].minimum;
        assert(area.width == page_width && notes.x == area.x + padding.padding_left &&
               notes.y == area.y + padding.padding_top);
        assert(notes.width == (stacked ? inner_width : inner_width - ticket_width - pane_gap));
        assert(ticket.width == ticket_width && ticket.height == input.height);
        if (stacked) {
            assert(ticket.x == notes.x && ticket.y == notes.y + notes.height + pane_gap);
            assert(area.height == notes.height + pane_gap + ticket.height + vertical_pad);
        } else {
            assert(ticket.x == notes.x + notes.width + pane_gap && ticket.y == notes.y);
            assert(area.height == fmaxf(notes.height, ticket.height) + vertical_pad);
        }
        assert(preview.y == area.y + area.height + page_gap && preview.height > 0);
        assert(bottom.y == preview.y + preview.height + page_gap &&
               bottom.y == options.height - 48);
        if (i == 0)
            assert(notes.height < ticket.height);
        else {
            assert(notes.height > ticket.height && cui_focused(app->ui) == edit->id);
            assert(i == 3 ? notes.height < previous_height : notes.height > previous_height);
        }
        previous_height = notes.height;
        if (i == 1) {
            cui_bridge_event_ex event;
            char text[160];
            uint32_t needed;
            assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) ==
                   CUI_BRIDGE_OK);
            assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot);
            assert(strcmp(text + strlen(initial), addition) == 0);
        }
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void workspace_fills_the_changing_window_height(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 800,
                                        .height = 760,
                                        .max_nodes = 32};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root");
    const cui_bridge_node header = add(app, root, CUI_BRIDGE_ROW, "Header");
    const cui_bridge_node workspace = add(app, root, CUI_BRIDGE_ROW, "Workspace");
    const cui_bridge_node dock = add(app, workspace, CUI_BRIDGE_DOCK, "Project panels");
    const cui_bridge_node first = add(app, dock, CUI_BRIDGE_ITEM, "Overview");
    const cui_bridge_node second = add(app, dock, CUI_BRIDGE_ITEM, "Changes");
    const cui_bridge_node side = add(app, workspace, CUI_BRIDGE_COLUMN, "Actions");
    const cui_bridge_node action = add(app, side, CUI_BRIDGE_BUTTON, "Publish");
    const cui_bridge_node preview = add(app, root, CUI_BRIDGE_COLUMN, "Preview");
    const cui_bridge_node label = add(app, preview, CUI_BRIDGE_LABEL, "No preview selected");
    const cui_bridge_node footer = add(app, root, CUI_BRIDGE_ROW, "Status");
    const cui_bridge_container_layout_v1 padding = {
        .struct_size = sizeof padding,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_left = 8,
        .padding_right = 10,
        .padding_top = 9,
        .padding_bottom = 11,
    };
    assert(cui_bridge_set_gap(app, root, 10) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, workspace, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_container_layout_v1(app, workspace, &padding) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, header, -1, 44) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 34) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, workspace, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, dock, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, side, 138, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, preview, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, action, "Publish") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, label, "No preview selected") == CUI_BRIDGE_OK);
    const cui_id owner = bridge_node(app, dock)->id;
    const cui_id side_id = bridge_node(app, side)->id;
    const float reserved_height = 32 + 44 + 34 + 3 * 10;
    const float reserved_width = 32 + 18 + 12 + 138;
    step_width(app, options.width);
    const cui_rect initial_scene = cui_bounds(app->ui, owner);
    assert(initial_scene.h == (options.height - reserved_height) / 2 - 20);
    assert(initial_scene.w == options.width - reserved_width);
    assert(cui_bridge_dock_move_split(app, dock, second, first, 1, .4, 0) == CUI_BRIDGE_OK);
    const cui_dock *model = bridge_node(app, dock)->dock->model;
    const cui_id divider = cui_dock_resize_id(owner, model, cui_dock_root(model));
    char saved[1024], current[1024];
    uint32_t required;
    assert(cui_bridge_dock_serialize(app, dock, saved, sizeof saved, &required) == CUI_BRIDGE_OK);
    float divider_y = 0, pointer_x = 0, pointer_y = 0;
    const cui_size windows[] = {{800, 760}, {632, 520}, {632, 140}, {800, 760}};
    for (size_t frame = 0; frame < sizeof windows / sizeof *windows; ++frame) {
        const float share = (windows[frame].height - reserved_height) / 2;
        app->height = windows[frame].height;
        step_width(app, windows[frame].width);
        const cui_rect group = cui_bounds(app->ui, bridge_node(app, workspace)->id);
        const cui_rect viewer = cui_bounds(app->ui, bridge_node(app, preview)->id);
        assert(group.h == share && viewer.h == share);
        assert(viewer.y == group.y + group.h + 10 &&
               bounds(app, footer).y == viewer.y + share + 10);
        const cui_rect scene = cui_bounds(app->ui, owner);
        if (share > 0) {
            assert(scene.h == share - 20 && scene.w == windows[frame].width - reserved_width);
            assert(cui_bounds(app->ui, side_id).h == scene.h);
            const cui_rect split = cui_bounds(app->ui, divider);
            assert(split.h > 0 && split.w == scene.w && split.y > scene.y);
            if (frame == 0)
                divider_y = split.y;
            else if (frame == 1) {
                assert(split.y < divider_y);
                pointer_x = split.x + split.w / 2;
                pointer_y = split.y + split.h / 2;
                assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, pointer_x,
                                                pointer_y) == CUI_BRIDGE_OK);
                step_width(app, windows[frame].width);
                assert(cui_pressed(app->ui, divider) && cui_focused(app->ui) == divider);
                assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, pointer_x,
                                                pointer_y + 24) == CUI_BRIDGE_OK);
            } else {
                assert(split.y == divider_y);
            }
        } else {
            assert(scene.h == 0 && cui_bounds(app->ui, side_id).h == 0);
            assert(!cui_pressed(app->ui, divider) && cui_focused(app->ui) != divider);
            assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, pointer_x,
                                            pointer_y + 24) == CUI_BRIDGE_OK);
        }
        assert(cui_bridge_dock_serialize(app, dock, current, sizeof current, &required) ==
               CUI_BRIDGE_OK);
        assert(!strcmp(saved, current));
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void resizable_changes(cui_bridge_app *app, cui_bridge_node left, cui_bridge_node right) {
    const cui_bridge_node nodes[] = {left, right};
    for (unsigned i = 0; i < 2; ++i) {
        cui_bridge_event_ex event;
        uint32_t required;
        char text[32];
        assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &required) ==
               CUI_BRIDGE_OK);
        assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == nodes[i].slot);
    }
}

static void resizable_fills_workspace_height(bool in_row) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 640,
                                        .height = 490};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node page = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Project");
    const cui_bridge_node header = add(app, page, CUI_BRIDGE_ROW, "Toolbar");
    const cui_bridge_node workspace = in_row ? add(app, page, CUI_BRIDGE_ROW, "Workspace") : page;
    const cui_bridge_node split = add(app, workspace, CUI_BRIDGE_RESIZABLE, "Project panes");
    const cui_bridge_node files = add(app, split, CUI_BRIDGE_ITEM, "Files");
    const cui_bridge_node detail = add(app, split, CUI_BRIDGE_ITEM, "Details");
    const cui_bridge_node footer = add(app, page, CUI_BRIDGE_ROW, "Status");
    const cui_bridge_node actions =
        in_row ? add(app, workspace, CUI_BRIDGE_COLUMN, "Actions") : (cui_bridge_node){0};
    assert(cui_bridge_set_gap(app, page, 10) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, header, -1, 44) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 34) == CUI_BRIDGE_OK);
    if (in_row) {
        assert(cui_bridge_set_gap(app, workspace, 12) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, workspace, -1, -1) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, actions, 108, -1) == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_set_visual_size(app, split, -1, -1) == CUI_BRIDGE_OK);
    const float reserved = 32 + 44 + 34 + 20;
    const cui_id split_id = bridge_node(app, split)->id;
    const cui_id divider = cui_resizable_handle_id(split_id, bridge_node(app, files)->id);
    for (unsigned i = 0; i < 2; ++i) {
        app->height = i == 0 ? options.height : 340;
        step_width(app, options.width);
        const cui_bridge_rect extent = bounds(app, split);
        cui_bridge_rect handle;
        assert(cui_bridge_resizable_handle_bounds(app, split, files, &handle) == CUI_BRIDGE_OK);
        assert(extent.width == options.width - 32 - (in_row ? 120 : 0));
        assert(extent.height == app->height - reserved);
        assert(extent.y == bounds(app, header).y + 44 + 10);
        assert(bounds(app, footer).y == extent.y + extent.height + 10);
        assert(bounds(app, files).height == extent.height);
        assert(bounds(app, detail).height == extent.height);
        assert(handle.y == extent.y && handle.height == extent.height);
        empty(app);
    }

    const cui_rect grip = cui_bounds(app->ui, divider);
    const float x = grip.x + grip.w / 2, y = grip.y + grip.h / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    cui_resizable_state *state = bridge_node(app, split)->resizable_state;
    assert(state && state->active_handle == divider && cui_focused(app->ui) == divider);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, x + 24, y) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(state->dragging);
    const float file_size = state->slots[0].size, detail_size = state->slots[1].size;
    resizable_changes(app, files, detail);
    empty(app);

    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, x + 70, y) == CUI_BRIDGE_OK);
    app->height = reserved;
    step_width(app, options.width);
    cui_bridge_rect handle;
    assert(cui_bridge_resizable_handle_bounds(app, split, files, &handle) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bounds(app->ui, split_id).h == 0 && cui_focused(app->ui) != divider);
    assert(!state->dragging && !state->active_handle);
    assert(state->slots[0].size == file_size && state->slots[1].size == detail_size);
    empty(app);

    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x + 70, y) == CUI_BRIDGE_OK);
    app->height = options.height;
    step_width(app, options.width);
    assert(bounds(app, split).height == options.height - reserved);
    assert(bounds(app, files).width == file_size && bounds(app, detail).width == detail_size);
    assert(!state->dragging && !state->active_handle);
    empty(app);

    if (in_row) {
        assert(cui_bridge_set_visual_size(app, workspace, -1, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, actions, 108, 80) == CUI_BRIDGE_OK);
    }
    const cui_bridge_node document = add(app, page, CUI_BRIDGE_TEXT_VIEW, "Notes");
    assert(cui_bridge_set_visual_size(app, document, -1, -1) == CUI_BRIDGE_OK);
    const float sizes[] = {120, 0, -1};
    for (unsigned i = 0; i < (in_row ? 3u : 2u); ++i) {
        assert(cui_bridge_set_visual_size(app, split, -1, sizes[i]) == CUI_BRIDGE_OK);
        step_width(app, options.width);
        const float split_height = i == 0 ? 120 : 160;
        assert(bounds(app, split).height == split_height);
        assert(bounds(app, document).height == options.height - reserved - 10 - split_height);
        empty(app);
    }
    if (in_row) {
        step_width(app, 152);
        assert(cui_bounds(app->ui, split_id).w == 0);
        assert(bounds(app, workspace).height == 80);
        assert(bounds(app, document).height == options.height - reserved - 10 - 80);
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void resizable_panel_fills_document(bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 960,
                                        .height = 520};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node page = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node split = add(app, page, CUI_BRIDGE_RESIZABLE, "Split");
    const cui_bridge_node nav = add(app, split, CUI_BRIDGE_ITEM, "Navigation");
    const cui_bridge_node pane = add(app, split, CUI_BRIDGE_ITEM, "Report");
    const cui_bridge_node content = nested ? add(app, pane, CUI_BRIDGE_COLUMN, "Body") : pane;
    const cui_bridge_node view = add(app, content, CUI_BRIDGE_TEXT_VIEW, "Document");
    const cui_bridge_node footer = add(app, content, CUI_BRIDGE_ROW, "Details");
    const float gap = nested ? 6 : 0;
    assert(cui_bridge_set_text(app, pane, "Release notes for the teams using the workspace") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, split, -1, -1) == CUI_BRIDGE_OK);
    if (nested) {
        assert(cui_bridge_set_visual_size(app, content, -1, -1) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, content, gap) == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_set_visual_size(app, view, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 24) == CUI_BRIDGE_OK);
    assert(cui_bridge_text_view_set_reflow_policy_v1(
               app, view, CUI_BRIDGE_TEXT_VIEW_REFLOW_KEEP_OFFSET_V1) == CUI_BRIDGE_OK);
    char markdown[2000] = "Release report\n\n";
    for (unsigned section = 0; section < 16; ++section)
        strcat(markdown, "Review changes to folder sharing and access in this release.\n\n");
    assert(cui_bridge_set_text(app, view, markdown) == CUI_BRIDGE_OK);

    float title_height = 0;
    for (unsigned i = 0; i < 2; ++i) {
        app->height = i == 0 ? options.height : 390;
        step_width(app, i == 0 ? options.width : 480);
        const cui_bridge_rect panel = bounds(app, pane), document = bounds(app, view);
        const cui_bridge_rect details = bounds(app, footer);
        assert(document.x == panel.x && document.width == panel.width);
        assert(document.y > panel.y && document.height > 160);
        assert(document.y + document.height + gap == details.y);
        assert(details.y + details.height == panel.y + panel.height);
        if (i == 0)
            title_height = document.y - panel.y;
        else {
            assert(document.y - panel.y > title_height);
            resizable_changes(app, nav, pane);
        }
        empty(app);
    }
    const float narrow_height = app->height, narrow_width = app->width;
    const cui_bridge_rect document = bounds(app, view);
    const cui_bridge_node_record *record = bridge_node(app, view);
    const cui_text_view_state *state = &record->text_view->state;
    assert(cui_bridge_text_view_select(app, view, 0, 7) == CUI_BRIDGE_OK);
    cui_focus(app->ui, record->id);
    assert(cui_bridge_queue_scroll(app, document.x + 24, document.y + 24, 0, -7) == CUI_BRIDGE_OK);
    step_width(app, narrow_width);
    const float offset = state->scroll.y;
    assert(offset > 0 && cui_focused(app->ui) == record->id);
    empty(app);

    assert(cui_bridge_queue_scroll(app, document.x + 24, document.y + 24, 0, -2) == CUI_BRIDGE_OK);
    app->height = narrow_height - document.height;
    step_width(app, narrow_width);
    cui_bridge_rect omitted;
    assert(cui_bridge_node_bounds(app, view, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_focused(app->ui) != record->id);
    assert(state->scroll.y == offset && state->anchor == 0 && state->cursor == 7);
    empty(app);
    app->height = narrow_height;
    step_width(app, narrow_width);
    assert(bounds(app, view).height == document.height);
    assert(state->scroll.y == offset && state->anchor == 0 && state->cursor == 7);
    empty(app);

    cui_bridge_rect divider;
    assert(cui_bridge_resizable_handle_bounds(app, split, nav, &divider) == CUI_BRIDGE_OK);
    const float x = divider.x + divider.width / 2, y = divider.y + divider.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    step_width(app, narrow_width);
    const cui_resizable_state *split_state = bridge_node(app, split)->resizable_state;
    assert(split_state->active_handle ==
           cui_resizable_handle_id(bridge_node(app, split)->id, bridge_node(app, nav)->id));
    empty(app);
    const float target = document.x + 40;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, target, y) == CUI_BRIDGE_OK);
    step_width(app, narrow_width);
    const cui_bridge_rect moved = bounds(app, view), details = bounds(app, footer);
    const cui_bridge_rect panel = bounds(app, pane);
    assert(moved.width == document.width - 40 && moved.x == target && moved.x == panel.x);
    assert(moved.y + moved.height + gap == details.y);
    assert(details.y + details.height == panel.y + panel.height);
    resizable_changes(app, nav, pane);
    empty(app);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, target, y) == CUI_BRIDGE_OK);
    step_width(app, narrow_width);
    empty(app);
    cui_bridge_destroy(app);
}

static void resizable_fits_around_a_trailing_editor(bool nested) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 620,
                                        .height = 540};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node split = add(app, root, CUI_BRIDGE_RESIZABLE, "Project panes");
    const cui_bridge_node nav = add(app, split, CUI_BRIDGE_ITEM, "Files");
    const cui_bridge_node filter = add(app, nav, CUI_BRIDGE_SELECT, "Filter files");
    const cui_bridge_node all = add(app, filter, CUI_BRIDGE_ITEM, "All files");
    add(app, filter, CUI_BRIDGE_ITEM, "Modified");
    assert(cui_bridge_set_selected(app, filter, all) == CUI_BRIDGE_OK);
    const cui_bridge_node detail = add(app, split, CUI_BRIDGE_ITEM, "Release report");
    const cui_bridge_node body = nested ? add(app, detail, CUI_BRIDGE_COLUMN, "Report") : detail;
    const cui_bridge_node view = add(app, body, CUI_BRIDGE_TEXT_VIEW, "Document");
    const cui_bridge_node report_status = add(app, body, CUI_BRIDGE_ROW, "Report status");
    const cui_bridge_node editor = add(app, root, CUI_BRIDGE_TEXTAREA, "Release notes");
    const cui_bridge_node actions = add(app, root, CUI_BRIDGE_ROW, "Page actions");

    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, split, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, view, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, report_status, -1, 24) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, actions, -1, 32) == CUI_BRIDGE_OK);
    const float gap = nested ? 6 : 0;
    if (nested) {
        assert(cui_bridge_set_visual_size(app, body, -1, -1) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, body, gap) == CUI_BRIDGE_OK);
    }
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .width = -1,
                                                  .min_rows = 1,
                                                  .max_rows = 6,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1};
    assert(cui_bridge_textarea_configure_layout_v1(app, editor, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, editor, "Notes") == CUI_BRIDGE_OK);
    char markdown[1800] = "Release report\n\n";
    for (unsigned i = 0; i < 18; ++i)
        strcat(markdown, "A workspace with shared reporting and open release issues.\n\n");
    assert(cui_bridge_set_text(app, view, markdown) == CUI_BRIDGE_OK);
    assert(cui_bridge_text_view_set_reflow_policy_v1(
               app, view, CUI_BRIDGE_TEXT_VIEW_REFLOW_KEEP_OFFSET_V1) == CUI_BRIDGE_OK);

    step_width(app, options.width);
    step_width(app, options.width);
    const cui_bridge_rect previous_split = bounds(app, split), previous_view = bounds(app, view);
    const float previous_editor = bounds(app, editor).height;
    cui_bridge_node_record *document = &app->nodes[view.slot], *edit = &app->nodes[editor.slot];
    cui_text_view_state *state = &document->text_view->state;
    assert(cui_bridge_text_view_select(app, view, 0, 7) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_scroll(app, previous_view.x + 22, previous_view.y + 22, 0, -5) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    const float offset = state->scroll.y;
    assert(offset > 0);
    empty(app);

    const char notes[] = "Notes\nDesign\nReview\nRelease";
    cui_focus(app->ui, edit->id);
    assert(cui_edit_select(edit->edit, 5, 5) == CUI_EDIT_OK);
    assert(cui_bridge_queue_text(app, notes + 5) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const float delta = bounds(app, editor).height - previous_editor;
    const cui_bridge_rect resized = bounds(app, split), resized_view = bounds(app, view);
    cui_bridge_rect handle;
    assert(delta > 0 && fabsf(resized.height - previous_split.height + delta) < .02f);
    assert(bounds(app, nav).height == resized.height &&
           bounds(app, detail).height == resized.height);
    assert(cui_bridge_resizable_handle_bounds(app, split, nav, &handle) == CUI_BRIDGE_OK);
    assert(handle.y == resized.y && handle.height == resized.height);
    assert(fabsf(previous_view.height - resized_view.height - delta) < .02f);
    const cui_bridge_rect status_row = bounds(app, report_status);
    assert(resized_view.y + resized_view.height + gap == status_row.y);
    assert(status_row.y + status_row.height == resized.y + resized.height);
    assert(state->scroll.y == offset && state->anchor == 0 && state->cursor == 7);
    assert(bounds(app, actions).y == app->height - 48 && cui_focused(app->ui) == edit->id);
    cui_bridge_event_ex event;
    char payload[64];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(payload, notes));
    empty(app);

    const float x = handle.x + handle.width / 2, y = handle.y + 14;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    cui_resizable_state *split_state = bridge_node(app, split)->resizable_state;
    const cui_id divider =
        cui_resizable_handle_id(bridge_node(app, split)->id, bridge_node(app, nav)->id);
    assert(split_state->active_handle == divider && cui_focused(app->ui) == divider);
    const float left_width = split_state->slots[0].size;
    app->height = options.height - resized.height - 1;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, x + 30, y) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    cui_bridge_rect missing;
    assert(cui_bridge_node_bounds(app, split, &missing) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_bounds(app, view, &missing) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_resizable_handle_bounds(app, split, nav, &missing) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(!split_state->active_handle && !split_state->dragging &&
           cui_focused(app->ui) != divider);
    assert(split_state->slots[0].size == left_width && state->scroll.y == offset);
    empty(app);

    app->height = options.height;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x + 30, y) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(bounds(app, view).height == resized_view.height && bounds(app, nav).width == left_width);
    assert(state->scroll.y == offset && state->anchor == 0 && state->cursor == 7);
    empty(app);

    /* Withdraw the split while a pane owns an open popup. */
    assert(cui_bridge_set_text(app, editor, "Notes") == CUI_BRIDGE_OK);
    app->height = options.height - resized.height;
    step_width(app, options.width);
    assert(bounds(app, split).height > 0);
    const cui_bridge_rect trigger = bounds(app, filter);
    const float trigger_x = trigger.x + trigger.width / 2;
    const float trigger_y = trigger.y + trigger.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, trigger_x, trigger_y) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, trigger_x, trigger_y) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    cui_overlay *overlay = bridge_popup_overlay(&app->nodes[filter.slot]);
    assert(overlay->open && cui_bounds(app->ui, overlay->id).h > 0);
    const cui_id popup = overlay->id;
    const float small_height = app->height;
    app->height = options.height - resized.height - 1;
    assert(cui_bridge_set_text(app, editor, notes) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(cui_bridge_node_bounds(app, split, &missing) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bounds(app->ui, popup).h == 0 && !overlay->open);
    empty(app);

    /* The committed layout can also disappear and return in the same frames
     * that text input changes the sibling's height. */
    assert(cui_bridge_set_text(app, editor, "Notes") == CUI_BRIDGE_OK);
    app->height = small_height;
    step_width(app, options.width);
    assert(bounds(app, split).height > 0);
    cui_focus(app->ui, edit->id);
    assert(cui_edit_select(edit->edit, 5, 5) == CUI_EDIT_OK);
    assert(cui_bridge_queue_text(app, notes + 5) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(cui_bridge_node_bounds(app, split, &missing) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(payload, notes));
    empty(app);
    assert(cui_edit_select(edit->edit, 5, strlen(notes)) == CUI_EDIT_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_DELETE, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(bounds(app, split).height > 0 && bounds(app, actions).y == app->height - 48);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(payload, "Notes"));
    cui_bridge_node selected;
    assert(cui_bridge_get_selected(app, filter, &selected) == CUI_BRIDGE_OK);
    assert(selected.slot == all.slot && selected.generation == all.generation);
    empty(app);
    cui_bridge_destroy(app);
}

static void row_panes_fit_around_a_trailing_editor(bool shared) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 620,
                                        .height = 440};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node row = add(app, root, CUI_BRIDGE_ROW, "Review panels");
    const cui_bridge_node report = add(app, row, CUI_BRIDGE_TEXT_VIEW, "Report");
    const cui_bridge_node side = add(app, row, CUI_BRIDGE_COLUMN, "Reference");
    const cui_bridge_node history = add(app, side, CUI_BRIDGE_TEXT_VIEW, "History");
    const cui_bridge_node footer = add(app, side, CUI_BRIDGE_ROW, "Reference actions");
    const cui_bridge_node action = add(app, footer, CUI_BRIDGE_BUTTON, "Refresh");
    const cui_bridge_node editor = add(app, root, CUI_BRIDGE_TEXTAREA, "Review notes");

    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, side, 4) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, row, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, report, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, side, shared ? -1 : 180, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, history, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 36) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, action, "Refresh") == CUI_BRIDGE_OK);
    const cui_bridge_container_layout_v1 padding = {.struct_size = sizeof padding,
                                                    .schema_version = 1,
                                                    .padding_left = 6,
                                                    .padding_right = 10,
                                                    .padding_top = 4,
                                                    .padding_bottom = 8};
    assert(cui_bridge_set_container_layout_v1(app, row, &padding) == CUI_BRIDGE_OK);
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .width = -1,
                                                  .min_rows = 1,
                                                  .max_rows = 6,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1};
    assert(cui_bridge_textarea_configure_layout_v1(app, editor, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, editor, "Review") == CUI_BRIDGE_OK);
    char document[1400] = "Planning\n\n";
    for (unsigned i = 0; i < 18; ++i)
        strcat(document, "Changes reviewed ahead of the scheduled milestone.\n\n");
    assert(cui_bridge_set_text(app, report, document) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, history, document) == CUI_BRIDGE_OK);
    assert(cui_bridge_text_view_set_reflow_policy_v1(
               app, report, CUI_BRIDGE_TEXT_VIEW_REFLOW_KEEP_OFFSET_V1) == CUI_BRIDGE_OK);

    step_width(app, options.width);
    const cui_bridge_rect before = bounds(app, row);
    const float initial_editor = bounds(app, editor).height;
    const cui_bridge_rect initial_report = bounds(app, report);
    const cui_bridge_rect initial_history = bounds(app, history);
    assert(initial_report.height == before.height - 12);
    assert(initial_history.height == before.height - 12 - 40);
    const float side_width = shared ? (before.width - 28) / 2 : 180;
    assert(initial_report.width == before.width - side_width - 28);
    assert(initial_history.width == side_width);
    cui_text_view_state *view = &bridge_node(app, report)->text_view->state;
    assert(cui_bridge_text_view_select(app, report, 0, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_scroll(app, initial_report.x + 16, initial_report.y + 16, 0, -5) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    const float scroll = view->scroll.y;
    assert(scroll > 0);
    empty(app);

    cui_bridge_node_record *edit = bridge_node(app, editor);
    cui_focus(app->ui, edit->id);
    assert(cui_edit_select(edit->edit, 6, 6) == CUI_EDIT_OK);
    const char additional_rows[] = "\nDesign\nReview\nRelease";
    assert(cui_bridge_queue_text(app, additional_rows) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const float delta = bounds(app, editor).height - initial_editor;
    const cui_bridge_rect resized = bounds(app, row), body = bounds(app, history);
    assert(delta > 0 && fabsf(resized.height - before.height + delta) < .02f);
    assert(fabsf(bounds(app, report).height - initial_report.height + delta) < .02f);
    assert(fabsf(body.height - initial_history.height + delta) < .02f);
    assert(body.y + body.height + 4 == bounds(app, footer).y);
    assert(bounds(app, footer).y + 36 == resized.y + resized.height - 8);
    assert(view->viewport.h == bounds(app, report).height);
    assert(view->scroll.y == scroll && view->anchor == 0 && view->cursor == 8);
    assert(bridge_node(app, history)->text_view->state.viewport.h == body.height);
    cui_bridge_event_ex event;
    char payload[64];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(payload, "Review\nDesign\nReview\nRelease"));
    empty(app);

    const cui_id action_id = bridge_node(app, action)->id;
    const cui_bridge_rect button = bounds(app, action);
    const float x = button.x + button.width / 2, y = button.y + button.height / 2;
    cui_focus(app->ui, action_id);
    app->height = options.height - resized.height;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    step_width(app, options.width);
    cui_bridge_rect missing;
    assert(cui_bridge_node_bounds(app, action, &missing) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_bounds(app, report, &missing) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_bounds(app, history, &missing) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_focused(app->ui) != action_id && view->scroll.y == scroll);
    empty(app);

    app->height = options.height;
    step_width(app, options.width - 80);
    const float new_side_width = shared ? side_width - 40 : side_width;
    assert(bounds(app, history).width == new_side_width);
    assert(view->viewport.w == initial_report.width - (shared ? 40 : 80));
    assert(bounds(app, history).height == body.height);
    assert(view->scroll.y == scroll && view->anchor == 0 && view->cursor == 8);
    const cui_bridge_rect restored = bounds(app, action);
    const float restored_x = restored.x + restored.width / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, restored_x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, restored_x, y) == CUI_BRIDGE_OK);
    step_width(app, options.width - 80);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == action.slot);
    empty(app);
    cui_bridge_destroy(app);
}

static void responsive_group_fits_around_a_trailing_editor(bool start_stacked) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 680,
                                        .height = 510};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node group = add(app, root, CUI_BRIDGE_ROW, "Review panes");
    const cui_bridge_node left = add(app, group, CUI_BRIDGE_COLUMN, "Report");
    const cui_bridge_node right = add(app, group, CUI_BRIDGE_COLUMN, "History");
    const cui_bridge_node report = add(app, left, CUI_BRIDGE_TEXT_VIEW, "Report document");
    const cui_bridge_node history = add(app, right, CUI_BRIDGE_TEXT_VIEW, "History document");
    const cui_bridge_node footer = add(app, right, CUI_BRIDGE_ROW, "History actions");
    const cui_bridge_node filter = add(app, footer, CUI_BRIDGE_SELECT, "Filter history");
    const cui_bridge_node all = add(app, filter, CUI_BRIDGE_ITEM, "All changes");
    add(app, filter, CUI_BRIDGE_ITEM, "Pending");
    assert(cui_bridge_set_selected(app, filter, all) == CUI_BRIDGE_OK);
    const cui_bridge_node editor = add(app, root, CUI_BRIDGE_TEXTAREA, "Review notes");
    const cui_bridge_node status_row = add(app, root, CUI_BRIDGE_ROW, "Status");
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, group, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, right, 4) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, group, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, left, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, right, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, report, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, history, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, footer, -1, 40) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, status_row, -1, 26) == CUI_BRIDGE_OK);
    const cui_bridge_responsive_pane_v1 panes[] = {
        {.pane = left, .minimum = 240, .grow = 1},
        {.pane = right, .minimum = 260, .grow = 2},
    };
    assert(cui_bridge_set_responsive_panes_v1(app, group, panes, 2) == CUI_BRIDGE_OK);
    const cui_bridge_container_layout_v1 padding = {.struct_size = sizeof padding,
                                                    .schema_version = 1,
                                                    .padding_left = 6,
                                                    .padding_right = 10,
                                                    .padding_top = 4,
                                                    .padding_bottom = 8};
    assert(cui_bridge_set_container_layout_v1(app, group, &padding) == CUI_BRIDGE_OK);
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .width = -1,
                                                  .min_rows = 1,
                                                  .max_rows = 6,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1};
    assert(cui_bridge_textarea_configure_layout_v1(app, editor, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, editor, "Review") == CUI_BRIDGE_OK);
    char document[1400] = "Planning\n\n";
    for (unsigned i = 0; i < 18; ++i)
        strcat(document, "Changes reviewed ahead of the scheduled milestone.\n\n");
    assert(cui_bridge_set_text(app, report, document) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, history, document) == CUI_BRIDGE_OK);
    assert(cui_bridge_text_view_set_reflow_policy_v1(
               app, report, CUI_BRIDGE_TEXT_VIEW_REFLOW_KEEP_OFFSET_V1) == CUI_BRIDGE_OK);
    const float narrow = 445, wide = options.width;
    const float width = start_stacked ? narrow : wide;
    step_width(app, width);
    const cui_bridge_rect initial = bounds(app, group);
    const float initial_editor = bounds(app, editor).height;
    const cui_bridge_rect initial_report = bounds(app, report);
    cui_text_view_state *state = &bridge_node(app, report)->text_view->state;
    assert(cui_bridge_text_view_select(app, report, 0, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_scroll(app, initial_report.x + 20, initial_report.y + 20, 0, -5) ==
           CUI_BRIDGE_OK);
    step_width(app, width);
    const float scroll = state->scroll.y;
    assert(scroll > 0);
    empty(app);

    cui_bridge_node_record *edit = bridge_node(app, editor);
    cui_focus(app->ui, edit->id);
    assert(cui_edit_select(edit->edit, 6, 6) == CUI_EDIT_OK);
    const char additional_rows[] = "\nDesign\nReview\nRelease";
    assert(cui_bridge_queue_text(app, additional_rows) == CUI_BRIDGE_OK);
    step_width(app, width);
    cui_bridge_rect resized = bounds(app, group);
    const float delta = bounds(app, editor).height - initial_editor;
    assert(delta > 0 && fabsf(resized.height - initial.height + delta) < .02f);
    cui_bridge_event_ex event;
    char payload[64];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(payload, "Review\nDesign\nReview\nRelease"));
    empty(app);

    for (unsigned i = 0; i < 3; ++i) {
        const bool stacked = i == 1 ? !start_stacked : start_stacked;
        const float previous_editor = bounds(app, editor).height;
        if (i == 1)
            assert(cui_bridge_queue_text(app, "\nPublish") == CUI_BRIDGE_OK);
        if (i)
            step_width(app, stacked ? narrow : wide);
        const cui_bridge_rect outer = bounds(app, group);
        if (i == 1) {
            const float added_height = bounds(app, editor).height - previous_editor;
            assert(added_height > 0 && fabsf(outer.height - resized.height + added_height) < .02f);
            resized = outer;
            assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed) ==
                   CUI_BRIDGE_OK);
            assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
                   !strcmp(payload, "Review\nDesign\nReview\nRelease\nPublish"));
        }
        const cui_bridge_rect a = bounds(app, left), b = bounds(app, right);
        const float pane_height = stacked ? (outer.height - 24) / 2 : outer.height - 12;
        assert(outer.height == resized.height &&
               outer.y + outer.height + 8 == bounds(app, editor).y);
        assert(a.x == outer.x + 6 && a.y == outer.y + 4);
        assert(a.height == pane_height && b.height == pane_height);
        if (stacked)
            assert(b.x == a.x && b.y == a.y + a.height + 12 && a.width == outer.width - 16 &&
                   b.width == a.width);
        else
            assert(b.x == a.x + a.width + 12 && b.y == a.y &&
                   a.width + b.width == outer.width - 28 && b.width > a.width);
        const cui_bridge_rect body = bounds(app, history), tools = bounds(app, footer);
        assert(bounds(app, report).height == a.height && state->viewport.h == a.height);
        assert(body.height == b.height - 44 && body.y + body.height + 4 == tools.y &&
               tools.y + 40 == b.y + b.height);
        assert(bridge_node(app, history)->text_view->state.viewport.h == body.height);
        assert(state->scroll.y == scroll && state->anchor == 0 && state->cursor == 8);
        assert(cui_focused(app->ui) == edit->id);
        empty(app);
    }

    const cui_bridge_rect trigger = bounds(app, filter);
    const float x = trigger.x + trigger.width / 2, y = trigger.y + trigger.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step_width(app, width);
    cui_overlay *popup = bridge_popup_overlay(bridge_node(app, filter));
    assert(popup->open && cui_bounds(app->ui, popup->id).h > 0);
    cui_bridge_rect missing;
    if (start_stacked) {
        /* The group can still have height when nothing fits between its
         * padding and gap. The folded panes must retire their own targets. */
        app->height = options.height - resized.height + 18;
        step_width(app, width);
        assert(bounds(app, group).height == 18);
        assert(cui_bridge_node_bounds(app, right, &missing) == CUI_BRIDGE_INVALID_STATE);
        assert(cui_bridge_node_bounds(app, filter, &missing) == CUI_BRIDGE_INVALID_STATE);
        assert(!popup->open && cui_bounds(app->ui, popup->id).h == 0);
        empty(app);
    }
    app->height = options.height - resized.height - 1;
    step_width(app, width);
    assert(cui_bridge_node_bounds(app, group, &missing) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_bounds(app, footer, &missing) == CUI_BRIDGE_INVALID_STATE);
    assert(!popup->open && cui_bounds(app->ui, popup->id).h == 0);
    empty(app);
    app->height = options.height;
    step_width(app, width);
    assert(bounds(app, group).height == resized.height && state->scroll.y == scroll);
    cui_bridge_node selected;
    assert(cui_bridge_get_selected(app, filter, &selected) == CUI_BRIDGE_OK);
    assert(selected.slot == all.slot && selected.generation == all.generation);
    empty(app);
    cui_bridge_destroy(app);
}

static void dock_fits_around_a_trailing_editor(unsigned splits, bool nary) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 680,
                                        .height = 470};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node dock = add(app, root, CUI_BRIDGE_DOCK, "Reports");
    const cui_bridge_node overview = add(app, dock, CUI_BRIDGE_ITEM, "Overview");
    const cui_bridge_node history = add(app, dock, CUI_BRIDGE_ITEM, "History");
    const cui_bridge_node activity = add(app, dock, CUI_BRIDGE_ITEM, "Activity");
    if (nary) {
        bridge_dock_owned *owned = bridge_node(app, dock)->dock;
        cui_dock_destroy(owned->model);
        owned->model = cui_dock_create_nary(
            (cui_dock_config){.node_capacity = 64, .panel_capacity = 64, .max_depth = 16});
        assert(owned->model);
    }
    cui_bridge_node toolbar;
    assert(cui_bridge_dock_panel_toolbar_create_v1(app, overview, "Tools", &toolbar) ==
           CUI_BRIDGE_OK);
    const cui_bridge_node refresh = add(app, toolbar, CUI_BRIDGE_BUTTON, "Refresh");
    assert(cui_bridge_set_text(app, refresh, "Refresh") == CUI_BRIDGE_OK);
    const cui_bridge_node body = add(app, overview, CUI_BRIDGE_BUTTON, "Add report");
    assert(cui_bridge_set_text(app, body, "Add report") == CUI_BRIDGE_OK);
    cui_bridge_node filter = {0}, all = {0};
    if (!splits) {
        filter = add(app, toolbar, CUI_BRIDGE_SELECT, "Filter reports");
        all = add(app, filter, CUI_BRIDGE_ITEM, "All reports");
        add(app, filter, CUI_BRIDGE_ITEM, "Drafts");
        assert(cui_bridge_set_selected(app, filter, all) == CUI_BRIDGE_OK);
    }
    const cui_bridge_node editor = add(app, root, CUI_BRIDGE_TEXTAREA, "Release notes");
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, dock, -1, -1) == CUI_BRIDGE_OK);
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .width = -1,
                                                  .min_rows = 1,
                                                  .max_rows = 6,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1};
    assert(cui_bridge_textarea_configure_layout_v1(app, editor, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, editor, "Review") == CUI_BRIDGE_OK);
    step_width(app, options.width);
    if (splits >= 1)
        assert(cui_bridge_dock_move_split(app, dock, history, overview, 0, .35, 0) ==
               CUI_BRIDGE_OK);
    if (splits >= 2)
        assert(cui_bridge_dock_move_split(app, dock, activity, overview, 0, .5, 0) ==
               CUI_BRIDGE_OK);
    if (splits)
        step_width(app, options.width);
    empty(app);

    const cui_id owner = bridge_node(app, dock)->id;
    const cui_id key = bridge_node(app, overview)->id;
    const cui_dock *model = bridge_node(app, dock)->dock->model;
    cui_dock_node leaf;
    assert(cui_dock_panel_find(model, key, &leaf, NULL));
    const cui_id group_id = cui_dock_group_id(owner, leaf);
    const cui_id divider = splits ? cui_dock_resize_id(owner, model, cui_dock_root(model)) : 0;
    const cui_rect previous = cui_bounds(app->ui, owner);
    const float editor_height = bounds(app, editor).height;
    const cui_bridge_rect button = bounds(app, refresh);
    char saved[2048], current[2048];
    uint32_t required;
    assert(cui_bridge_dock_serialize(app, dock, saved, sizeof saved, &required) == CUI_BRIDGE_OK);

    cui_bridge_node_record *edit = bridge_node(app, editor);
    cui_focus(app->ui, edit->id);
    assert(cui_edit_select(edit->edit, 6, 6) == CUI_EDIT_OK);
    assert(cui_bridge_queue_text(app, "\nDesign\nReview\nRelease") == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const float delta = bounds(app, editor).height - editor_height;
    const cui_rect scene = cui_bounds(app->ui, owner);
    assert(delta > 0 && fabsf(scene.h - previous.h + delta) < .02f);
    assert(scene.h == bounds(app, dock).height && scene.h == cui_bounds(app->ui, group_id).h);
    assert(bounds(app, refresh).y == button.y && bounds(app, refresh).height == button.height);
    if (divider)
        assert(cui_bounds(app->ui, divider).h == scene.h);
    assert(cui_bridge_dock_serialize(app, dock, current, sizeof current, &required) ==
           CUI_BRIDGE_OK);
    assert(!strcmp(saved, current));
    cui_bridge_event_ex event;
    char payload[64];
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &required) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(payload, "Review\nDesign\nReview\nRelease"));
    empty(app);

    if (filter.slot) {
        const cui_bridge_rect trigger = bounds(app, filter);
        const float x = trigger.x + trigger.width / 2, y = trigger.y + trigger.height / 2;
        assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
        assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
        step_width(app, options.width);
        cui_overlay *popup = bridge_popup_overlay(bridge_node(app, filter));
        assert(popup->open && cui_bounds(app->ui, popup->id).h > 0);
        app->height = options.height - scene.h + 36;
        step_width(app, options.width);
        assert(!popup->open && cui_bounds(app->ui, popup->id).h == 0);
        empty(app);
        app->height = options.height;
        step_width(app, options.width);
        cui_bridge_node selected;
        assert(cui_bridge_get_selected(app, filter, &selected) == CUI_BRIDGE_OK);
        assert(selected.slot == all.slot && selected.generation == all.generation);
    }

    const float bx = button.x + button.width / 2, by = button.y + button.height / 2;
    cui_focus(app->ui, bridge_node(app, refresh)->id);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, bx, by) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, bx, by) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    app->height = options.height - scene.h + 36;
    step_width(app, options.width);
    cui_bridge_rect missing;
    assert(cui_bounds(app->ui, owner).h == 36);
    assert(cui_bridge_dock_panel_bounds(app, dock, overview, &missing) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(app, refresh, &missing) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_bounds(app, body, &missing) == CUI_BRIDGE_INVALID_STATE);
    empty(app);

    app->height = options.height - scene.h;
    step_width(app, options.width);
    assert(cui_bridge_node_bounds(app, dock, &missing) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_dock_panel_bounds(app, dock, overview, &missing) == CUI_BRIDGE_INVALID_STATE);
    empty(app);
    app->height = options.height;
    step_width(app, options.width);
    assert(cui_bounds(app->ui, owner).h == scene.h);
    assert(bounds(app, refresh).x == button.x && bounds(app, refresh).y == button.y);
    if (divider)
        assert(cui_bounds(app->ui, divider).h == scene.h);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, bx, by) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, bx, by) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &required) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == refresh.slot);
    assert(cui_bridge_dock_serialize(app, dock, current, sizeof current, &required) ==
               CUI_BRIDGE_OK &&
           !strcmp(saved, current));
    empty(app);

    if (!splits) {
        assert(cui_bridge_dock_move_split(app, dock, history, overview, 1, .6, 0) == CUI_BRIDGE_OK);
        step_width(app, options.width);
        const cui_id stacked_divider = cui_dock_resize_id(owner, model, cui_dock_root(model));
        const cui_rect before = cui_bounds(app->ui, stacked_divider);
        assert(before.w > before.h && before.h > 0);
        cui_focus(app->ui, edit->id);
        assert(cui_edit_select(edit->edit, 28, 28) == CUI_EDIT_OK);
        assert(cui_bridge_queue_text(app, "\nPublish") == CUI_BRIDGE_OK);
        step_width(app, options.width);
        const float allocated = bounds(app, dock).height;
        assert(allocated < scene.h);
        assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &required) ==
               CUI_BRIDGE_OK);
        assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
               !strcmp(payload, "Review\nDesign\nReview\nRelease\nPublish"));
        assert(cui_bounds(app->ui, owner).h == allocated);
        assert(cui_bounds(app->ui, stacked_divider).y < before.y);
        empty(app);
    }
    cui_bridge_destroy(app);
}

static void assert_dock_split_layout(cui_context *ui, const cui_dock *model, cui_id owner,
                                     cui_dock_node node, cui_rect expected) {
    const cui_rect group = cui_bounds(ui, cui_dock_group_id(owner, node));
    assert(fabsf(group.x - expected.x) < .02f && fabsf(group.y - expected.y) < .02f &&
           fabsf(group.w - expected.w) < .02f && fabsf(group.h - expected.h) < .02f);
    cui_dock_node_info info;
    assert(cui_dock_node_get(model, node, &info));
    if (info.kind == CUI_DOCK_TABS)
        return;
    cui_dock_child_geometry children[5];
    size_t count;
    bool fit;
    assert(cui_dock_children_layout(model, node, expected, 0, NULL, NULL, children,
                                    sizeof children / sizeof children[0], &count,
                                    &fit) == CUI_DOCK_OK);
    const bool vertical = info.kind == CUI_DOCK_SPLIT_VERTICAL;
    float minimum = 0, all_minima = 0;
    for (size_t i = 0; i < count; i++)
        all_minima += children[i].minimum.height;
    for (size_t i = 0; i < count; i++) {
        assert_dock_split_layout(ui, model, owner, children[i].node, children[i].bounds);
        minimum += children[i].minimum.height;
        if (i + 1 == count || !vertical)
            continue;
        const cui_id handle = cui_dock_resize_id_at(owner, model, node, i);
        const cui_rect divider = cui_bounds(ui, handle);
        const float position = children[i + 1].bounds.y - expected.y;
        assert(divider.w == expected.w && fabsf(divider.y + 4 - group.y - position) < .02f);
        size_t n;
        const cui_semantic *snapshot = cui_semantics(ui, &n), *separator = NULL;
        for (size_t k = 0; k < n; k++)
            if (snapshot[k].id == handle)
                separator = &snapshot[k];
        if (divider.y >= group.y) {
            assert(separator && separator->role == CUI_ROLE_SEPARATOR);
            assert(fabsf(separator->value - position) < .02f);
            assert(fabsf(separator->details.minimum - (fit ? minimum : 0)) < .02f);
            const float maximum = expected.h - (fit ? all_minima - minimum : 0);
            assert(fabsf(separator->details.maximum - maximum) < .02f);
        }
    }
}

static void dock_projects_stacked_splits(bool nary) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 680,
                                        .height = 560};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node dock = add(app, root, CUI_BRIDGE_DOCK, "Stacked reports");
    const cui_bridge_node view = add(app, dock, CUI_BRIDGE_ITEM, "Overview");
    const cui_bridge_node events = add(app, dock, CUI_BRIDGE_ITEM, "Events");
    const cui_bridge_node reports = add(app, dock, CUI_BRIDGE_ITEM, "Reports");
    const cui_bridge_node history = add(app, dock, CUI_BRIDGE_ITEM, "History");
    const cui_bridge_node perf = add(app, dock, CUI_BRIDGE_ITEM, "Performance");
    bridge_dock_owned *owned = bridge_node(app, dock)->dock;
    if (nary) {
        cui_dock_destroy(owned->model);
        owned->model = cui_dock_create_nary(
            (cui_dock_config){.node_capacity = 64, .panel_capacity = 64, .max_depth = 16});
        assert(owned->model);
    }
    cui_dock *model = owned->model;
    const cui_bridge_node editor = add(app, root, CUI_BRIDGE_TEXTAREA, "Notes");
    assert(cui_bridge_set_visual_size(app, dock, -1, -1) == CUI_BRIDGE_OK);
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .width = -1,
                                                  .min_rows = 1,
                                                  .max_rows = 6,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1};
    assert(cui_bridge_textarea_configure_layout_v1(app, editor, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, editor, "Notes") == CUI_BRIDGE_OK);
    step_width(app, options.width);

    assert(cui_bridge_dock_move_split(app, dock, events, view, 1, .58, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_dock_move_split(app, dock, reports, view, 1, .54, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_dock_move_split(app, dock, history, events, 0, .42, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_dock_move_split(app, dock, perf, events, 1, .56, 0) == CUI_BRIDGE_OK);
    const cui_dock_node split = cui_dock_root(model);
    cui_dock_node_info info;
    assert(cui_dock_node_get(model, split, &info));
    assert(info.kind == CUI_DOCK_SPLIT_VERTICAL && info.child_count == (nary ? 3u : 2u));
    if (nary) {
        const cui_dock_slot_size slots[3] = {{true, 128}, {false, 0}, {false, 0}};
        assert(cui_dock_set_sizes(model, split, slots, 3) == CUI_DOCK_OK);
    }
    const cui_bridge_node leaves[] = {view, events, reports, history, perf};
    for (size_t i = 0; i < sizeof leaves / sizeof leaves[0]; i++) {
        cui_dock_node leaf;
        assert(cui_dock_panel_find(model, bridge_node(app, leaves[i])->id, &leaf, NULL));
        assert(cui_dock_set_minimum(model, leaf, 70 + 10 * i, 56 + 7 * i) == CUI_DOCK_OK);
    }
    step_width(app, options.width);
    const cui_id owner = bridge_node(app, dock)->id;
    const cui_rect initial = cui_bounds(app->ui, owner);
    assert_dock_split_layout(app->ui, model, owner, split, initial);
    char saved[2048], after[2048];
    uint32_t required;
    assert(cui_bridge_dock_serialize(app, dock, saved, sizeof saved, &required) == CUI_BRIDGE_OK);
    empty(app);

    cui_bridge_node_record *edit = bridge_node(app, editor);
    cui_focus(app->ui, edit->id);
    assert(cui_edit_select(edit->edit, 5, 5) == CUI_EDIT_OK);
    assert(cui_bridge_queue_text(app, "\nDesign\nReview\nRelease") == CUI_BRIDGE_OK);
    step_width(app, options.width);
    const cui_rect resized = cui_bounds(app->ui, owner);
    assert(resized.h < initial.h && resized.h == bounds(app, dock).height);
    assert_dock_split_layout(app->ui, model, owner, split, resized);
    assert(cui_bridge_dock_serialize(app, dock, after, sizeof after, &required) == CUI_BRIDGE_OK);
    assert(!strcmp(saved, after));
    cui_bridge_event_ex event;
    char payload[64];
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &required) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == editor.slot &&
           !strcmp(payload, "Notes\nDesign\nReview\nRelease"));
    empty(app);

    const cui_id first_divider = cui_dock_resize_id(owner, model, split);
    cui_rect handle = cui_bounds(app->ui, first_divider);
    assert(cui_accessibility_action_supported(app->ui, first_divider, CUI_ACCESSIBILITY_SET_VALUE));
    const cui_accessibility_set_value_v1 move = {.version = CUI_ACCESSIBILITY_NUMERIC_INPUT_V1,
                                                 .value = handle.y + 4 - resized.y + 13};
    assert(cui_queue_accessibility_set_value_v1(app->ui, first_divider, sizeof move, &move));
    step_width(app, options.width);
    handle = cui_bounds(app->ui, first_divider);
    assert(fabs(handle.y + 4 - resized.y - move.value) < .02f);
    assert_dock_split_layout(app->ui, model, owner, split, resized);
    assert(cui_bridge_dock_serialize(app, dock, saved, sizeof saved, &required) == CUI_BRIDGE_OK);
    assert(strcmp(saved, after));
    empty(app);

    app->height = 250;
    step_width(app, options.width);
    const cui_rect compressed = cui_bounds(app->ui, owner);
    assert(compressed.h > 0 && compressed.h < resized.h &&
           compressed.h == bounds(app, dock).height);
    assert_dock_split_layout(app->ui, model, owner, split, compressed);
    assert(cui_bridge_dock_serialize(app, dock, after, sizeof after, &required) == CUI_BRIDGE_OK);
    assert(!strcmp(saved, after));
    app->height = 50;
    step_width(app, options.width);
    cui_bridge_rect missing;
    assert(cui_bridge_node_bounds(app, dock, &missing) == CUI_BRIDGE_INVALID_STATE);
    assert(
        !cui_accessibility_action_supported(app->ui, first_divider, CUI_ACCESSIBILITY_SET_VALUE));

    app->height = options.height;
    step_width(app, options.width);
    assert_dock_split_layout(app->ui, model, owner, split, resized);
    assert(cui_bounds(app->ui, first_divider).y == handle.y);
    const float x = handle.x + handle.w / 2, y = handle.y + 4;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, x, y + 9) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y + 9) == CUI_BRIDGE_OK);
    step_width(app, options.width);
    assert(fabsf(cui_bounds(app->ui, first_divider).y - handle.y - 9) < .02f);
    assert_dock_split_layout(app->ui, model, owner, split, resized);
    assert(cui_bridge_dock_serialize(app, dock, after, sizeof after, &required) == CUI_BRIDGE_OK);
    assert(strcmp(saved, after));
    empty(app);
    cui_bridge_destroy(app);
}

int main(void) {
    responsive_group_fits_around_a_trailing_editor(false);
    responsive_group_fits_around_a_trailing_editor(true);
    dock_projects_stacked_splits(false);
    dock_projects_stacked_splits(true);
    dock_fits_around_a_trailing_editor(0, false);
    dock_fits_around_a_trailing_editor(1, false);
    dock_fits_around_a_trailing_editor(2, false);
    dock_fits_around_a_trailing_editor(2, true);
    row_panes_fit_around_a_trailing_editor(false);
    row_panes_fit_around_a_trailing_editor(true);
    resizable_panel_fills_document(false);
    resizable_fits_around_a_trailing_editor(false);
    resizable_fits_around_a_trailing_editor(true);
    resizable_panel_fills_document(true);
    resizable_fills_workspace_height(false);
    resizable_fills_workspace_height(true);
    wrapped_heading_reserves_workspace_height(false);
    wrapped_heading_reserves_workspace_height(true);
    fitting_heading_reserves_workspace_height(false);
    fitting_heading_reserves_workspace_height(true);
    input_reserves_workspace_height();
    alert_reserves_workspace_height(false, false);
    alert_reserves_workspace_height(true, false);
    alert_reserves_workspace_height(false, true);
    alert_reserves_workspace_height(true, true);
    empty_state_reserves_workspace_height(0, false, false);
    empty_state_reserves_workspace_height(220, false, true);
    empty_state_reserves_workspace_height(-1, false, false);
    empty_state_reserves_workspace_height(-1, true, true);
    group_box_reserves_workspace_height(false, 0, false);
    group_box_reserves_workspace_height(true, 176, false);
    group_box_reserves_workspace_height(false, -1, true);
    group_box_reserves_workspace_height(true, -1, true);
    form_reserves_workspace_height(false, false);
    form_reserves_workspace_height(true, true);
    popup_triggers_reserve_preview_height(false, false);
    popup_triggers_reserve_preview_height(false, true);
    popup_triggers_reserve_preview_height(true, false);
    popup_triggers_reserve_preview_height(true, true);
    color_picker_reserves_preview_height(false, false);
    color_picker_reserves_preview_height(false, true);
    color_picker_reserves_preview_height(true, false);
    color_picker_reserves_preview_height(true, true);
    date_picker_reserves_preview_height(CUI_BRIDGE_DATE_PICKER, false, false, false);
    date_picker_reserves_preview_height(CUI_BRIDGE_DATE_PICKER, true, true, false);
    date_picker_reserves_preview_height(CUI_BRIDGE_DATE_TIME_PICKER, false, true, false);
    date_picker_reserves_preview_height(CUI_BRIDGE_DATE_TIME_PICKER, true, false, false);
    date_picker_reserves_preview_height(CUI_BRIDGE_DATE_PICKER, false, false, true);
    date_picker_reserves_preview_height(CUI_BRIDGE_DATE_PICKER, true, true, true);
    calendar_reserves_grid_height(false, false);
    calendar_reserves_grid_height(true, false);
    calendar_reserves_grid_height(false, true);
    calendar_reserves_grid_height(true, true);
    media_header_reserves_preview_height(false, false);
    media_header_reserves_preview_height(false, true);
    media_header_reserves_preview_height(true, false);
    media_header_reserves_preview_height(true, true);
    status_captions_reserve_workspace(CUI_BRIDGE_MARKER, true, false);
    status_captions_reserve_workspace(CUI_BRIDGE_MARKER, false, true);
    status_captions_reserve_workspace(CUI_BRIDGE_SHIMMER, true, true);
    status_captions_reserve_workspace(CUI_BRIDGE_SHIMMER, false, false);
    passive_status_reserves_preview_height(false, false);
    passive_status_reserves_preview_height(false, true);
    passive_status_reserves_preview_height(true, true);
    choices_reserve_workspace_height(false, false, false);
    choices_reserve_workspace_height(true, false, true);
    choices_reserve_workspace_height(false, true, true);
    form_reserves_editing_height(false);
    form_reserves_editing_height(true);
    status_bar_reserves_workspace_height(false, false, false);
    status_bar_reserves_workspace_height(true, false, false);
    status_bar_reserves_workspace_height(false, true, false);
    status_bar_reserves_workspace_height(true, true, false);
    status_bar_reserves_workspace_height(false, false, true);
    status_bar_reserves_workspace_height(true, true, true);
    toolbar_reserves_workspace_height(false);
    toolbar_reserves_workspace_height(true);
    action_row_reserves_workspace_height(false, false, false);
    action_row_reserves_workspace_height(true, false, false);
    action_row_reserves_workspace_height(true, true, false);
    action_row_reserves_workspace_height(false, false, true);
    action_row_reserves_workspace_height(true, false, true);
    action_row_reserves_workspace_height(true, true, true);
    fitting_labels_share_space_beside_actions(CUI_BRIDGE_LABEL);
    fitting_labels_share_space_beside_actions(CUI_BRIDGE_BADGE);
    fitting_labels_share_space_beside_actions(CUI_BRIDGE_TAG);
    fitting_labels_share_space_beside_actions(CUI_BRIDGE_KBD);
    fitting_labels_share_space_beside_actions(CUI_BRIDGE_MARKER);
    fitting_labels_share_space_beside_actions(CUI_BRIDGE_SHIMMER);
    fitting_labels_share_space_beside_actions(CUI_BRIDGE_SPINNER);
    fitting_title_column_reserves_workspace_height(false);
    fitting_title_column_reserves_workspace_height(true);
    fitting_title_reserves_popup_control_widths();
    fitting_title_reserves_grouped_editor_width(CUI_BRIDGE_INPUT_GROUP);
    fitting_title_reserves_grouped_editor_width(CUI_BRIDGE_NUMBER_INPUT);
    stacked_header_reserves_workspace_height(false, false);
    stacked_header_reserves_workspace_height(true, false);
    stacked_header_reserves_workspace_height(true, true);
    fitting_column_reserves_workspace_height(false, 0, false);
    fitting_column_reserves_workspace_height(true, 116, false);
    fitting_column_reserves_workspace_height(true, -1, false);
    fitting_column_reserves_workspace_height(true, 0, false);
    fitting_column_reserves_workspace_height(false, 0, true);
    fitting_column_reserves_workspace_height(true, 0, true);
    wrapped_button_group_reserves_workspace_height(false, false);
    wrapped_button_group_reserves_workspace_height(true, false);
    wrapped_button_group_reserves_workspace_height(true, true);
    grouped_editors_reserve_workspace_height(false);
    grouped_editors_reserve_workspace_height(true);
    textarea_reserves_workspace_height(false, false, false);
    textarea_reserves_workspace_height(true, false, false);
    textarea_reserves_workspace_height(true, true, false);
    textarea_reserves_workspace_height(true, true, true);
    trailing_textarea_reserves_workspace_height(CUI_BRIDGE_TEXT_VIEW, false, -1);
    trailing_textarea_reserves_workspace_height(CUI_BRIDGE_SCROLLABLE, true, 184);
    trailing_textarea_reserves_workspace_height(CUI_BRIDGE_SCROLLABLE, true, -1);
    trailing_textarea_repaints_document_links();
    trailing_textarea_updates_virtual_window();
    trailing_editor_fits_scroll_axes(false, false);
    trailing_editor_fits_scroll_axes(true, false);
    trailing_editor_fits_scroll_axes(true, true);
    flow_scroll_applies_deferred_horizontal_input();
    horizontal_virtual_list_fits_above_editor(false);
    horizontal_virtual_list_fits_above_editor(true);
    stacked_panes_fit_around_a_trailing_editor(false);
    stacked_panes_fit_around_a_trailing_editor(true);
    stacked_editor_reserves_workspace_height();
    workspace_fills_the_changing_window_height();
    scroll_viewports_fill_height(false);
    scroll_viewports_fill_height(true);
    tree_and_conversation_fill_height(false);
    tree_and_conversation_fill_height(true);
    conversation_uses_current_row_heights(true, false);
    conversation_uses_current_row_heights(false, true);
    settings_fills_the_workspace(false);
    settings_fills_the_workspace(true);
    settings_resizes_with_a_trailing_editor(false, false);
    settings_resizes_with_a_trailing_editor(false, true);
    settings_resizes_with_a_trailing_editor(true, false);
    settings_resizes_with_a_trailing_editor(true, true);
    data_table_fills_the_workspace(false);
    data_table_fills_the_workspace(true);
    data_table_window_demand_follows_height();
    sidebar_resizes_with_a_trailing_editor(false);
    sidebar_resizes_with_a_trailing_editor(true);
    conversation_resizes_with_a_trailing_editor(true);
    conversation_resizes_with_a_trailing_editor(false);
    tree_resizes_with_a_trailing_editor(false, false);
    tree_resizes_with_a_trailing_editor(true, false);
    tree_resizes_with_a_trailing_editor(true, true);
    data_table_resizes_with_a_trailing_editor(false, false);
    data_table_resizes_with_a_trailing_editor(true, false);
    data_table_resizes_with_a_trailing_editor(true, true);
    data_table_projects_scrollbar_as_trailing_editor_grows(false);
    data_table_projects_scrollbar_as_trailing_editor_grows(true);
    text_views_fill_a_reading_workspace(false);
    text_views_fill_a_reading_workspace(true);
    dock_shares_width_in_a_nested_row();
    dock_fills_a_nested_column();
    disclosure_panel_reflows(false, false);
    disclosure_panel_reflows(false, true);
    disclosure_panel_reflows(true, false);
    disclosure_panel_reflows(true, true);
    group_box_reflows_its_padded_body(false);
    group_box_reflows_its_padded_body(true);
    reading_reflows_beside_group_box(false);
    reading_reflows_beside_group_box(true);
    reading_reflows_beside_toolbar(false);
    reading_reflows_beside_toolbar(true);
    reading_reflows_beside_attachment(false);
    reading_reflows_beside_attachment(true);
    editing_fields_share_a_responsive_row();
    number_fits_shared_row();
    automatic_number_reserves_its_current_row_width();
    progress_fits_shared_row();
    responsive_project_details();
    description_reserves_viewport(false, false);
    description_reserves_viewport(true, true);
    standalone_actions_reserve_viewport(false, false);
    standalone_actions_reserve_viewport(true, true);
    workspace(true);
    workspace(false);
    panes_fit_current_content();
    capacity_and_empty_pane();
    reading_workspace();
    reading_text_view_changes_format();
    reading_text_view_code_family();
    reading_text_view_reflow_policy(false);
    reading_text_view_reflow_policy(true);
    reading_reflows_beside_fixed_pane(false, false);
    reading_reflows_beside_fixed_pane(true, false);
    reading_reflows_beside_fixed_pane(false, true);
    reading_reflows_beside_fixed_pane(true, true);
    reading_reflows_beside_fixed_document(false);
    reading_reflows_beside_fixed_document(true);
    reading_reflows_in_shared_row();
    retained_scrollable_keyboard();
    reading_shares_width_with_scrollable(false);
    reading_shares_width_with_scrollable(true);
    reading_reflows_beside_media(false);
    reading_reflows_beside_media(true);
    reading_reflows_beside_growing_label();
    reading_reflows_beside_intrinsic_labels(false, PLAIN_LABEL);
    reading_reflows_beside_intrinsic_labels(true, PLAIN_LABEL);
    reading_reflows_beside_intrinsic_labels(false, ALIGNED_LABEL);
    reading_reflows_beside_intrinsic_labels(true, GRADIENT_LABEL);
    reading_reflows_beside_button(false);
    reading_reflows_beside_button(true);
    reading_reflows_beside_button_group(false);
    reading_reflows_beside_button_group(true);
    reading_reflows_beside_shortcut_and_spinner(false);
    reading_reflows_beside_shortcut_and_spinner(true);
    reading_reflows_beside_clipboard(false);
    reading_reflows_beside_clipboard(true);
    reading_reflows_beside_status_labels(false);
    reading_reflows_beside_status_labels(true);
    reading_reflows_beside_form_controls(false);
    reading_reflows_beside_form_controls(true);
    reading_reflows_beside_sliders(false);
    reading_reflows_beside_sliders(true);
    reading_shares_width_with_slider_model();
    reading_reflows_beside_view(CUI_BRIDGE_CHART, false);
    reading_reflows_beside_view(CUI_BRIDGE_CHART, true);
    reading_reflows_beside_view(CUI_BRIDGE_TABLE, true);
    reading_reflows_beside_view(CUI_BRIDGE_DATA_TABLE, false);
    reading_reflows_beside_view(CUI_BRIDGE_DATA_TABLE, true);
    reading_reflows_beside_view(CUI_BRIDGE_TREE, true);
    reading_reflows_beside_view(CUI_BRIDGE_FORM, true);
    reading_reflows_beside_view(CUI_BRIDGE_DESCRIPTION_LIST, false);
    reading_reflows_beside_popup_controls(false);
    reading_reflows_beside_popup_controls(true);
    reading_reflows_beside_calendar(CUI_BRIDGE_CALENDAR, false, false);
    reading_reflows_beside_calendar(CUI_BRIDGE_CALENDAR, true, false);
    reading_reflows_beside_calendar(CUI_BRIDGE_DATE_PICKER, false, false);
    reading_reflows_beside_calendar(CUI_BRIDGE_DATE_PICKER, true, true);
    reading_reflows_beside_calendar(CUI_BRIDGE_DATE_TIME_PICKER, true, false);
    reading_reflows_beside_clearable_picker(CUI_BRIDGE_DATE_PICKER, false);
    reading_reflows_beside_clearable_picker(CUI_BRIDGE_DATE_PICKER, true);
    reading_reflows_beside_clearable_picker(CUI_BRIDGE_DATE_TIME_PICKER, false);
    reading_reflows_beside_clearable_picker(CUI_BRIDGE_DATE_TIME_PICKER, true);
    workspace_document_follows_sidebar_width(false);
    workspace_document_follows_sidebar_width(true);
    reading_reflows_beside_color_picker(false);
    reading_reflows_beside_color_picker(true);
    reading_reflows_beside_otp(false);
    reading_reflows_beside_otp(true);
    reading_reflows_beside_rating();
    numeric_controls_reserve_height(false, false);
    numeric_controls_reserve_height(true, true);
    reading_shares_height_with_vertical_slider();
    vertical_slider_fits_above_growing_editor(false);
    vertical_slider_fits_above_growing_editor(true);
    reading_shares_width_with_stepper();
    verification_steps_reserve_height(false, false, true);
    verification_steps_reserve_height(true, false, false);
    verification_steps_reserve_height(false, true, false);
    verification_steps_reserve_height(true, true, true);
    reading_shares_width_with_virtual_list(false);
    reading_shares_width_with_virtual_list(true);
    reading_reflows_beside_time();
    input_group_fits_workspace(false);
    input_group_fits_workspace(true);
    fixed_group_and_growing_height();
    padded_workspace();
    responsive_inbox();
    responsive_preferences();
    preview_row_reserves_workspace_height(CUI_BRIDGE_VIRTUAL_LIST, true);
    preview_row_reserves_workspace_height(CUI_BRIDGE_VIRTUAL_LIST, false);
    preview_row_reserves_workspace_height(CUI_BRIDGE_SCROLLABLE, true);
    preview_row_reserves_workspace_height(CUI_BRIDGE_TREE, false);
    preview_row_reserves_workspace_height(CUI_BRIDGE_MESSAGE_SCROLLER, true);
    preview_row_reserves_workspace_height(CUI_BRIDGE_DATA_TABLE, false);
    return 0;
}
