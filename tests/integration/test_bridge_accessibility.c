/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "cui/cui_bridge.h"
#include <SDL3/SDL.h>
#include <assert.h>
#include <atspi/atspi.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <threads.h>
#include <time.h>
#include <unistd.h>

static const char checkbox_label[] = "Retained sync checkbox";
static const char volume_thumb_label[] = "Volume end";
static const struct {
    const char *label;
    cui_bridge_kind kind;
    double minimum, maximum, step, initial, requested, applied;
} scalar_controls[] = {
    {"Retained article rating", CUI_BRIDGE_RATING, 0, 5, .5, 2.5, 3.74, 3.5},
    {"Retained level slider", CUI_BRIDGE_SLIDER, -10, 52, 5, 20, 28.3, 30},
};
static const char tree_leaf_label[] = "Retained notes row";
static const char tree_child_label[] = "Retained index child";
static const char table_header_label[] = "Retained file status";
static const char table_cell_label[] = "Ready to publish";
static const char table_control_label[] = "Watch the guide";
static const char sidebar_home_label[] = "Sidebar overview";
static const char sidebar_branch_label[] = "Sidebar projects";
static const char sidebar_item_label[] = "Sidebar activity";
static const char sidebar_disabled_label[] = "Sidebar archived";
static const char *const disclosure_titles[] = {"Workspace metadata", "Advanced notes"};
static const char *const disclosure_actions[] = {"Update metadata", "Edit advanced notes"};
static const char input_label[] = "Retained contact name";
static const char number_label[] = "Retained inventory quantity";
static const char input_value[] = "Renée Doe";
static const char mixed_script_value[] = "Name Δέλτα";
static const char bidi_input_value[] = "Name אבג End";
static const char notes_label[] = "Retained contact notes";
static const char notes_value[] = "A\né\n";
static const char wrapped_notes_value[] =
    "Résumé alpha beta gamma delta epsilon zeta eta theta.\r\nEnd";
static const char unwrapped_notes_value[] = "One\nTwo\nThree\nFour\nFive\nSix\nSeven\nEight Δέλτα";
/* The second word spans the 255-grapheme AccessKit run boundary. */
static const char long_word_prefix[] = "01234567890123456789012345678901234567890123456789"
                                       "01234567890123456789012345678901234567890123456789"
                                       "01234567890123456789012345678901234567890123456789"
                                       "01234567890123456789012345678901234567890123456789"
                                       "01234567890123456789012345678901234567890123456789";
static const char long_word_suffix[] = " crossboundary tail";
static AtspiRect text_character_bounds(AtspiText *text, gint index) {
    AtspiRect *bounds =
        atspi_text_get_character_extents(text, index, ATSPI_COORD_TYPE_WINDOW, NULL);
    assert(bounds);
    AtspiRect result = *bounds;
    g_boxed_free(ATSPI_TYPE_RECT, bounds);
    return result;
}
static void check_character_point(AtspiText *text, gint index, AtspiRect bounds) {
    assert(bounds.width > 0 && bounds.height > 0);
    assert(atspi_text_get_offset_at_point(text, bounds.x + bounds.width / 2,
                                          bounds.y + bounds.height / 2, ATSPI_COORD_TYPE_WINDOW,
                                          NULL) == index);
}
static void check_word(AtspiText *text, gint offset, gint start, gint end, const char *expected) {
    AtspiTextRange *word =
        atspi_text_get_string_at_offset(text, offset, ATSPI_TEXT_GRANULARITY_WORD, NULL);
    assert(word && word->start_offset == start && word->end_offset == end &&
           strcmp(word->content, expected) == 0);
    g_boxed_free(ATSPI_TYPE_TEXT_RANGE, word);
}
typedef struct {
    const char *heading, *description, *announcement;
    uint32_t column, direction;
} table_sort_case;

static const table_sort_case table_sort_cases[] = {
    {table_header_label, "Sorted ascending", "Retained file status. Sorted ascending", 2, 1},
    {table_header_label, "Sorted descending", "Retained file status. Sorted descending", 2, 2},
    {table_header_label, "", "Retained file status. Sorting cleared", 2, 0},
    {"Filename", "Sorted ascending", "Filename. Sorted ascending", 1, 1},
    {table_header_label, "Sorted ascending", "Retained file status. Sorted ascending", 2, 1},
};

static void send_byte(int fd, char byte) {
    assert(write(fd, &byte, 1) == 1);
}

static void expect_byte(int fd, char expected) {
    struct pollfd ready = {fd, POLLIN, 0};
    char read_byte;
    if (poll(&ready, 1, 5000) != 1) {
        fprintf(stderr, "Timed out waiting for retained accessibility step '%c'\n", expected);
        abort();
    }
    assert(read(fd, &read_byte, 1) == 1 && read_byte == expected);
}

typedef struct {
    int output;
    bool announced;
} idle_probe;

static void SDLCALL observe_idle(void *user, const char *name, const char *old, const char *value) {
    (void)name;
    (void)old;
    idle_probe *probe = user;
    if (!probe->announced && value && !strcmp(value, "waitevent")) {
        probe->announced = true;
        send_byte(probe->output, 'i');
    }
}

static int request_quit(void *user) {
    const int fd = *(int *)user;
    char byte;
    /* Also close the app if the test client exits early. */
    ssize_t count = read(fd, &byte, 1);
    assert(count == 0 || (count == 1 && byte == 'q'));
    SDL_Event event = {.type = SDL_EVENT_QUIT};
    assert(SDL_PeepEvents(&event, 1, SDL_ADDEVENT, 0, 0) == 1);
    return 0;
}

static void accept_volume_request(cui_bridge_app *app, cui_bridge_node slider) {
    cui_bridge_slider_request_v1 request;
    cui_bridge_status status = CUI_BRIDGE_EMPTY;
    unsigned updates = 0, commits = 0;
    for (int attempt = 0; !commits && attempt < 100; ++attempt) {
        /* Check the already completed frame first: the value may have arrived
         * with Click, and another step would revoke its receipt authority. */
        while ((status = cui_bridge_poll_slider_request_v1(app, sizeof request, &request)) ==
               CUI_BRIDGE_OK) {
            assert(request.receipt.node.slot == slider.slot &&
                   request.receipt.node.generation == slider.generation);
            assert(request.event_source == CUI_BRIDGE_SLIDER_SOURCE_ACCESSIBILITY &&
                   request.input.type == CUI_BRIDGE_SLIDER_INPUT_ACCESSIBILITY &&
                   (request.input.flags & CUI_BRIDGE_SLIDER_HAS_NUMERIC_VALUE) &&
                   request.input.accessibility_value == .75);
            if (request.phase == CUI_BRIDGE_SLIDER_UPDATE)
                ++updates;
            if (request.phase == CUI_BRIDGE_SLIDER_COMMIT) {
                cui_bridge_slider_value_v1 current;
                assert(cui_bridge_slider_model_get_value_v1(app, slider, sizeof current,
                                                            &current) == CUI_BRIDGE_OK);
                assert(current.end == 25 && request.requested.end == 75);
                assert(cui_bridge_accept_slider_request_v1(
                           app, sizeof request.receipt, &request.receipt, sizeof request.requested,
                           &request.requested) == CUI_BRIDGE_OK);
                ++commits;
            }
        }
        assert(status == CUI_BRIDGE_EMPTY);
        if (!commits) {
            SDL_Delay(10);
            assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
        }
    }
    assert(updates == 1 && commits == 1);
}

static cui_bridge_notification_v1 await_notification(cui_bridge_app *app, uint32_t mask) {
    cui_bridge_notification_v1 event = {0};
    char text[128];
    uint32_t required;
    for (int attempt = 0; attempt < 100; ++attempt) {
        cui_bridge_status status = cui_bridge_poll_value_notification_v1(
            app, sizeof event, mask, &event, text, sizeof text, &required);
        if (status == CUI_BRIDGE_OK)
            return event;
        assert(status == CUI_BRIDGE_EMPTY);
        assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
        SDL_Delay(10);
    }
    assert(!"No retained native notification");
    return event;
}

static void check_native_tree_selection(cui_bridge_app *app, cui_bridge_node tree,
                                        cui_bridge_node first, cui_bridge_node leaf, int command,
                                        int output) {
    assert(cui_bridge_tree_set_selection_v1(app, tree, CUI_BRIDGE_TREE_MULTIPLE_SELECTION_V1,
                                            &first, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, 'y');
    expect_byte(command, 'y');

    cui_bridge_collection_notification_v1 event = {0};
    uint32_t text_needed, group_needed;
    char text[1];
    cui_bridge_status status = CUI_BRIDGE_EMPTY;
    for (int attempt = 0; attempt < 100; ++attempt) {
        status = cui_bridge_poll_collection_notification_v2(
            app, sizeof event, CUI_BRIDGE_COLLECTION_TREE_MEMBERSHIP_V2, &event, text, sizeof text,
            &text_needed, NULL, 0, &group_needed, NULL);
        if (status == CUI_BRIDGE_OK)
            break;
        assert(status == CUI_BRIDGE_EMPTY);
        assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
        SDL_Delay(10);
    }
    assert(status == CUI_BRIDGE_OK &&
           event.notification.payload_kind == CUI_BRIDGE_PAYLOAD_TREE_MEMBERSHIP &&
           event.notification.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           event.notification.node.slot == tree.slot &&
           event.notification.node.generation == tree.generation);
    const cui_bridge_tree_membership_notice_v1 change = event.notification.payload.tree_membership;
    assert(change.item.slot == leaf.slot && change.item.generation == leaf.generation &&
           !change.previous && change.selected &&
           change.source == CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1 &&
           (change.flags & CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1));
    const cui_bridge_notification_v1 invoked =
        await_notification(app, CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1);
    assert(invoked.payload_kind == CUI_BRIDGE_PAYLOAD_TREE_ACTIVATION &&
           invoked.frame_sequence == event.notification.frame_sequence);
    uint32_t mode, count;
    cui_bridge_node selected[2];
    assert(cui_bridge_tree_get_selection_v1(app, tree, &mode, selected, 2, &count) ==
           CUI_BRIDGE_OK);
    assert(mode == CUI_BRIDGE_TREE_MULTIPLE_SELECTION_V1 && count == 2 &&
           selected[0].slot == first.slot && selected[0].generation == first.generation &&
           selected[1].slot == leaf.slot && selected[1].generation == leaf.generation);
    send_byte(output, 'y');
    for (unsigned step = 0; step < 2; ++step) {
        expect_byte(command, 'v');
        const cui_bridge_notification_v1 expansion =
            await_notification(app, CUI_BRIDGE_VALUE_TREE_V1);
        assert(expansion.payload_kind == CUI_BRIDGE_PAYLOAD_TREE &&
               expansion.payload.tree.reason == CUI_BRIDGE_TREE_EXPANSION_V1 &&
               expansion.payload.tree.source == CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1 &&
               expansion.node.slot == first.slot && expansion.node.generation == first.generation &&
               expansion.legacy.checked == (step == 0));
        assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
        send_byte(output, 'v');
    }
}

static void check_native_table_selection_set(cui_bridge_app *app, cui_bridge_node table,
                                             uint32_t row, int command, int output) {
    assert(cui_bridge_data_table_configure_multi_selection_v1(app, table, 4) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_selection_set_events_v1(app, table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, 'm');
    expect_byte(command, 'm');

    cui_bridge_collection_notification_v1 event = {0};
    cui_bridge_data_table_selection_pair_v1 value;
    cui_bridge_data_table_set_buffers_v1 buffers = {.value = &value, .value_capacity = 1};
    uint32_t text_needed, group_needed;
    char text[128];
    cui_bridge_status status = CUI_BRIDGE_EMPTY;
    for (int attempt = 0; attempt < 100; ++attempt) {
        status = cui_bridge_poll_collection_notification_v1(
            app, sizeof event, CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1, &event, text, sizeof text,
            &text_needed, NULL, 0, &group_needed, &buffers);
        if (status == CUI_BRIDGE_OK)
            break;
        assert(status == CUI_BRIDGE_EMPTY);
        assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
        SDL_Delay(10);
    }
    assert(status == CUI_BRIDGE_OK &&
           event.notification.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_SET &&
           event.notification.payload.data_table_set.mode == 2 &&
           event.notification.payload.data_table_set.source ==
               CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1 &&
           event.notification.payload.data_table_set.flags ==
               (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
    assert(buffers.required_previous_count == 0 && buffers.required_value_count == 1 &&
           value.row == row && value.column == 2);
    const cui_bridge_notification_v1 changed = await_notification(app, 0);
    assert(changed.payload_kind == CUI_BRIDGE_PAYLOAD_TABLE &&
           changed.payload.table.reason == CUI_BRIDGE_TABLE_SELECTION &&
           changed.payload.table.row == row && changed.payload.table.column == 2);
}

static void check_native_sidebar(cui_bridge_app *app, cui_bridge_node root, int command,
                                 int output) {
    cui_bridge_node sidebar, home, branch, item, disabled;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_SIDEBAR, "Sidebar", &sidebar) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, sidebar, 260, 180) == CUI_BRIDGE_OK);
    const cui_bridge_scrollbar_style_v1 style = {
        .struct_size = sizeof style,
        .schema_version = 1,
        .visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1,
    };
    assert(cui_bridge_set_scrollbar_style_v1(app, sidebar, &style) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, sidebar, CUI_BRIDGE_ITEM, "home", &home) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, sidebar, CUI_BRIDGE_ITEM, "projects", &branch) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, branch, CUI_BRIDGE_ITEM, "activity", &item) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, branch, CUI_BRIDGE_ITEM, "archived", &disabled) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, home, sidebar_home_label) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, branch, sidebar_branch_label) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, item, sidebar_item_label) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, disabled, sidebar_disabled_label) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(app, disabled, 1) == CUI_BRIDGE_OK);
    const char *tail[] = {"Calendar", "Archive", "People", "Sidebar destination", "About"};
    cui_bridge_node rows[sizeof tail / sizeof *tail];
    for (size_t i = 0; i < sizeof tail / sizeof *tail; ++i) {
        assert(cui_bridge_node_create(app, sidebar, CUI_BRIDGE_ITEM, tail[i], &rows[i]) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, rows[i], tail[i]) == CUI_BRIDGE_OK);
    }
    const cui_bridge_node destination = rows[3];
    assert(cui_bridge_set_selected(app, sidebar, home) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);

    send_byte(output, 'n');
    expect_byte(command, 'n');
    const cui_bridge_notification_v1 opened =
        await_notification(app, CUI_BRIDGE_VALUE_DISCLOSURE_V1);
    const cui_bridge_disclosure_notice_v1 notice = opened.payload.disclosure;
    assert(opened.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           opened.payload_kind == CUI_BRIDGE_PAYLOAD_DISCLOSURE &&
           opened.node.slot == branch.slot && opened.node.generation == branch.generation &&
           notice.owner.slot == sidebar.slot && notice.owner.generation == sidebar.generation &&
           !notice.previous && notice.expanded &&
           (notice.flags & CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1) &&
           notice.source == CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1);
    cui_bridge_node selected;
    assert(cui_bridge_get_selected(app, sidebar, &selected) == CUI_BRIDGE_OK &&
           selected.slot == home.slot && selected.generation == home.generation);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, 'n');

    expect_byte(command, 'n');
    const cui_bridge_notification_v1 changed = await_notification(app, 0);
    assert(changed.kind == CUI_BRIDGE_NOTIFY_CHANGE && changed.node.slot == sidebar.slot &&
           changed.node.generation == sidebar.generation &&
           changed.legacy.selected.slot == item.slot &&
           changed.legacy.selected.generation == item.generation);
    const cui_bridge_notification_v1 clicked = await_notification(app, 0);
    assert(clicked.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && clicked.node.slot == item.slot &&
           clicked.node.generation == item.generation &&
           clicked.frame_sequence == changed.frame_sequence);
    uint32_t open;
    assert(cui_bridge_get_open(app, branch, &open) == CUI_BRIDGE_OK && open == 1);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 extra;
    char text[128];
    uint32_t required;
    assert(cui_bridge_poll_notification_v1(app, sizeof extra, &extra, text, sizeof text,
                                           &required) == CUI_BRIDGE_EMPTY);
    send_byte(output, 'n');

    expect_byte(command, 'n');
    cui_bridge_rect before, after;
    assert(cui_bridge_node_bounds(app, destination, &before) == CUI_BRIDGE_OK);
    after = before;
    for (int attempt = 0; after.y == before.y && attempt < 100; ++attempt) {
        assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_node_bounds(app, destination, &after) == CUI_BRIDGE_OK);
        if (after.y == before.y)
            SDL_Delay(10);
    }
    assert(after.y < before.y);
    assert(cui_bridge_get_selected(app, sidebar, &selected) == CUI_BRIDGE_OK &&
           selected.slot == item.slot && selected.generation == item.generation);
    assert(cui_bridge_poll_notification_v1(app, sizeof extra, &extra, text, sizeof text,
                                           &required) == CUI_BRIDGE_EMPTY);
    send_byte(output, 'n');
}

static void check_native_disclosures(cui_bridge_app *app, cui_bridge_node root, int command,
                                     int output) {
    for (size_t i = 0; i < 2; ++i) {
        cui_bridge_node owner, trigger, body;
        assert(cui_bridge_node_create(app, root,
                                      i == 0 ? CUI_BRIDGE_ACCORDION : CUI_BRIDGE_COLLAPSIBLE,
                                      disclosure_titles[i], &owner) == CUI_BRIDGE_OK);
        trigger = owner;
        if (i == 0)
            assert(cui_bridge_node_create(app, owner, CUI_BRIDGE_ITEM, "metadata-section",
                                          &trigger) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, trigger, disclosure_titles[i]) == CUI_BRIDGE_OK);
        assert(cui_bridge_node_create(app, trigger, CUI_BRIDGE_BUTTON, disclosure_actions[i],
                                      &body) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, body, disclosure_actions[i]) == CUI_BRIDGE_OK);
        assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
        send_byte(output, 'A');
        expect_byte(command, 'A');
        const cui_bridge_notification_v1 event =
            await_notification(app, CUI_BRIDGE_VALUE_DISCLOSURE_V1);
        assert(event.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
               event.payload_kind == CUI_BRIDGE_PAYLOAD_DISCLOSURE &&
               event.node.slot == trigger.slot && event.node.generation == trigger.generation &&
               !event.payload.disclosure.previous && event.payload.disclosure.expanded &&
               event.payload.disclosure.source == CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1);
        send_byte(output, 'B');
        expect_byte(command, 'B');
        for (int attempt = 0; !SDL_HasEvents(SDL_EVENT_USER, SDL_EVENT_LAST) && attempt < 100;
             ++attempt)
            SDL_Delay(10);
        assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
        send_byte(output, 'C');
        expect_byte(command, 'C');
        assert(cui_bridge_set_open(app, trigger, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
        send_byte(output, 'D');
        expect_byte(command, 'D');
        assert(cui_bridge_node_remove(app, owner) == CUI_BRIDGE_OK);
    }
}

static void check_native_scalar_controls(cui_bridge_app *app, cui_bridge_node root, int command,
                                         int output) {
    for (size_t i = 0; i < sizeof scalar_controls / sizeof *scalar_controls; ++i) {
        const cui_bridge_kind kind = scalar_controls[i].kind;
        cui_bridge_node control;
        assert(cui_bridge_node_create(app, root, kind, scalar_controls[i].label, &control) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, control, scalar_controls[i].label) == CUI_BRIDGE_OK);
        if (kind == CUI_BRIDGE_RATING) {
            const cui_bridge_rating_config_v1 options = {.struct_size = sizeof options,
                                                         .schema_version = 1,
                                                         .flags = CUI_BRIDGE_RATING_HALF_STEPS_V1};
            assert(cui_bridge_rating_configure_v1(app, control, &options) == CUI_BRIDGE_OK);
        } else {
            assert(cui_bridge_set_range(app, control, scalar_controls[i].minimum,
                                        scalar_controls[i].maximum,
                                        scalar_controls[i].step) == CUI_BRIDGE_OK);
        }
        assert(cui_bridge_set_value(app, control, scalar_controls[i].initial) == CUI_BRIDGE_OK);
        assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
        send_byte(output, 'R');
        expect_byte(command, 'R');

        const double applied = scalar_controls[i].applied;
        cui_bridge_notification_v1 changed = await_notification(app, CUI_BRIDGE_VALUE_SCALAR_V1);
        assert(changed.kind == CUI_BRIDGE_NOTIFY_CHANGE && changed.node_kind == kind &&
               changed.node.slot == control.slot && changed.node.generation == control.generation &&
               changed.payload_kind == CUI_BRIDGE_PAYLOAD_SCALAR &&
               changed.payload.scalar_value == applied && changed.legacy.value == applied);
        double value;
        assert(cui_bridge_get_value(app, control, &value) == CUI_BRIDGE_OK && value == applied);
        assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
        char text[1];
        uint32_t required;
        assert(cui_bridge_poll_notification_v1(app, sizeof changed, &changed, text, sizeof text,
                                               &required) == CUI_BRIDGE_EMPTY);
        send_byte(output, 'S');
        expect_byte(command, 'S');
        assert(cui_bridge_node_remove(app, control) == CUI_BRIDGE_OK);
    }
}

static void check_native_number_draft(cui_bridge_app *app, cui_bridge_node root, int command,
                                      int output) {
    cui_bridge_node number;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_NUMBER_INPUT, number_label, &number) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, number, number_label) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_range(app, number, 0, 100000000, .25) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, number, 16777216.25) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, 'Y');
    expect_byte(command, 'Y');
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, 'Y');
    expect_byte(command, 'Y');
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, 'Y');
    expect_byte(command, 'Y');
    const cui_bridge_notification_v1 changed = await_notification(app, CUI_BRIDGE_VALUE_SCALAR_V1);
    assert(changed.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           changed.node_kind == CUI_BRIDGE_NUMBER_INPUT && changed.node.slot == number.slot &&
           changed.node.generation == number.generation &&
           changed.payload_kind == CUI_BRIDGE_PAYLOAD_SCALAR &&
           changed.payload.scalar_value == 16777216.75);
    send_byte(output, 'Y');
    expect_byte(command, 'Y');
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    double applied;
    assert(cui_bridge_get_value(app, number, &applied) == CUI_BRIDGE_OK && applied == 16777216.75);
    char text[1];
    uint32_t required;
    cui_bridge_notification_v1 event;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, CUI_BRIDGE_VALUE_SCALAR_V1,
                                                 &event, text, sizeof text,
                                                 &required) == CUI_BRIDGE_EMPTY);
    send_byte(output, 'Y');
    expect_byte(command, 'Y');
    assert(cui_bridge_set_disabled(app, number, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, 'Y');
    expect_byte(command, 'Y');
    assert(cui_bridge_node_remove(app, number) == CUI_BRIDGE_OK);
}

static void check_native_scrollbar(cui_bridge_app *app, cui_bridge_node root, int command,
                                   int output) {
    cui_bridge_node pane, child;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_SCROLLABLE, "Report pane", &pane) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, pane, 200, 100) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_scroll_extent(app, pane, 180, 400) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, pane, CUI_BRIDGE_BUTTON, "Report entry", &child) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, child, "Report entry") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, 'E');
    expect_byte(command, 'E');
    const cui_bridge_notification_v1 changed = await_notification(app, 0);
    assert(changed.kind == CUI_BRIDGE_NOTIFY_CHANGE && changed.node.slot == pane.slot &&
           changed.node.generation == pane.generation);
    double offset;
    assert(cui_bridge_get_value(app, pane, &offset) == CUI_BRIDGE_OK && offset == 137.5);
    send_byte(output, 'F');
    expect_byte(command, 'F');
    assert(cui_bridge_set_disabled(app, pane, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, 'G');
    expect_byte(command, 'G');
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_get_value(app, pane, &offset) == CUI_BRIDGE_OK && offset == 137.5);
    assert(cui_bridge_node_remove(app, pane) == CUI_BRIDGE_OK);
}

static void check_native_scroll_reveal(cui_bridge_app *app, cui_bridge_node root, int command,
                                       int output) {
    cui_bridge_node pane, child;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_SCROLLABLE, "Hidden scroll pane", &pane) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, pane, 200, 100) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_scroll_extent(app, pane, 180, 480) == CUI_BRIDGE_OK);
    const cui_bridge_scrollbar_style_v1 style = {
        .struct_size = sizeof style,
        .schema_version = 1,
        .visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1,
    };
    assert(cui_bridge_set_scrollbar_style_v1(app, pane, &style) == CUI_BRIDGE_OK);
    for (unsigned i = 0; i < 8; ++i) {
        char key[16];
        snprintf(key, sizeof key, "scroll-row-%u", i);
        assert(cui_bridge_node_create(app, pane, CUI_BRIDGE_BUTTON, key, &child) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, child, "Report section") == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_node_create(app, pane, CUI_BRIDGE_BUTTON, "Details offscreen", &child) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, child, "Details offscreen") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    double nearest = 0;
    for (char step = '1'; step <= '2'; ++step) {
        send_byte(output, step);
        expect_byte(command, step);
        const cui_bridge_notification_v1 changed = await_notification(app, 0);
        assert(changed.kind == CUI_BRIDGE_NOTIFY_CHANGE && changed.node.slot == pane.slot &&
               changed.node.generation == pane.generation);
        double value;
        assert(cui_bridge_get_value(app, pane, &value) == CUI_BRIDGE_OK && value > nearest);
        nearest = value;
    }
    send_byte(output, '3');
    expect_byte(command, '3');
    assert(cui_bridge_node_remove(app, pane) == CUI_BRIDGE_OK);
}

static void check_native_virtual_reveal(cui_bridge_app *app, cui_bridge_node root, int command,
                                        int output) {
    cui_bridge_node list;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_VIRTUAL_LIST, "inbox", &list) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, list, 200, 128) == CUI_BRIDGE_OK);
    const cui_bridge_scrollbar_style_v1 style = {
        .struct_size = sizeof style,
        .schema_version = 1,
        .visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1,
    };
    assert(cui_bridge_set_scrollbar_style_v1(app, list, &style) == CUI_BRIDGE_OK);
    cui_bridge_virtual_list_row_v1 rows[6];
    for (size_t i = 0; i < sizeof rows / sizeof *rows; ++i) {
        char key[16];
        snprintf(key, sizeof key, "mail-%zu", i);
        cui_bridge_node item;
        assert(cui_bridge_node_create(app, list, CUI_BRIDGE_ITEM, key, &item) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, item, key) == CUI_BRIDGE_OK);
        rows[i] = (cui_bridge_virtual_list_row_v1){item, 64};
    }
    assert(cui_bridge_virtual_list_set_rows_v1(app, list, sizeof *rows, rows,
                                               sizeof rows / sizeof *rows) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, '4');
    expect_byte(command, '4');
    const cui_bridge_notification_v1 changed = await_notification(app, 0);
    assert(changed.kind == CUI_BRIDGE_NOTIFY_CHANGE && changed.node.slot == list.slot &&
           changed.node.generation == list.generation);
    double offset;
    assert(cui_bridge_get_value(app, list, &offset) == CUI_BRIDGE_OK && offset > 0 && offset <= 64);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 extra;
    char text[16];
    uint32_t required;
    assert(cui_bridge_poll_notification_v1(app, sizeof extra, &extra, text, sizeof text,
                                           &required) == CUI_BRIDGE_EMPTY);
    send_byte(output, '5');
    expect_byte(command, '5');
    assert(cui_bridge_node_remove(app, list) == CUI_BRIDGE_OK);
}

static void check_native_message_reveal(cui_bridge_app *app, cui_bridge_node root, int command,
                                        int output) {
    cui_bridge_node log;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_MESSAGE_SCROLLER, "reveal-chat", &log) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, log, 290, 120) == CUI_BRIDGE_OK);
    const cui_bridge_scrollbar_style_v1 bar = {.struct_size = sizeof bar,
                                               .schema_version = 1,
                                               .visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1};
    assert(cui_bridge_set_scrollbar_style_v1(app, log, &bar) == CUI_BRIDGE_OK);
    const cui_bridge_message_style_v1 style = {.flags = CUI_BRIDGE_MESSAGE_LIST_ITEM_V1};
    for (size_t i = 0; i < 12; ++i) {
        char name[24];
        snprintf(name, sizeof name, "Archive message %zu", i);
        cui_bridge_node message;
        assert(cui_bridge_node_create(app, log, CUI_BRIDGE_MESSAGE, name, &message) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, message, name) == CUI_BRIDGE_OK);
        assert(cui_bridge_message_set_style_v1(app, message, sizeof style, &style) ==
               CUI_BRIDGE_OK);
    }
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, log, 0) == CUI_BRIDGE_OK);
    for (int i = 0; i < 3; ++i)
        assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    uint32_t needed;
    char text[16];
    cui_bridge_notification_v1 event;
    cui_bridge_status status;
    while ((status = cui_bridge_poll_notification_v1(app, sizeof event, &event, text, sizeof text,
                                                     &needed)) == CUI_BRIDGE_OK) {
    }
    assert(status == CUI_BRIDGE_EMPTY);
    send_byte(output, '[');
    expect_byte(command, '[');
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);

    send_byte(output, ']');
    expect_byte(command, ']');
    const cui_bridge_notification_v1 changed = await_notification(app, 0);
    assert(changed.kind == CUI_BRIDGE_NOTIFY_CHANGE && changed.node.slot == log.slot &&
           changed.node.generation == log.generation);
    double offset;
    assert(cui_bridge_get_value(app, log, &offset) == CUI_BRIDGE_OK && offset > 120);
    send_byte(output, '!');
    expect_byte(command, '!');
    assert(cui_bridge_node_remove(app, log) == CUI_BRIDGE_OK);
}

static void check_native_tree_reveal(cui_bridge_app *app, cui_bridge_node root, int command,
                                     int output) {
    cui_bridge_node tree, selected = {0};
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_TREE, "reveal-tree", &tree) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, tree, 235, 70) == CUI_BRIDGE_OK);
    const cui_bridge_scrollbar_style_v1 style = {
        .struct_size = sizeof style,
        .schema_version = 1,
        .visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1,
    };
    assert(cui_bridge_set_scrollbar_style_v1(app, tree, &style) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_row_activation_v1(app, tree, 1) == CUI_BRIDGE_OK);
    const char *names[] = {"Reveal selected item", "Reveal filler", "Reveal partial item",
                           "Reveal unmounted item"};
    for (size_t i = 0; i < sizeof names / sizeof *names; ++i) {
        cui_bridge_node item;
        assert(cui_bridge_node_create(app, tree, CUI_BRIDGE_ITEM, names[i], &item) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, item, names[i]) == CUI_BRIDGE_OK);
        if (!i)
            selected = item;
    }
    assert(cui_bridge_set_selected(app, tree, selected) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, '8');
    expect_byte(command, '8');
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, '9');
    expect_byte(command, '9');
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    cui_bridge_node actual;
    assert(cui_bridge_get_selected(app, tree, &actual) == CUI_BRIDGE_OK &&
           actual.slot == selected.slot && actual.generation == selected.generation);
    cui_bridge_notification_v1 extra;
    char text[16];
    uint32_t required;
    assert(cui_bridge_poll_notification_v1(app, sizeof extra, &extra, text, sizeof text,
                                           &required) == CUI_BRIDGE_EMPTY);
    send_byte(output, '0');
    expect_byte(command, '0');
    assert(cui_bridge_node_remove(app, tree) == CUI_BRIDGE_OK);
}

static void check_native_table_reveal(cui_bridge_app *app, cui_bridge_node root, int command,
                                      int output) {
    cui_bridge_node table;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_DATA_TABLE, "Mounted reports", &table) ==
           CUI_BRIDGE_OK);
    const char *headers[] = {"Title", "Owner", "Status"};
    const char *cells[] = {"Budget",   "Sam", "Ready",          "Journal", "Alex", "Draft",
                           "Invoices", "Jo",  "Review pending", "Notes",   "Drew", "Later"};
    const uint32_t keys[] = {1, 2, 3, 4};
    assert(cui_bridge_data_table_set_keyed(app, table, headers, 3, cells, keys, 4) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, table, 235, 80) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_pinned_column_count_v1(app, table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_interactions_v1(app, table, 1) == CUI_BRIDGE_OK);
    const cui_bridge_scrollbar_style_v1 style = {
        .struct_size = sizeof style,
        .schema_version = 1,
        .visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1,
    };
    assert(cui_bridge_set_scrollbar_style_v1(app, table, &style) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, '6');
    expect_byte(command, '6');
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    uint32_t row, column, sort, direction;
    assert(cui_bridge_data_table_get_state(app, table, &row, &column, &sort, &direction) ==
               CUI_BRIDGE_OK &&
           !row && !column && !sort && !direction);
    cui_bridge_notification_v1 extra;
    char text[16];
    uint32_t required;
    assert(cui_bridge_poll_notification_v1(app, sizeof extra, &extra, text, sizeof text,
                                           &required) == CUI_BRIDGE_EMPTY);
    send_byte(output, '7');
    expect_byte(command, '7');
    assert(cui_bridge_node_remove(app, table) == CUI_BRIDGE_OK);
}

static void check_native_combobox(cui_bridge_app *app, cui_bridge_node root, int command,
                                  int output) {
    cui_bridge_node combo, option;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_COMBOBOX, "reports", &combo) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, combo, "Find a report") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, combo, "Ré") == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, combo, CUI_BRIDGE_ITEM, "summary", &option) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, option, "Résumé report") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, 'H');
    expect_byte(command, 'H');
    for (int attempt = 0; !SDL_HasEvents(SDL_EVENT_USER, SDL_EVENT_LAST) && attempt < 100;
         ++attempt)
        SDL_Delay(10);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_DOWN_ARROW, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, 'I');
    expect_byte(command, 'I');
    const cui_bridge_notification_v1 changed =
        await_notification(app, CUI_BRIDGE_VALUE_COMBOBOX_V1);
    assert(changed.kind == CUI_BRIDGE_NOTIFY_CHANGE && changed.node.slot == combo.slot &&
           changed.node.generation == combo.generation);
    cui_bridge_node selected;
    assert(cui_bridge_get_selected(app, combo, &selected) == CUI_BRIDGE_OK &&
           selected.slot == option.slot && selected.generation == option.generation);
    assert(changed.payload.combobox.reason == CUI_BRIDGE_COMBOBOX_SELECTION_V1);
    send_byte(output, 'J');
    const char *expected[] = {"Résumé", "sumé", "Résumé"};
    for (size_t i = 0; i < sizeof expected / sizeof *expected; ++i) {
        expect_byte(command, 'J');
        assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
        cui_bridge_notification_v1 notice;
        char query[32];
        uint32_t required;
        assert(cui_bridge_poll_value_notification_v1(app, sizeof notice,
                                                     CUI_BRIDGE_VALUE_COMBOBOX_V1, &notice, query,
                                                     sizeof query, &required) == CUI_BRIDGE_OK);
        assert(notice.kind == CUI_BRIDGE_NOTIFY_CHANGE && notice.node.slot == combo.slot &&
               notice.node.generation == combo.generation);
        assert(notice.payload.combobox.reason == CUI_BRIDGE_COMBOBOX_QUERY_V1 &&
               strcmp(query, expected[i]) == 0);
        assert(cui_bridge_get_selected(app, combo, &selected) == CUI_BRIDGE_OK &&
               selected.slot == option.slot && selected.generation == option.generation);
        send_byte(output, 'J');
    }
    expect_byte(command, 'J');
    assert(cui_bridge_node_remove(app, combo) == CUI_BRIDGE_OK);
}

static void check_native_command(cui_bridge_app *app, cui_bridge_node root, int command,
                                 int output) {
    cui_bridge_node palette, option;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_COMMAND, "Find an action", &palette) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, palette, 280, 100) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, palette, CUI_BRIDGE_ITEM, "logs", &option) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, option, "Inspect logs") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, 'K');
    expect_byte(command, 'K');
    for (int attempt = 0; !SDL_HasEvents(SDL_EVENT_USER, SDL_EVENT_LAST) && attempt < 100;
         ++attempt)
        SDL_Delay(10);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, 'L');
    expect_byte(command, 'L');
    const cui_bridge_notification_v1 notice = await_notification(app, CUI_BRIDGE_VALUE_COMMAND_V1);
    assert(notice.kind == CUI_BRIDGE_NOTIFY_CHANGE && notice.node.slot == palette.slot &&
           notice.node.generation == palette.generation);
    const cui_bridge_command_notice_v1 change = notice.payload.command;
    assert(change.reason == CUI_BRIDGE_COMMAND_QUERY_V1 &&
           change.source == CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1 &&
           (change.flags & CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1) &&
           change.related.slot == option.slot && change.related.generation == option.generation);
    send_byte(output, 'M');
    expect_byte(command, 'M');
    assert(cui_bridge_node_remove(app, palette) == CUI_BRIDGE_OK);
}

static int provider(int command, int output) {
    assert(SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "x11"));
    assert(SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software"));
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_SDL,
                                        .title_utf8 = "Retained accessibility fixture",
                                        .font_path_utf8 = CUI_TEST_FONT,
                                        .width = 320,
                                        .height = 420};
    const cui_bridge_window_options window = {
        .struct_size = sizeof window, .version = 1, .initially_hidden = 1};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create_with_window_options(&options, &window, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const char *hebrew_font = getenv("CUI_TEST_HEBREW_FONT");
    if (hebrew_font)
        assert(cui_bridge_set_font_fallbacks(app, &hebrew_font, 1) == CUI_BRIDGE_OK);
    cui_bridge_node root, checkbox;
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root", &root) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_CHECKBOX, "sync", &checkbox) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, checkbox, checkbox_label) == CUI_BRIDGE_OK);
    const cui_bridge_slider_queue_options_v1 queue = {
        .struct_size = sizeof queue, .schema_version = 1, .capacity = 16};
    assert(cui_bridge_slider_queue_enable_v1(app, sizeof queue, &queue) == CUI_BRIDGE_OK);
    const cui_bridge_slider_config_v1 layout = {.struct_size = sizeof layout,
                                                .schema_version = 1,
                                                .flags = CUI_BRIDGE_SLIDER_REQUESTS |
                                                         CUI_BRIDGE_SLIDER_REDUCED_MOTION,
                                                .source_generation = 1,
                                                .domain = {.maximum = 100, .step = 5},
                                                .rem = 16,
                                                .length = 200};
    const cui_bridge_slider_value_v1 value = {.end = 25};
    cui_bridge_node volume;
    assert(cui_bridge_slider_model_create_v1(app, root, "volume", sizeof layout, &layout,
                                             sizeof value, &value, &volume) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, volume, "Volume") == CUI_BRIDGE_OK);
    cui_bridge_node tree, first, child, leaf;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_TREE, "files", &tree) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, tree, CUI_BRIDGE_ITEM, "index", &first) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, first, "Index") == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, tree, CUI_BRIDGE_ITEM, "index-child", &child) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_step_status(app, child, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, child, tree_child_label) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, tree, CUI_BRIDGE_ITEM, "notes", &leaf) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, leaf, tree_leaf_label) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_selected(app, tree, first) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_row_activation_v1(app, tree, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, tree, 300, 100) == CUI_BRIDGE_OK);
    cui_bridge_node table;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_DATA_TABLE, "Retained files", &table) ==
           CUI_BRIDGE_OK);
    const char *headers[] = {"Filename", table_header_label};
    const char *cells[] = {"Guide", "Draft", "Notes", table_cell_label};
    const uint32_t keys[] = {170, 205};
    assert(cui_bridge_data_table_set_keyed(app, table, headers, 2, cells, keys, 2) ==
           CUI_BRIDGE_OK);
    cui_bridge_node watch;
    assert(cui_bridge_data_table_cell_boolean_create_v1(app, table, keys[0], 0, CUI_BRIDGE_CHECKBOX,
                                                        "watch-guide", &watch) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, watch, table_control_label) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_selection_mode(app, table, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_interactions_v1(app, table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_row_headers_v1(app, table, 1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_row_header_events_v1(app, table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, table, 300, 96) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, 'h');
    expect_byte(command, 's');
    assert(cui_bridge_set_window_visible(app, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, 's');

    expect_byte(command, 'c');
    cui_bridge_notification_v1 changed = await_notification(app, 0);
    char text[64];
    uint32_t required;
    assert(changed.node.slot == checkbox.slot && changed.node.generation == checkbox.generation &&
           changed.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           changed.payload_kind == CUI_BRIDGE_PAYLOAD_BOOLEAN && changed.payload.boolean_value);
    assert(cui_bridge_poll_notification_v1(app, sizeof changed, &changed, text, sizeof text,
                                           &required) == CUI_BRIDGE_EMPTY);
    accept_volume_request(app, volume);
    send_byte(output, 't');
    expect_byte(command, 't');
    const uint32_t tree_notifications =
        CUI_BRIDGE_VALUE_TREE_V1 | CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1;
    changed = await_notification(app, tree_notifications);
    assert(changed.payload_kind == CUI_BRIDGE_PAYLOAD_TREE &&
           changed.payload.tree.source == CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1 &&
           changed.legacy.selected.slot == leaf.slot &&
           changed.legacy.selected.generation == leaf.generation);
    const cui_bridge_notification_v1 invoked = await_notification(app, tree_notifications);
    assert(invoked.payload_kind == CUI_BRIDGE_PAYLOAD_TREE_ACTIVATION &&
           invoked.payload.tree_activation.source ==
               CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1 &&
           invoked.node.slot == leaf.slot && invoked.node.generation == leaf.generation &&
           invoked.frame_sequence == changed.frame_sequence);
    check_native_tree_selection(app, tree, first, leaf, command, output);
    send_byte(output, 'd');
    const uint32_t table_mask = CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1;
    for (size_t i = 0; i < sizeof table_sort_cases / sizeof table_sort_cases[0]; ++i) {
        const table_sort_case *expected = &table_sort_cases[i];
        expect_byte(command, 'd');
        const cui_bridge_notification_v1 exact = await_notification(app, table_mask);
        assert(exact.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION &&
               exact.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
               exact.payload.data_table_interaction.reason == CUI_BRIDGE_DATA_TABLE_SORT_V1 &&
               exact.payload.data_table_interaction.value.sort.column == expected->column &&
               exact.payload.data_table_interaction.value.sort.direction == expected->direction &&
               exact.payload.data_table_interaction.source ==
                   CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1 &&
               exact.payload.data_table_interaction.flags ==
                   (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
        changed = await_notification(app, 0);
        assert(changed.payload_kind == CUI_BRIDGE_PAYLOAD_TABLE &&
               changed.node.slot == table.slot && changed.node.generation == table.generation &&
               changed.payload.table.reason == CUI_BRIDGE_TABLE_SORT &&
               changed.payload.table.sort_column == expected->column &&
               changed.payload.table.sort_direction == expected->direction &&
               changed.payload.table.row == 0);
        assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK); /* Repaint must not repeat a notice. */
        send_byte(output, 'd');
    }
    send_byte(output, 'a');
    expect_byte(command, 'a');
    const cui_bridge_notification_v1 exact = await_notification(app, table_mask);
    assert(exact.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION &&
           exact.payload.data_table_interaction.reason == CUI_BRIDGE_DATA_TABLE_SELECTION_V1 &&
           exact.payload.data_table_interaction.value.selection.row == keys[1] &&
           exact.payload.data_table_interaction.source ==
               CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1);
    const cui_bridge_notification_v1 cell = await_notification(app, table_mask);
    assert(cell.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION &&
           cell.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
           cell.payload.data_table_interaction.reason == CUI_BRIDGE_DATA_TABLE_ACTIVATE_V1 &&
           cell.payload.data_table_interaction.value.target.row == keys[1] &&
           cell.payload.data_table_interaction.source ==
               CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1 &&
           cell.frame_sequence == exact.frame_sequence);
    changed = await_notification(app, 0);
    assert(changed.payload_kind == CUI_BRIDGE_PAYLOAD_TABLE && changed.node.slot == table.slot &&
           changed.node.generation == table.generation &&
           changed.payload.table.reason == CUI_BRIDGE_TABLE_SELECTION &&
           changed.payload.table.sort_column == 2 && changed.payload.table.row == keys[1] &&
           changed.payload.table.column == 2);
    check_native_table_selection_set(app, table, keys[1], command, output);
    send_byte(output, 'b');
    expect_byte(command, 'b');
    const cui_bridge_notification_v1 row_header =
        await_notification(app, CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1);
    assert(row_header.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_ROW_HEADER &&
           row_header.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && row_header.node.slot == table.slot &&
           row_header.node.generation == table.generation &&
           row_header.payload.data_table_row_header.reason ==
               CUI_BRIDGE_DATA_TABLE_ROW_HEADER_ACTIVATE_V1 &&
           row_header.payload.data_table_row_header.row == keys[0] &&
           row_header.payload.data_table_row_header.source ==
               CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1 &&
           row_header.payload.data_table_row_header.flags ==
               (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
    uint32_t row, column, sort, direction;
    assert(cui_bridge_data_table_get_state(app, table, &row, &column, &sort, &direction) ==
           CUI_BRIDGE_OK);
    assert(row == keys[1] && column == 2);
    send_byte(output, 'w');
    expect_byte(command, 'w');
    changed = await_notification(app, table_mask);
    assert(changed.node.slot == watch.slot && changed.node.generation == watch.generation &&
           changed.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           changed.payload_kind == CUI_BRIDGE_PAYLOAD_BOOLEAN && changed.payload.boolean_value);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_poll_notification_v1(app, sizeof changed, &changed, text, sizeof text,
                                           &required) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_data_table_get_state(app, table, &row, &column, &sort, &direction) ==
               CUI_BRIDGE_OK &&
           row == keys[1] && column == 2);
    send_byte(output, 'w');
    assert(cui_bridge_node_remove(app, tree) == CUI_BRIDGE_OK);
    check_native_scalar_controls(app, root, command, output);
    check_native_disclosures(app, root, command, output);
    check_native_scrollbar(app, root, command, output);
    check_native_scroll_reveal(app, root, command, output);
    check_native_virtual_reveal(app, root, command, output);
    check_native_table_reveal(app, root, command, output);
    check_native_tree_reveal(app, root, command, output);
    check_native_message_reveal(app, root, command, output);
    check_native_combobox(app, root, command, output);
    check_native_command(app, root, command, output);
    check_native_sidebar(app, root, command, output);
    check_native_number_draft(app, root, command, output);
    cui_bridge_node input;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_INPUT, input_label, &input) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, input, input_value) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, 'f');
    expect_byte(command, 'f');
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    SDL_Window *focused = SDL_GetKeyboardFocus();
    assert(focused);
    SDL_Event select_all = {.key = {.type = SDL_EVENT_KEY_DOWN,
                                    .windowID = SDL_GetWindowID(focused),
                                    .key = SDLK_A,
                                    .mod = SDL_KMOD_CTRL,
                                    .down = true}};
    assert(SDL_PeepEvents(&select_all, 1, SDL_ADDEVENT, 0, 0) == 1);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, 'f');
    const unsigned input_passes = hebrew_font ? 16 : 14;
    for (unsigned pass = 0; pass < input_passes; ++pass) {
        expect_byte(command, 'f');
        if (pass == 0) {
            const cui_bridge_input_layout_v1 layout = {.struct_size = sizeof layout,
                                                       .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1,
                                                       .width = 360,
                                                       .text_align = CUI_BRIDGE_INPUT_ALIGN_END_V1};
            assert(cui_bridge_input_configure_layout_v1(app, input, &layout) == CUI_BRIDGE_OK);
        }
        if (pass == 2)
            assert(cui_bridge_set_text(app, input, "Changed") == CUI_BRIDGE_OK);
        if (pass == 4)
            assert(cui_bridge_set_text(app, input, "Current") == CUI_BRIDGE_OK);
        if (pass == 7) {
            const cui_bridge_input_layout_v1 layout = {.struct_size = sizeof layout,
                                                       .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1,
                                                       .width = 54};
            assert(cui_bridge_input_configure_layout_v1(app, input, &layout) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_text(app, input, input_value) == CUI_BRIDGE_OK);
        }
        if (pass == 10 || pass == 11) {
            SDL_Event ime = {.edit = {.type = SDL_EVENT_TEXT_EDITING,
                                      .windowID = SDL_GetWindowID(focused),
                                      .text = pass == 10 ? "preedit" : "",
                                      .start = pass == 10 ? 7 : 0}};
            assert(SDL_PeepEvents(&ime, 1, SDL_ADDEVENT, 0, 0) == 1);
        }
        if (pass == 12) {
            const cui_bridge_input_layout_v1 layout = {.struct_size = sizeof layout,
                                                       .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1,
                                                       .width = 250};
            assert(cui_bridge_input_configure_layout_v1(app, input, &layout) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_text(app, input, mixed_script_value) == CUI_BRIDGE_OK);
        }
        if (pass == 14)
            assert(cui_bridge_set_text(app, input, bidi_input_value) == CUI_BRIDGE_OK);
        assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
        send_byte(output, 'f');
    }
    for (unsigned pass = 0; pass < 10; ++pass) {
        expect_byte(command, 'k');
        if (pass == 0)
            assert(cui_bridge_set_text(app, input, "Aq́zz") == CUI_BRIDGE_OK);
        if (pass == 3) {
            SDL_Event undo = {.key = {.type = SDL_EVENT_KEY_DOWN,
                                      .windowID = SDL_GetWindowID(focused),
                                      .key = SDLK_Z,
                                      .mod = SDL_KMOD_CTRL,
                                      .down = true}};
            assert(SDL_PeepEvents(&undo, 1, SDL_ADDEVENT, 0, 0) == 1);
        }
        if (pass == 4) {
            assert(cui_bridge_set_text(app, input, "Aq́zz") == CUI_BRIDGE_OK);
            assert(cui_bridge_clipboard_set(app, "before") == CUI_BRIDGE_OK);
        }
        if (pass == 8) {
            assert(cui_bridge_set_text(app, input, "Current") == CUI_BRIDGE_OK);
            assert(cui_bridge_clipboard_set(app, "before") == CUI_BRIDGE_OK);
        }
        if (pass == 9)
            assert(cui_bridge_set_text(app, input,
                                       hebrew_font ? bidi_input_value : mixed_script_value) ==
                   CUI_BRIDGE_OK);
        cui_bridge_status step = cui_bridge_step(app, 0);
        if (step != CUI_BRIDGE_OK)
            fprintf(stderr, "AT-SPI Input range pass %u failed with bridge status %d\n", pass,
                    step);
        assert(step == CUI_BRIDGE_OK);
        if (pass >= 5 && pass <= 8) {
            char text[16];
            uint32_t length;
            assert(cui_bridge_clipboard_get(app, text, sizeof text, &length) == CUI_BRIDGE_OK);
            assert(!strcmp(text, pass == 8 ? "before" : "q́"));
        }
        send_byte(output, 'k');
    }
    expect_byte(command, 'v');
    const cui_bridge_input_layout_v1 readonly_input = {.struct_size = sizeof readonly_input,
                                                       .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1,
                                                       .width = 250,
                                                       .flags = CUI_BRIDGE_INPUT_READONLY_V1};
    assert(cui_bridge_input_configure_layout_v1(app, input, &readonly_input) == CUI_BRIDGE_OK);
    assert(SDL_PeepEvents(&select_all, 1, SDL_ADDEVENT, 0, 0) == 1);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    /* The SDL poll reads the preceding finalized text owner. */
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(!SDL_TextInputActive(focused));
    send_byte(output, 'v');
    expect_byte(command, 'v');
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, 'v');
    expect_byte(command, 'l');
    assert(cui_bridge_node_remove(app, input) == CUI_BRIDGE_OK);
    cui_bridge_node notes, notes_row;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_ROW, "Notes layout", &notes_row) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, notes_row, CUI_BRIDGE_TEXTAREA, notes_label, &notes) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, notes, notes_value) == CUI_BRIDGE_OK);
    for (unsigned pass = 0; pass < 12; ++pass) {
        if (pass == 10)
            assert(cui_bridge_set_text(app, notes, unwrapped_notes_value) == CUI_BRIDGE_OK);
        if (pass == 4)
            assert(cui_bridge_set_text(app, notes, wrapped_notes_value) == CUI_BRIDGE_OK);
        if (pass == 6) {
            char text[sizeof long_word_prefix + sizeof long_word_suffix];
            snprintf(text, sizeof text, "%s%s", long_word_prefix, long_word_suffix);
            assert(cui_bridge_set_text(app, notes, text) == CUI_BRIDGE_OK);
        }
        if (pass == 8)
            assert(cui_bridge_set_visual_size(app, notes_row, 300, 0) == CUI_BRIDGE_OK);
        if ((pass >= 4 && pass <= 6) || pass == 8 || pass == 10) {
            const bool grow = pass >= 8;
            const cui_bridge_textarea_layout_v1 layout = {
                .struct_size = sizeof layout,
                .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                .width = grow        ? -1
                         : pass == 4 ? 132
                                     : 440,
                .height = grow ? 58 : 100,
                .flags = pass == 6 || pass == 10 ? CUI_BRIDGE_TEXTAREA_NO_WRAP_V1 : 0};
            assert(cui_bridge_textarea_configure_layout_v1(app, notes, &layout) == CUI_BRIDGE_OK);
        }
        assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
        send_byte(output, 'l');
        expect_byte(command, 'l');
    }
    for (unsigned pass = 0; pass < 4; ++pass) {
        expect_byte(command, 'k');
        assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
        if (pass == 0 || pass == 3) {
            char text[16];
            uint32_t length;
            assert(cui_bridge_clipboard_get(app, text, sizeof text, &length) == CUI_BRIDGE_OK);
            assert(!strcmp(text, "ne\nT"));
        }
        if (pass == 2)
            assert(cui_bridge_clipboard_set(app, "before") == CUI_BRIDGE_OK);
        send_byte(output, 'k');
    }
    expect_byte(command, 'v');
    const cui_bridge_textarea_layout_v1 readonly_notes = {.struct_size = sizeof readonly_notes,
                                                          .schema_version =
                                                              CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                          .width = 132,
                                                          .height = 100,
                                                          .flags = CUI_BRIDGE_TEXTAREA_READONLY_V1};
    assert(cui_bridge_textarea_configure_layout_v1(app, notes, &readonly_notes) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, notes, wrapped_notes_value) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(!SDL_TextInputActive(focused));
    send_byte(output, 'v');
    expect_byte(command, 'f');
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    SDL_FlushEvents(SDL_EVENT_USER, SDL_EVENT_LAST);
    send_byte(output, 'p');
    expect_byte(command, 'h');
    /* Confirm the new access request posted a wake, without stepping to drain it. */
    for (int attempt = 0; !SDL_HasEvents(SDL_EVENT_USER, SDL_EVENT_LAST) && attempt < 100;
         ++attempt)
        SDL_Delay(10);
    assert(SDL_HasEvents(SDL_EVENT_USER, SDL_EVENT_LAST));
    assert(cui_bridge_set_window_visible(app, 0) == CUI_BRIDGE_OK);
    send_byte(output, 'h'); /* No removal frame is needed when the window is hidden. */

    expect_byte(command, 'r');
    assert(cui_bridge_set_window_visible(app, 1) == CUI_BRIDGE_OK);
    idle_probe probe = {.output = output};
    assert(SDL_AddHintCallback(SDL_HINT_MAIN_CALLBACK_RATE, observe_idle, &probe));
    thrd_t quitter;
    assert(thrd_create(&quitter, request_quit, &command) == thrd_success);
    assert(cui_bridge_run(app, NULL, NULL) == CUI_BRIDGE_CLOSED);
    assert(thrd_join(quitter, NULL) == thrd_success);
    SDL_RemoveHintCallback(SDL_HINT_MAIN_CALLBACK_RATE, observe_idle, &probe);
    cui_bridge_destroy(app);
    return 0;
}

static AtspiAccessible *find_named_role(AtspiAccessible *root, const char *name, unsigned depth,
                                        AtspiRole role) {
    if (depth > 5)
        return NULL;
    atspi_accessible_clear_cache_single(root);
    char *label = atspi_accessible_get_name(root, NULL);
    bool match = label && !strcmp(label, name);
    g_free(label);
    if (match && (role == ATSPI_ROLE_INVALID || atspi_accessible_get_role(root, NULL) == role))
        return g_object_ref(root);
    int count = atspi_accessible_get_child_count(root, NULL);
    for (int i = 0; i < count; ++i) {
        AtspiAccessible *child = atspi_accessible_get_child_at_index(root, i, NULL);
        if (!child)
            continue;
        AtspiAccessible *found = find_named_role(child, name, depth + 1, role);
        g_object_unref(child);
        if (found)
            return found;
    }
    return NULL;
}

static AtspiAccessible *find_named(AtspiAccessible *root, const char *name, unsigned depth) {
    return find_named_role(root, name, depth, ATSPI_ROLE_INVALID);
}

static void check_text_and_caret(AtspiText *text, const char *expected, gint caret) {
    GError *error = NULL;
    char *value = atspi_text_get_text(text, 0, -1, &error);
    if (error || !value || strcmp(value, expected))
        fprintf(stderr, "AT-SPI text expected '%s', got '%s' (%s)\n", expected, value ? value : "",
                error ? error->message : "no transport error");
    assert(!error && value && strcmp(value, expected) == 0);
    g_free(value);
    assert(atspi_text_get_caret_offset(text, &error) == caret && !error);
    assert(atspi_text_get_n_selections(text, &error) == 0 && !error);
}

static bool has_state(AtspiAccessible *node, AtspiStateType state) {
    atspi_accessible_clear_cache_single(node);
    AtspiStateSet *states = atspi_accessible_get_state_set(node);
    assert(states);
    bool result = atspi_state_set_contains(states, state);
    g_object_unref(states);
    return result;
}

/* expected == -1 waits for withdrawal, 0/1 waits for the given value. */
static AtspiAccessible *await_checkbox(AtspiAccessible *desktop, int expected) {
    for (int attempt = 0; attempt < 100; ++attempt) {
        while (g_main_context_iteration(NULL, FALSE)) {
        }
        atspi_accessible_clear_cache(desktop);
        AtspiAccessible *node = find_named(desktop, checkbox_label, 0);
        if (node) {
            if (expected >= 0 && has_state(node, ATSPI_STATE_CHECKED) == (expected != 0))
                return node;
            g_object_unref(node);
        } else if (expected < 0)
            return NULL;
        nanosleep(&(struct timespec){.tv_nsec = 20000000}, NULL);
    }
    assert(!"Retained checkbox did not reach the expected AT-SPI state");
    return NULL;
}

static void click(AtspiAccessible *node) {
    GError *error = NULL;
    AtspiAction *action = atspi_accessible_get_action_iface(node);
    assert(action && atspi_action_get_n_actions(action, &error) == 1 && !error);
    char *name = atspi_action_get_action_name(action, 0, &error);
    assert(name && !strcmp(name, "click") && !error);
    g_free(name);
    assert(atspi_action_do_action(action, 0, &error) && !error);
    g_object_unref(action);
}

static void check_disclosure_focus(AtspiAccessible *desktop, int command, int output) {
    for (size_t i = 0; i < 2; ++i) {
        expect_byte(output, 'A');
        AtspiAccessible *trigger =
            find_named_role(desktop, disclosure_titles[i], 0, ATSPI_ROLE_PUSH_BUTTON);
        assert(trigger && has_state(trigger, ATSPI_STATE_EXPANDABLE) &&
               !has_state(trigger, ATSPI_STATE_EXPANDED) &&
               !has_state(trigger, ATSPI_STATE_HAS_POPUP));
        assert(!find_named(desktop, disclosure_actions[i], 0));
        click(trigger);
        send_byte(command, 'A');
        expect_byte(output, 'B');
        assert(has_state(trigger, ATSPI_STATE_EXPANDED));
        AtspiAccessible *child = find_named(desktop, disclosure_actions[i], 0);
        assert(child);
        AtspiComponent *component = atspi_accessible_get_component_iface(child);
        assert(component && atspi_component_grab_focus(component, NULL));
        g_object_unref(component);
        send_byte(command, 'B');
        expect_byte(output, 'C');
        assert(has_state(child, ATSPI_STATE_FOCUSED));
        g_object_unref(child);
        send_byte(command, 'C');
        expect_byte(output, 'D');
        assert(has_state(trigger, ATSPI_STATE_EXPANDABLE) &&
               !has_state(trigger, ATSPI_STATE_EXPANDED) &&
               has_state(trigger, ATSPI_STATE_FOCUSED));
        assert(!find_named(desktop, disclosure_actions[i], 0));
        g_object_unref(trigger);
        send_byte(command, 'D');
    }
}

static void check_scalar_values(AtspiAccessible *desktop, int command, int output) {
    for (size_t i = 0; i < sizeof scalar_controls / sizeof *scalar_controls; ++i) {
        expect_byte(output, 'R');
        AtspiAccessible *control =
            find_named_role(desktop, scalar_controls[i].label, 0, ATSPI_ROLE_SLIDER);
        assert(control && has_state(control, ATSPI_STATE_ENABLED));
        assert(!has_state(control, ATSPI_STATE_READ_ONLY));
        AtspiValue *value = atspi_accessible_get_value_iface(control);
        assert(value && atspi_value_get_minimum_value(value, NULL) == scalar_controls[i].minimum &&
               atspi_value_get_maximum_value(value, NULL) == scalar_controls[i].maximum &&
               atspi_value_get_current_value(value, NULL) == scalar_controls[i].initial);
        assert(atspi_value_set_current_value(value, scalar_controls[i].requested, NULL));
        send_byte(command, 'R');
        expect_byte(output, 'S');
        assert(atspi_value_get_current_value(value, NULL) == scalar_controls[i].applied);
        assert(!has_state(control, ATSPI_STATE_FOCUSED));
        send_byte(command, 'S');
        g_object_unref(value);
        g_object_unref(control);
    }
}

static void check_number_draft(AtspiAccessible *desktop, int command, int output) {
    expect_byte(output, 'Y');
    AtspiAccessible *number = find_named_role(desktop, number_label, 0, ATSPI_ROLE_ENTRY);
    assert(number && !atspi_accessible_get_text_iface(number));
    AtspiComponent *component = atspi_accessible_get_component_iface(number);
    assert(component && atspi_component_grab_focus(component, NULL));
    g_object_unref(component);
    send_byte(command, 'Y');
    expect_byte(output, 'Y');
    assert(has_state(number, ATSPI_STATE_FOCUSED));
    AtspiText *text = atspi_accessible_get_text_iface(number);
    assert(text);
    check_text_and_caret(text, "16777216.25", 11);
    check_character_point(text, 8, text_character_bounds(text, 8));
    assert(atspi_text_add_selection(text, 9, 11, NULL));
    send_byte(command, 'Y');
    expect_byte(output, 'Y');
    AtspiRange *selection = atspi_text_get_selection(text, 0, NULL);
    assert(selection && selection->start_offset == 9 && selection->end_offset == 11);
    g_boxed_free(ATSPI_TYPE_RANGE, selection);
    AtspiEditableText *edit = atspi_accessible_get_editable_text_iface(number);
    assert(edit && atspi_editable_text_set_text_contents(edit, "１６７７７２１６．７５", NULL));
    send_byte(command, 'Y');
    expect_byte(output, 'Y');
    check_text_and_caret(text, "16777216.75", 11);
    assert(atspi_editable_text_set_text_contents(edit, "invalid", NULL));
    send_byte(command, 'Y');
    expect_byte(output, 'Y');
    check_text_and_caret(text, "16777216.75", 11);
    send_byte(command, 'Y');
    expect_byte(output, 'Y');
    assert(!has_state(number, ATSPI_STATE_FOCUSED) && !atspi_accessible_get_text_iface(number));
    send_byte(command, 'Y');
    g_object_unref(edit);
    g_object_unref(text);
    g_object_unref(number);
}

static void check_scrollbar_value(AtspiAccessible *desktop, int command, int output) {
    expect_byte(output, 'E');
    AtspiAccessible *pane = find_named(desktop, "Scrollable content", 0);
    assert(pane);
    AtspiAccessible *bar = find_named_role(pane, "Vertical scroll", 0, ATSPI_ROLE_SCROLL_BAR);
    assert(bar && has_state(bar, ATSPI_STATE_VERTICAL) && has_state(bar, ATSPI_STATE_ENABLED));
    AtspiValue *value = atspi_accessible_get_value_iface(bar);
    assert(value && atspi_value_get_minimum_value(value, NULL) == 0 &&
           atspi_value_get_maximum_value(value, NULL) == 300 &&
           atspi_value_get_current_value(value, NULL) == 0);
    assert(atspi_value_set_current_value(value, 137.5, NULL));
    send_byte(command, 'E');
    expect_byte(output, 'F');
    assert(atspi_value_get_current_value(value, NULL) == 137.5);
    assert(!has_state(bar, ATSPI_STATE_FOCUSED));
    send_byte(command, 'F');
    expect_byte(output, 'G');
    assert(!has_state(bar, ATSPI_STATE_ENABLED));
    (void)atspi_value_set_current_value(value, 25, NULL);
    send_byte(command, 'G');
    g_object_unref(value);
    g_object_unref(bar);
    g_object_unref(pane);
}

static AtspiRect component_bounds(AtspiComponent *c) {
    GError *error = NULL;
    AtspiRect *r = atspi_component_get_extents(c, ATSPI_COORD_TYPE_WINDOW, &error);
    assert(!error && r);
    const AtspiRect copy = *r;
    g_free(r);
    return copy;
}
static void check_scroll_reveal(AtspiAccessible *desktop, int command, int output) {
    expect_byte(output, '1');
    AtspiAccessible *pane = find_named(desktop, "Scrollable content", 0);
    assert(pane && !find_named_role(pane, "Vertical scroll", 0, ATSPI_ROLE_SCROLL_BAR));
    AtspiAccessible *child = find_named(pane, "Details offscreen", 0);
    assert(child);
    AtspiComponent *viewport = atspi_accessible_get_component_iface(pane);
    AtspiComponent *component = atspi_accessible_get_component_iface(child);
    assert(viewport && component);
    const AtspiRect panel = component_bounds(viewport);
    assert(component_bounds(component).y >= panel.y + panel.height);

    GError *error = NULL;
    assert(atspi_component_scroll_to(component, ATSPI_SCROLL_ANYWHERE, &error) && !error);
    send_byte(command, '1');
    expect_byte(output, '2');
    const AtspiRect nearest = component_bounds(component);
    assert(nearest.y >= panel.y && nearest.y + nearest.height == panel.y + panel.height);
    assert(!has_state(child, ATSPI_STATE_FOCUSED));
    assert(atspi_component_scroll_to(component, ATSPI_SCROLL_TOP_EDGE, &error) && !error);
    send_byte(command, '2');
    expect_byte(output, '3');
    assert(component_bounds(component).y == panel.y);
    assert(!has_state(child, ATSPI_STATE_FOCUSED));
    send_byte(command, '3');
    g_object_unref(component);
    g_object_unref(viewport);
    g_object_unref(child);
    g_object_unref(pane);
}

static void check_virtual_reveal(AtspiAccessible *desktop, int command, int output) {
    expect_byte(output, '4');
    AtspiAccessible *pane = find_named(desktop, "Scrollable content", 0);
    assert(pane && !find_named_role(pane, "Vertical scroll", 0, ATSPI_ROLE_SCROLL_BAR));
    AtspiAccessible *child = find_named_role(pane, "mail-2", 0, ATSPI_ROLE_LIST_ITEM);
    assert(child && !find_named(pane, "mail-5", 0));
    AtspiComponent *viewport = atspi_accessible_get_component_iface(pane);
    AtspiComponent *component = atspi_accessible_get_component_iface(child);
    assert(viewport && component);
    const AtspiRect panel = component_bounds(viewport);
    const AtspiRect before = component_bounds(component);
    assert(before.y >= panel.y + panel.height);

    GError *error = NULL;
    assert(atspi_component_scroll_to(component, ATSPI_SCROLL_ANYWHERE, &error) && !error);
    send_byte(command, '4');
    expect_byte(output, '5');
    const AtspiRect after = component_bounds(component);
    assert(after.y >= panel.y && after.y + after.height == panel.y + panel.height);
    assert(!has_state(child, ATSPI_STATE_FOCUSED));
    send_byte(command, '5');
    g_object_unref(component);
    g_object_unref(viewport);
    g_object_unref(child);
    g_object_unref(pane);
}

static void check_table_reveal(AtspiAccessible *desktop, int command, int output) {
    expect_byte(output, '6');
    AtspiAccessible *table = find_named_role(desktop, "Mounted reports", 0, ATSPI_ROLE_TABLE);
    assert(table);
    AtspiAccessible *body = find_named(table, "Rows", 0);
    AtspiAccessible *cell = find_named_role(table, "Review pending", 0, ATSPI_ROLE_TABLE_CELL);
    AtspiAccessible *header = find_named_role(table, "Title", 0, ATSPI_ROLE_COLUMN_HEADER);
    assert(body && cell && header && !find_named(table, "Later", 0));
    AtspiComponent *viewport = atspi_accessible_get_component_iface(body);
    AtspiComponent *component = atspi_accessible_get_component_iface(cell);
    AtspiComponent *pinned = atspi_accessible_get_component_iface(header);
    assert(viewport && component && pinned);
    const AtspiRect panel = component_bounds(viewport);
    const AtspiRect before = component_bounds(component);
    const AtspiRect fixed = component_bounds(pinned);
    assert(before.x + before.width > panel.x + panel.width &&
           before.y + before.height > panel.y + panel.height);
    assert(atspi_component_scroll_to(component, ATSPI_SCROLL_ANYWHERE, NULL));
    send_byte(command, '6');
    expect_byte(output, '7');
    const AtspiRect after = component_bounds(component);
    assert(after.x + after.width == panel.x + panel.width &&
           after.y + after.height == panel.y + panel.height);
    assert(component_bounds(pinned).x == fixed.x && !has_state(cell, ATSPI_STATE_FOCUSED) &&
           !has_state(cell, ATSPI_STATE_SELECTED));
    send_byte(command, '7');
    g_object_unref(pinned);
    g_object_unref(component);
    g_object_unref(viewport);
    g_object_unref(header);
    g_object_unref(cell);
    g_object_unref(body);
    g_object_unref(table);
}

static void check_message_reveal(AtspiAccessible *desktop, int command, int output) {
    expect_byte(output, '[');
    AtspiAccessible *target =
        find_named_role(desktop, "Archive message 4", 0, ATSPI_ROLE_LIST_ITEM);
    assert(target);
    AtspiAccessible *log = atspi_accessible_get_parent(target, NULL);
    assert(log && !find_named_role(log, "Vertical scroll", 0, ATSPI_ROLE_SCROLL_BAR));
    AtspiComponent *viewport = atspi_accessible_get_component_iface(log);
    AtspiComponent *component = atspi_accessible_get_component_iface(target);
    assert(viewport && component);
    const AtspiRect panel = component_bounds(viewport);
    assert(component_bounds(component).y >= panel.y + panel.height);
    assert(atspi_component_grab_focus(viewport, NULL));
    send_byte(command, '[');
    expect_byte(output, ']');
    atspi_accessible_clear_cache_single(log);
    assert(has_state(log, ATSPI_STATE_FOCUSED));

    assert(atspi_component_scroll_to(component, ATSPI_SCROLL_TOP_EDGE, NULL));
    send_byte(command, ']');
    expect_byte(output, '!');
    assert(component_bounds(component).y == panel.y);
    atspi_accessible_clear_cache_single(log);
    assert(has_state(log, ATSPI_STATE_FOCUSED) && !has_state(target, ATSPI_STATE_FOCUSED));
    send_byte(command, '!');
    g_object_unref(component);
    g_object_unref(viewport);
    g_object_unref(log);
    g_object_unref(target);
}

static void check_tree_reveal(AtspiAccessible *desktop, int command, int output) {
    expect_byte(output, '8');
    AtspiAccessible *target =
        find_named_role(desktop, "Reveal partial item", 0, ATSPI_ROLE_TREE_ITEM);
    assert(target);
    AtspiAccessible *tree = atspi_accessible_get_parent(target, NULL);
    assert(tree && atspi_accessible_get_role(tree, NULL) == ATSPI_ROLE_TREE);
    assert(!find_named(tree, "Reveal unmounted item", 0));
    assert(!find_named_role(tree, "Vertical scroll", 0, ATSPI_ROLE_SCROLL_BAR));
    AtspiAccessible *selected =
        find_named_role(tree, "Reveal selected item", 0, ATSPI_ROLE_TREE_ITEM);
    assert(selected && has_state(selected, ATSPI_STATE_SELECTED));
    AtspiComponent *focus = atspi_accessible_get_component_iface(selected);
    AtspiComponent *viewport = atspi_accessible_get_component_iface(tree);
    AtspiComponent *component = atspi_accessible_get_component_iface(target);
    assert(focus && viewport && component);
    assert(atspi_component_grab_focus(focus, NULL));
    send_byte(command, '8');
    expect_byte(output, '9');
    atspi_accessible_clear_cache_single(selected);
    assert(has_state(selected, ATSPI_STATE_FOCUSED));

    const AtspiRect panel = component_bounds(viewport);
    const AtspiRect before = component_bounds(component);
    assert(before.y < panel.y + panel.height && before.y + before.height > panel.y + panel.height);
    assert(atspi_component_scroll_to(component, ATSPI_SCROLL_ANYWHERE, NULL));
    send_byte(command, '9');
    expect_byte(output, '0');
    const AtspiRect after = component_bounds(component);
    assert(after.y >= panel.y && after.y + after.height == panel.y + panel.height);
    atspi_accessible_clear_cache_single(selected);
    atspi_accessible_clear_cache_single(target);
    assert(has_state(selected, ATSPI_STATE_FOCUSED) && has_state(selected, ATSPI_STATE_SELECTED));
    assert(!has_state(target, ATSPI_STATE_FOCUSED) && !has_state(target, ATSPI_STATE_SELECTED));
    send_byte(command, '0');
    g_object_unref(focus);
    g_object_unref(viewport);
    g_object_unref(component);
    g_object_unref(selected);
    g_object_unref(tree);
    g_object_unref(target);
}

static void check_combobox_query_geometry(AtspiAccessible *desktop, int command, int output) {
    expect_byte(output, 'H');
    AtspiAccessible *combo = find_named_role(desktop, "Find a report", 0, ATSPI_ROLE_COMBO_BOX);
    assert(combo);
    AtspiComponent *component = atspi_accessible_get_component_iface(combo);
    assert(component && atspi_component_grab_focus(component, NULL));
    g_object_unref(component);
    send_byte(command, 'H');
    expect_byte(output, 'I');
    assert(has_state(combo, ATSPI_STATE_EXPANDED));
    AtspiText *query = atspi_accessible_get_text_iface(combo);
    assert(query && atspi_text_get_character_count(query, NULL) == 2);
    const AtspiRect before = text_character_bounds(query, 1);
    check_character_point(query, 1, before);
    AtspiAccessible *option = find_named(desktop, "Résumé report", 0);
    assert(option);
    click(option);
    g_object_unref(option);
    send_byte(command, 'I');
    expect_byte(output, 'J');
    assert(!has_state(combo, ATSPI_STATE_EXPANDED) && has_state(combo, ATSPI_STATE_FOCUSED));
    const AtspiRect after = text_character_bounds(query, 1);
    assert(after.x == before.x && after.y == before.y && after.width == before.width &&
           after.height == before.height);
    check_character_point(query, 1, after);

    AtspiEditableText *editable = atspi_accessible_get_editable_text_iface(combo);
    assert(editable && atspi_editable_text_set_text_contents(editable, "Résumé", NULL));
    send_byte(command, 'J');
    expect_byte(output, 'J');
    assert(has_state(combo, ATSPI_STATE_EXPANDED));
    check_text_and_caret(query, "Résumé", 6);
    assert(atspi_editable_text_cut_text(editable, 0, 2, NULL));
    send_byte(command, 'J');
    expect_byte(output, 'J');
    check_text_and_caret(query, "sumé", 0);
    assert(atspi_editable_text_paste_text(editable, 0, NULL));
    send_byte(command, 'J');
    expect_byte(output, 'J');
    check_text_and_caret(query, "Résumé", 2);
    g_object_unref(editable);
    g_object_unref(query);
    g_object_unref(combo);
    send_byte(command, 'J');
}

static void edit_native_command_query(AtspiAccessible *desktop, int command, int output) {
    expect_byte(output, 'K');
    AtspiAccessible *field = find_named_role(desktop, "Find an action", 0, ATSPI_ROLE_ENTRY);
    assert(field);
    AtspiComponent *component = atspi_accessible_get_component_iface(field);
    assert(component && atspi_component_grab_focus(component, NULL));
    g_object_unref(component);
    send_byte(command, 'K');
    expect_byte(output, 'L');
    atspi_accessible_clear_cache_single(field);
    AtspiText *query = atspi_accessible_get_text_iface(field);
    AtspiEditableText *editable = atspi_accessible_get_editable_text_iface(field);
    assert(query);
    assert(editable);
    assert(atspi_editable_text_set_text_contents(editable, "Inspect", NULL));
    send_byte(command, 'L');
    expect_byte(output, 'M');
    check_text_and_caret(query, "Inspect", 7);
    g_object_unref(editable);
    g_object_unref(query);
    g_object_unref(field);
    send_byte(command, 'M');
}

static void check_sidebar_actions(AtspiAccessible *desktop, int command, int output) {
    expect_byte(output, 'n');
    AtspiAccessible *sidebar = find_named(desktop, "Sidebar", 0);
    assert(sidebar);
    AtspiAccessible *home = find_named_role(sidebar, sidebar_home_label, 0, ATSPI_ROLE_TREE_ITEM);
    AtspiAccessible *branch =
        find_named_role(sidebar, sidebar_branch_label, 0, ATSPI_ROLE_TREE_ITEM);
    AtspiAccessible *caret = find_named_role(sidebar, "Toggle submenu", 0, ATSPI_ROLE_PUSH_BUTTON);
    assert(home && branch && caret);
    assert(has_state(home, ATSPI_STATE_SELECTED));
    assert(!has_state(home, ATSPI_STATE_EXPANDABLE));
    assert(has_state(branch, ATSPI_STATE_EXPANDABLE) && !has_state(branch, ATSPI_STATE_EXPANDED));
    assert(has_state(caret, ATSPI_STATE_EXPANDABLE) && !has_state(caret, ATSPI_STATE_EXPANDED));
    assert(!find_named(sidebar, sidebar_item_label, 0));
    click(caret);
    send_byte(command, 'n');
    expect_byte(output, 'n');

    AtspiAccessible *item = find_named_role(sidebar, sidebar_item_label, 0, ATSPI_ROLE_TREE_ITEM);
    AtspiAccessible *disabled =
        find_named_role(sidebar, sidebar_disabled_label, 0, ATSPI_ROLE_TREE_ITEM);
    assert(item);
    assert(disabled);
    assert(has_state(branch, ATSPI_STATE_EXPANDED) && has_state(caret, ATSPI_STATE_EXPANDED));
    assert(!has_state(item, ATSPI_STATE_EXPANDABLE) &&
           !has_state(disabled, ATSPI_STATE_EXPANDABLE));
    g_object_unref(caret);
    assert(!has_state(disabled, ATSPI_STATE_SELECTABLE));
    assert(!has_state(disabled, ATSPI_STATE_ENABLED) &&
           !has_state(disabled, ATSPI_STATE_SENSITIVE));
    assert(has_state(item, ATSPI_STATE_ENABLED) && has_state(item, ATSPI_STATE_SENSITIVE));
    AtspiAction *action = atspi_accessible_get_action_iface(disabled);
    if (action) {
        assert(atspi_action_get_n_actions(action, NULL) == 0);
        g_object_unref(action);
    }
    g_object_unref(disabled);
    assert(has_state(home, ATSPI_STATE_SELECTED));
    AtspiComponent *component = atspi_accessible_get_component_iface(home);
    assert(component && atspi_component_grab_focus(component, NULL));
    g_object_unref(component);
    click(item);
    send_byte(command, 'n');
    expect_byte(output, 'n');
    assert(has_state(home, ATSPI_STATE_FOCUSED) && !has_state(home, ATSPI_STATE_SELECTED));
    assert(has_state(item, ATSPI_STATE_SELECTED) && !has_state(item, ATSPI_STATE_FOCUSED));

    AtspiAccessible *body = find_named(sidebar, "Scrollable content", 0);
    AtspiAccessible *destination =
        find_named_role(sidebar, "Sidebar destination", 0, ATSPI_ROLE_TREE_ITEM);
    assert(body && destination &&
           !find_named_role(body, "Vertical scroll", 0, ATSPI_ROLE_SCROLL_BAR));
    assert(!has_state(destination, ATSPI_STATE_SELECTED));
    AtspiComponent *viewport = atspi_accessible_get_component_iface(body);
    component = atspi_accessible_get_component_iface(destination);
    assert(viewport && component);
    const AtspiRect bounds = component_bounds(viewport);
    assert(component_bounds(component).y >= bounds.y + bounds.height);
    GError *error = NULL;
    assert(atspi_component_scroll_to(component, ATSPI_SCROLL_ANYWHERE, &error) && !error);
    send_byte(command, 'n');
    expect_byte(output, 'n');
    const AtspiRect revealed = component_bounds(component);
    assert(revealed.y >= bounds.y && revealed.y + revealed.height == bounds.y + bounds.height);
    assert(has_state(home, ATSPI_STATE_FOCUSED) && has_state(item, ATSPI_STATE_SELECTED));
    assert(!has_state(destination, ATSPI_STATE_FOCUSED) &&
           !has_state(destination, ATSPI_STATE_SELECTED));
    g_object_unref(component);
    g_object_unref(viewport);
    g_object_unref(destination);
    g_object_unref(body);
    g_object_unref(item);
    g_object_unref(home);
    g_object_unref(branch);
    g_object_unref(sidebar);
}

static void record_sort_announcement(AtspiEvent *event, void *user) {
    size_t *count = user;
    const char *message = g_value_get_string(&event->any_data);
    assert(*count < sizeof table_sort_cases / sizeof table_sort_cases[0]);
    assert(message && !strcmp(message, table_sort_cases[*count].announcement));
    assert(event->detail1 == 1); /* Polite in the AT-SPI Announcement protocol. */
    ++*count;
    g_boxed_free(ATSPI_TYPE_EVENT, event);
}

static void expect_description(AtspiAccessible *node, const char *text) {
    atspi_accessible_clear_cache_single(node);
    char *description = atspi_accessible_get_description(node, NULL);
    assert(description && !strcmp(description, text));
    g_free(description);
}

static void check_table_sort(AtspiAccessible *table, size_t *count, int command, int output) {
    AtspiAccessible *headers[] = {find_named(table, "Filename", 0),
                                  find_named(table, table_header_label, 0)};
    for (size_t i = 0; i < sizeof headers / sizeof headers[0]; ++i) {
        assert(headers[i] &&
               atspi_accessible_get_role(headers[i], NULL) == ATSPI_ROLE_COLUMN_HEADER);
        expect_description(headers[i], "");
    }
    for (size_t i = 0; i < sizeof table_sort_cases / sizeof table_sort_cases[0]; ++i) {
        const table_sort_case *expected = &table_sort_cases[i];
        unsigned index = expected->column - 1;
        char *name = atspi_accessible_get_name(headers[index], NULL);
        assert(name && !strcmp(name, expected->heading));
        g_free(name);
        click(headers[index]);
        send_byte(command, 'd');
        expect_byte(output, 'd');
        for (unsigned wait = 0; *count == i && wait < 200; ++wait) {
            while (g_main_context_iteration(NULL, FALSE)) {
            }
            if (*count == i)
                nanosleep(&(struct timespec){.tv_nsec = 5000000}, NULL);
        }
        assert(*count == i + 1);
        expect_description(headers[index], expected->description);
        expect_description(headers[1 - index], "");
    }
    g_object_unref(headers[0]);
    g_object_unref(headers[1]);
}

int main(int argc, char **argv) {
    if (argc == 4 && !strcmp(argv[1], "--provider"))
        return provider(atoi(argv[2]), atoi(argv[3]));
    int command[2], output[2];
    assert(pipe(command) == 0 && pipe(output) == 0);
    pid_t child = fork();
    assert(child >= 0);
    if (!child) {
        close(command[1]);
        close(output[0]);
        char a[32], b[32];
        snprintf(a, sizeof a, "%d", command[0]);
        snprintf(b, sizeof b, "%d", output[1]);
        execl(argv[0], argv[0], "--provider", a, b, (char *)NULL);
        _exit(127);
    }
    close(command[0]);
    close(output[1]);
    assert(atspi_init() == 0);
    atspi_set_timeout(2000, 2000);
    AtspiAccessible *desktop = atspi_get_desktop(0);
    assert(desktop);
    expect_byte(output[0], 'h');
    assert(!await_checkbox(desktop, -1));
    send_byte(command[1], 's');
    expect_byte(output[0], 's');
    AtspiAccessible *node = await_checkbox(desktop, 0);
    assert(node && atspi_accessible_get_role(node, NULL) == ATSPI_ROLE_CHECK_BOX);
    click(node);
    g_object_unref(node);
    AtspiAccessible *thumb = find_named(desktop, volume_thumb_label, 0);
    assert(thumb && atspi_accessible_get_role(thumb, NULL) == ATSPI_ROLE_SLIDER);
    AtspiValue *value = atspi_accessible_get_value_iface(thumb);
    assert(value && atspi_value_get_current_value(value, NULL) == .25);
    assert(atspi_value_set_current_value(value, .75, NULL));
    g_object_unref(value);
    g_object_unref(thumb);
    send_byte(command[1], 'c');
    expect_byte(output[0], 't');
    AtspiAccessible *leaf = find_named(desktop, tree_leaf_label, 0);
    assert(leaf && atspi_accessible_get_role(leaf, NULL) == ATSPI_ROLE_TREE_ITEM);
    click(leaf);
    g_object_unref(leaf);
    send_byte(command[1], 't');
    expect_byte(output[0], 'y');
    leaf = find_named(desktop, tree_leaf_label, 0);
    assert(leaf);
    AtspiAccessible *tree = atspi_accessible_get_parent(leaf, NULL);
    assert(tree && atspi_accessible_get_role(tree, NULL) == ATSPI_ROLE_TREE);
    atspi_accessible_clear_cache_single(tree);
    assert(has_state(tree, ATSPI_STATE_MULTISELECTABLE));
    AtspiAccessible *first = find_named_role(tree, "Index", 0, ATSPI_ROLE_TREE_ITEM);
    assert(first && has_state(first, ATSPI_STATE_SELECTED));
    atspi_accessible_clear_cache_single(leaf);
    assert(!has_state(leaf, ATSPI_STATE_SELECTED));
    click(leaf);
    send_byte(command[1], 'y');
    expect_byte(output[0], 'y');
    atspi_accessible_clear_cache_single(first);
    atspi_accessible_clear_cache_single(leaf);
    assert(has_state(first, ATSPI_STATE_SELECTED) && has_state(leaf, ATSPI_STATE_SELECTED));
    assert(has_state(first, ATSPI_STATE_EXPANDABLE) && !has_state(first, ATSPI_STATE_EXPANDED));
    assert(!has_state(first, ATSPI_STATE_HAS_POPUP) && !has_state(leaf, ATSPI_STATE_EXPANDABLE));
    for (unsigned step = 0; step < 2; ++step) {
        const bool opening = step == 0;
        AtspiAccessible *caret =
            find_named_role(first, opening ? "Expand" : "Collapse", 0, ATSPI_ROLE_PUSH_BUTTON);
        assert(caret && has_state(caret, ATSPI_STATE_EXPANDABLE));
        assert(has_state(caret, ATSPI_STATE_EXPANDED) != opening);
        click(caret);
        g_object_unref(caret);
        send_byte(command[1], 'v');
        expect_byte(output[0], 'v');
        assert(has_state(first, ATSPI_STATE_EXPANDABLE));
        assert(has_state(first, ATSPI_STATE_EXPANDED) == opening);
        AtspiAccessible *child = find_named_role(first, tree_child_label, 0, ATSPI_ROLE_TREE_ITEM);
        assert((child != NULL) == opening);
        if (child) {
            assert(!has_state(child, ATSPI_STATE_EXPANDABLE));
            g_object_unref(child);
        }
    }
    g_object_unref(first);
    g_object_unref(tree);
    g_object_unref(leaf);
    expect_byte(output[0], 'd');
    AtspiAccessible *table = find_named(desktop, "Retained files", 0);
    assert(table && atspi_accessible_get_role(table, NULL) == ATSPI_ROLE_TABLE);
    size_t sort_announcements = 0;
    AtspiEventListener *sort_listener =
        atspi_event_listener_new(record_sort_announcement, &sort_announcements, NULL);
    assert(sort_listener &&
           atspi_event_listener_register(sort_listener, "object:announcement", NULL));
    check_table_sort(table, &sort_announcements, command[1], output[0]);
    expect_byte(output[0], 'a');
    AtspiAccessible *cell = find_named(table, table_cell_label, 0);
    assert(cell && atspi_accessible_get_role(cell, NULL) == ATSPI_ROLE_TABLE_CELL);
    AtspiStateSet *states = atspi_accessible_get_state_set(cell);
    assert(atspi_state_set_contains(states, ATSPI_STATE_SELECTABLE));
    assert(!atspi_state_set_contains(states, ATSPI_STATE_SELECTED));
    g_object_unref(states);
    click(cell);
    send_byte(command[1], 'a');
    expect_byte(output[0], 'm');
    atspi_accessible_clear_cache_single(table);
    states = atspi_accessible_get_state_set(table);
    assert(atspi_state_set_contains(states, ATSPI_STATE_MULTISELECTABLE));
    g_object_unref(states);
    atspi_accessible_clear_cache_single(cell);
    states = atspi_accessible_get_state_set(cell);
    assert(!atspi_state_set_contains(states, ATSPI_STATE_SELECTED));
    g_object_unref(states);
    click(cell);
    send_byte(command[1], 'm');
    expect_byte(output[0], 'b');
    AtspiAccessible *row_header = find_named_role(table, "Guide", 0, ATSPI_ROLE_TABLE_ROW_HEADER);
    if (!row_header)
        row_header = find_named_role(table, "Guide", 0, ATSPI_ROLE_ROW_HEADER);
    assert(row_header);
    click(row_header);
    g_object_unref(row_header);
    send_byte(command[1], 'b');
    expect_byte(output[0], 'w');
    AtspiAccessible *guide = find_named_role(table, "Guide", 0, ATSPI_ROLE_TABLE_CELL);
    assert(guide);
    AtspiAccessible *watch = find_named_role(guide, table_control_label, 0, ATSPI_ROLE_CHECK_BOX);
    assert(watch && !has_state(watch, ATSPI_STATE_CHECKED));
    click(watch);
    send_byte(command[1], 'w');
    expect_byte(output[0], 'w');
    assert(has_state(watch, ATSPI_STATE_CHECKED));
    g_object_unref(watch);
    g_object_unref(guide);
    check_scalar_values(desktop, command[1], output[0]);
    check_disclosure_focus(desktop, command[1], output[0]);
    check_scrollbar_value(desktop, command[1], output[0]);
    check_scroll_reveal(desktop, command[1], output[0]);
    check_virtual_reveal(desktop, command[1], output[0]);
    check_table_reveal(desktop, command[1], output[0]);
    check_tree_reveal(desktop, command[1], output[0]);
    while (g_main_context_iteration(NULL, FALSE)) {
    }
    assert(sort_announcements == sizeof table_sort_cases / sizeof table_sort_cases[0]);
    assert(atspi_event_listener_deregister(sort_listener, "object:announcement", NULL));
    g_object_unref(sort_listener);
    check_message_reveal(desktop, command[1], output[0]);
    check_combobox_query_geometry(desktop, command[1], output[0]);
    edit_native_command_query(desktop, command[1], output[0]);
    check_sidebar_actions(desktop, command[1], output[0]);
    check_number_draft(desktop, command[1], output[0]);
    expect_byte(output[0], 'f');
    AtspiAccessible *input = find_named(desktop, input_label, 0);
    assert(input && !atspi_accessible_get_text_iface(input));
    AtspiComponent *input_component = atspi_accessible_get_component_iface(input);
    assert(input_component && atspi_component_grab_focus(input_component, NULL));
    g_object_unref(input_component);
    send_byte(command[1], 'f');
    expect_byte(output[0], 'f');
    assert(has_state(input, ATSPI_STATE_FOCUSED));
    AtspiText *input_text = atspi_accessible_get_text_iface(input);
    assert(input_text);
    char *current = atspi_text_get_text(input_text, 0, -1, NULL);
    assert(current && strcmp(current, input_value) == 0);
    g_free(current);
    check_word(input_text, 2, 0, 6, "Renée ");
    check_word(input_text, 7, 6, 9, "Doe");
    AtspiRect *accent =
        atspi_text_get_character_extents(input_text, 3, ATSPI_COORD_TYPE_WINDOW, NULL);
    AtspiRect *range =
        atspi_text_get_range_extents(input_text, 0, 5, ATSPI_COORD_TYPE_WINDOW, NULL);
    assert(accent && accent->width > 0 && accent->height > 0);
    assert(range && range->x < accent->x && range->y == accent->y &&
           range->height == accent->height && range->x + range->width >= accent->x + accent->width);
    assert(atspi_text_get_offset_at_point(input_text, accent->x + accent->width / 2,
                                          accent->y + accent->height / 2, ATSPI_COORD_TYPE_WINDOW,
                                          NULL) == 3);
    const gint start_x = accent->x, start_width = accent->width;
    g_boxed_free(ATSPI_TYPE_RECT, range);
    g_boxed_free(ATSPI_TYPE_RECT, accent);
    AtspiRange *selection = atspi_text_get_selection(input_text, 0, NULL);
    assert(selection && selection->start_offset == 0 && selection->end_offset == 9);
    g_boxed_free(ATSPI_TYPE_RANGE, selection);
    assert(atspi_text_set_selection(input_text, 0, 2, 5, NULL));
    send_byte(command[1], 'f');
    expect_byte(output[0], 'f');
    selection = atspi_text_get_selection(input_text, 0, NULL);
    assert(selection && selection->start_offset == 2 && selection->end_offset == 5);
    g_boxed_free(ATSPI_TYPE_RANGE, selection);
    accent = atspi_text_get_character_extents(input_text, 3, ATSPI_COORD_TYPE_WINDOW, NULL);
    assert(accent && accent->x > start_x + 30 && accent->width == start_width);
    assert(atspi_text_get_offset_at_point(input_text, accent->x + accent->width / 2,
                                          accent->y + accent->height / 2, ATSPI_COORD_TYPE_WINDOW,
                                          NULL) == 3);
    g_boxed_free(ATSPI_TYPE_RECT, accent);
    assert(atspi_text_set_caret_offset(input_text, 1, NULL));
    send_byte(command[1], 'f');
    expect_byte(output[0], 'f');
    assert(atspi_text_get_caret_offset(input_text, NULL) == 1);
    assert(atspi_text_get_n_selections(input_text, NULL) == 0);
    assert(atspi_text_set_selection(input_text, 0, 0, 3, NULL));
    send_byte(command[1], 'f');
    expect_byte(output[0], 'f');
    current = atspi_text_get_text(input_text, 0, -1, NULL);
    assert(current && strcmp(current, "Changed") == 0);
    g_free(current);
    assert(atspi_text_get_n_selections(input_text, NULL) == 0);
    AtspiEditableText *input_editable = atspi_accessible_get_editable_text_iface(input);
    assert(input_editable && atspi_editable_text_set_text_contents(input_editable, "Révisé", NULL));
    send_byte(command[1], 'f');
    expect_byte(output[0], 'f');
    current = atspi_text_get_text(input_text, 0, -1, NULL);
    assert(current && strcmp(current, "Révisé") == 0);
    g_free(current);
    assert(atspi_text_get_caret_offset(input_text, NULL) == 6);
    assert(atspi_editable_text_set_text_contents(input_editable, "stale", NULL));
    send_byte(command[1], 'f');
    expect_byte(output[0], 'f');
    current = atspi_text_get_text(input_text, 0, -1, NULL);
    assert(current && strcmp(current, "Current") == 0);
    g_free(current);
    char oversized[4098];
    memset(oversized, 'x', sizeof oversized - 1);
    oversized[sizeof oversized - 1] = 0;
    assert(atspi_editable_text_set_text_contents(input_editable, oversized, NULL));
    send_byte(command[1], 'f');
    expect_byte(output[0], 'f');
    current = atspi_text_get_text(input_text, 0, -1, NULL);
    assert(current && strcmp(current, "Current") == 0);
    g_free(current);
    assert(atspi_editable_text_set_text_contents(input_editable, "", NULL));
    send_byte(command[1], 'f');
    expect_byte(output[0], 'f');
    assert(atspi_text_get_character_count(input_text, NULL) == 0);
    send_byte(command[1], 'f');
    expect_byte(output[0], 'f');
    assert(atspi_text_set_caret_offset(input_text, 0, NULL));
    send_byte(command[1], 'f');
    expect_byte(output[0], 'f');
    AtspiRect *leading =
        atspi_text_get_character_extents(input_text, 0, ATSPI_COORD_TYPE_WINDOW, NULL);
    AtspiRect *last =
        atspi_text_get_character_extents(input_text, 8, ATSPI_COORD_TYPE_WINDOW, NULL);
    assert(leading && last && last->x - leading->x > 54 && last->width > 0);
    const gint leading_x = leading->x, unscrolled_last_x = last->x;
    g_boxed_free(ATSPI_TYPE_RECT, leading);
    g_boxed_free(ATSPI_TYPE_RECT, last);
    assert(atspi_text_set_caret_offset(input_text, 9, NULL));
    send_byte(command[1], 'f');
    expect_byte(output[0], 'f');
    assert(atspi_text_get_caret_offset(input_text, NULL) == 9);
    last = atspi_text_get_character_extents(input_text, 8, ATSPI_COORD_TYPE_WINDOW, NULL);
    assert(last && last->x < unscrolled_last_x && last->x >= leading_x &&
           last->x + last->width <= leading_x + 54);
    assert(atspi_text_get_offset_at_point(input_text, last->x + last->width / 2,
                                          last->y + last->height / 2, ATSPI_COORD_TYPE_WINDOW,
                                          NULL) == 8);
    g_boxed_free(ATSPI_TYPE_RECT, last);
    send_byte(command[1], 'f');
    expect_byte(output[0], 'f');
    current = atspi_text_get_text(input_text, 0, -1, NULL);
    assert(current && strcmp(current, input_value) == 0);
    g_free(current);
    last = atspi_text_get_character_extents(input_text, 8, ATSPI_COORD_TYPE_WINDOW, NULL);
    assert(last && last->width <= 0 && last->height <= 0);
    g_boxed_free(ATSPI_TYPE_RECT, last);
    send_byte(command[1], 'f');
    expect_byte(output[0], 'f');
    last = atspi_text_get_character_extents(input_text, 8, ATSPI_COORD_TYPE_WINDOW, NULL);
    assert(last && last->width > 0 && last->height > 0);
    g_boxed_free(ATSPI_TYPE_RECT, last);
    send_byte(command[1], 'f');
    expect_byte(output[0], 'f');
    current = atspi_text_get_text(input_text, 0, -1, NULL);
    assert(current && strcmp(current, mixed_script_value) == 0);
    g_free(current);
    const AtspiRect latin = text_character_bounds(input_text, 2);
    const AtspiRect greek = text_character_bounds(input_text, 8);
    assert(latin.x < greek.x && latin.y == greek.y);
    check_character_point(input_text, 2, latin);
    check_character_point(input_text, 8, greek);
    check_word(input_text, 6, 5, 10, "Δέλτα");
    assert(atspi_text_set_selection(input_text, 0, 3, 8, NULL));
    send_byte(command[1], 'f');
    expect_byte(output[0], 'f');
    selection = atspi_text_get_selection(input_text, 0, NULL);
    assert(selection && selection->start_offset == 3 && selection->end_offset == 8);
    g_boxed_free(ATSPI_TYPE_RANGE, selection);
    if (getenv("CUI_TEST_HEBREW_FONT")) {
        send_byte(command[1], 'f');
        expect_byte(output[0], 'f');
        current = atspi_text_get_text(input_text, 0, -1, NULL);
        assert(current && strcmp(current, bidi_input_value) == 0);
        g_free(current);
        const AtspiRect alef = text_character_bounds(input_text, 5);
        const AtspiRect bet = text_character_bounds(input_text, 6);
        const AtspiRect gimel = text_character_bounds(input_text, 7);
        assert(gimel.x < bet.x && bet.x < alef.x && alef.y == gimel.y);
        check_character_point(input_text, 5, alef);
        check_character_point(input_text, 6, bet);
        check_character_point(input_text, 7, gimel);
        check_word(input_text, 6, 5, 9, "אבג ");
        AtspiTextRange *bidi_line =
            atspi_text_get_string_at_offset(input_text, 6, ATSPI_TEXT_GRANULARITY_LINE, NULL);
        assert(bidi_line && bidi_line->start_offset == 0 && bidi_line->end_offset == 12 &&
               strcmp(bidi_line->content, bidi_input_value) == 0);
        g_boxed_free(ATSPI_TYPE_TEXT_RANGE, bidi_line);
        const AtspiRect suffix = text_character_bounds(input_text, 9);
        range = atspi_text_get_range_extents(input_text, 2, 10, ATSPI_COORD_TYPE_WINDOW, NULL);
        assert(range && range->y == alef.y && range->x < gimel.x &&
               range->x + range->width >= suffix.x + suffix.width);
        g_boxed_free(ATSPI_TYPE_RECT, range);
        assert(atspi_text_set_caret_offset(input_text, 6, NULL));
        send_byte(command[1], 'f');
        expect_byte(output[0], 'f');
        assert(atspi_text_get_caret_offset(input_text, NULL) == 6);
    }
    send_byte(command[1], 'k');
    expect_byte(output[0], 'k');
    assert(!atspi_editable_text_insert_text(input_editable, 2, "x", 1, NULL));
    assert(!atspi_editable_text_insert_text(input_editable, 3, "é", 1, NULL));
    assert(!atspi_editable_text_delete_text(input_editable, 5, 1, NULL));
    assert(!atspi_editable_text_delete_text(input_editable, 0, 7, NULL));
    assert(!atspi_editable_text_insert_text(input_editable, 1, oversized, -1, NULL));
    assert(atspi_editable_text_insert_text(input_editable, 3, "é:more", 3, NULL));
    send_byte(command[1], 'k');
    expect_byte(output[0], 'k');
    check_text_and_caret(input_text, "Aq́é:zz", 5);
    assert(atspi_editable_text_delete_text(input_editable, 1, 3, NULL));
    send_byte(command[1], 'k');
    expect_byte(output[0], 'k');
    check_text_and_caret(input_text, "Aé:zz", 1);
    send_byte(command[1], 'k');
    expect_byte(output[0], 'k');
    check_text_and_caret(input_text, "Aq́é:zz", 5);
    assert(atspi_editable_text_delete_text(input_editable, 3, 5, NULL));
    send_byte(command[1], 'k');
    expect_byte(output[0], 'k');
    assert(!atspi_editable_text_cut_text(input_editable, 2, 3, NULL));
    assert(!atspi_editable_text_paste_text(input_editable, 6, NULL));
    const gint caret_before_copy = atspi_text_get_caret_offset(input_text, NULL);
    assert(atspi_editable_text_copy_text(input_editable, 1, 3, NULL));
    send_byte(command[1], 'k');
    expect_byte(output[0], 'k');
    check_text_and_caret(input_text, "Aq́zz", caret_before_copy);
    assert(atspi_editable_text_cut_text(input_editable, 1, 3, NULL));
    send_byte(command[1], 'k');
    expect_byte(output[0], 'k');
    check_text_and_caret(input_text, "Azz", 1);
    assert(atspi_editable_text_paste_text(input_editable, 1, NULL));
    send_byte(command[1], 'k');
    expect_byte(output[0], 'k');
    check_text_and_caret(input_text, "Aq́zz", 3);
    assert(atspi_editable_text_cut_text(input_editable, 1, 3, NULL));
    send_byte(command[1], 'k');
    expect_byte(output[0], 'k');
    current = atspi_text_get_text(input_text, 0, -1, NULL);
    assert(current && strcmp(current, "Current") == 0);
    g_free(current);
    send_byte(command[1], 'k');
    expect_byte(output[0], 'k');
    current = atspi_text_get_text(input_text, 0, -1, NULL);
    assert(current && strcmp(current, getenv("CUI_TEST_HEBREW_FONT") ? bidi_input_value
                                                                     : mixed_script_value) == 0);
    g_free(current);
    assert(atspi_editable_text_insert_text(input_editable, 0, "Blocked", -1, NULL));
    /* A native replacement queued while editing must be rejected on the frame
     * that switches the field to read-only. Its keyboard selection still works. */
    assert(atspi_editable_text_set_text_contents(input_editable, "Replace me", NULL));
    send_byte(command[1], 'v');
    expect_byte(output[0], 'v');
    assert(has_state(input, ATSPI_STATE_READ_ONLY) && has_state(input, ATSPI_STATE_FOCUSED));
    const char *readonly_value =
        getenv("CUI_TEST_HEBREW_FONT") ? bidi_input_value : mixed_script_value;
    /* The pinned AT-SPI provider can retain the interface after actions are
     * withdrawn. Observe the final value and selection after requesting both. */
    (void)atspi_editable_text_set_text_contents(input_editable, "Replace me again", NULL);
    assert(!atspi_editable_text_insert_text(input_editable, 0, "Blocked", -1, NULL));
    assert(!atspi_editable_text_cut_text(input_editable, 0, 1, NULL));
    assert(!atspi_editable_text_paste_text(input_editable, 0, NULL));
    (void)atspi_text_set_caret_offset(input_text, 1, NULL);
    send_byte(command[1], 'v');
    expect_byte(output[0], 'v');
    current = atspi_text_get_text(input_text, 0, -1, NULL);
    assert(current && strcmp(current, readonly_value) == 0);
    g_free(current);
    selection = atspi_text_get_selection(input_text, 0, NULL);
    assert(selection && selection->start_offset == 0 &&
           selection->end_offset == g_utf8_strlen(readonly_value, -1));
    g_boxed_free(ATSPI_TYPE_RANGE, selection);
    check_character_point(input_text, 2, text_character_bounds(input_text, 2));
    g_object_unref(input_editable);
    g_object_unref(input_text);
    g_object_unref(input);
    send_byte(command[1], 'l');
    expect_byte(output[0], 'l');
    AtspiAccessible *notes = find_named(desktop, notes_label, 0);
    assert(notes);
    AtspiComponent *notes_component = atspi_accessible_get_component_iface(notes);
    assert(notes_component && atspi_component_grab_focus(notes_component, NULL));
    g_object_unref(notes_component);
    send_byte(command[1], 'l');
    expect_byte(output[0], 'l');
    assert(has_state(notes, ATSPI_STATE_FOCUSED));
    AtspiText *notes_text = atspi_accessible_get_text_iface(notes);
    assert(notes_text);
    current = atspi_text_get_text(notes_text, 0, -1, NULL);
    assert(current && strcmp(current, notes_value) == 0);
    g_free(current);
    const AtspiRect first_row = text_character_bounds(notes_text, 0);
    const AtspiRect second_row = text_character_bounds(notes_text, 2);
    assert(second_row.y > first_row.y && first_row.x == second_row.x);
    check_character_point(notes_text, 0, first_row);
    check_character_point(notes_text, 2, second_row);
    AtspiRect *notes_range =
        atspi_text_get_range_extents(notes_text, 0, 3, ATSPI_COORD_TYPE_WINDOW, NULL);
    assert(notes_range && notes_range->y == first_row.y &&
           notes_range->height == second_row.y + second_row.height - first_row.y);
    g_boxed_free(ATSPI_TYPE_RECT, notes_range);
    assert(atspi_text_set_selection(notes_text, 0, 1, 4, NULL));
    send_byte(command[1], 'l');
    expect_byte(output[0], 'l');
    selection = atspi_text_get_selection(notes_text, 0, NULL);
    assert(selection && selection->start_offset == 1 && selection->end_offset == 4);
    g_boxed_free(ATSPI_TYPE_RANGE, selection);
    assert(atspi_text_get_caret_offset(notes_text, NULL) == 4);
    AtspiEditableText *notes_editable = atspi_accessible_get_editable_text_iface(notes);
    assert(notes_editable &&
           atspi_editable_text_set_text_contents(notes_editable, "é\r\nB\n", NULL));
    send_byte(command[1], 'l');
    expect_byte(output[0], 'l');
    current = atspi_text_get_text(notes_text, 0, -1, NULL);
    assert(current && strcmp(current, "é\r\nB\n") == 0);
    g_free(current);
    const AtspiRect separator = text_character_bounds(notes_text, 1);
    assert(separator.width == 0 && separator.height > 0);
    check_character_point(notes_text, 3, text_character_bounds(notes_text, 3));
    assert(atspi_text_get_caret_offset(notes_text, NULL) == 5);
    g_object_unref(notes_editable);
    send_byte(command[1], 'l');
    expect_byte(output[0], 'l');
    const char *newline = strstr(wrapped_notes_value, "\r\n");
    assert(newline);
    const gint paragraph_end =
        (gint)g_utf8_strlen(wrapped_notes_value, newline + 2 - wrapped_notes_value);
    AtspiTextRange *line =
        atspi_text_get_string_at_offset(notes_text, 0, ATSPI_TEXT_GRANULARITY_LINE, NULL);
    assert(line && line->start_offset == 0 && line->end_offset > 0 &&
           line->end_offset < paragraph_end);
    check_word(notes_text, 9, 7, 13, "alpha ");
    const gint wrap_boundary = line->end_offset;
    assert(g_utf8_strlen(line->content, -1) == wrap_boundary &&
           strncmp(line->content, wrapped_notes_value, strlen(line->content)) == 0);
    g_boxed_free(ATSPI_TYPE_TEXT_RANGE, line);
    line = atspi_text_get_string_at_offset(notes_text, wrap_boundary, ATSPI_TEXT_GRANULARITY_LINE,
                                           NULL);
    assert(line && line->start_offset == wrap_boundary && line->end_offset > wrap_boundary);
    g_boxed_free(ATSPI_TYPE_TEXT_RANGE, line);
    const AtspiRect wrapped = text_character_bounds(notes_text, wrap_boundary);
    assert(wrapped.y > text_character_bounds(notes_text, 0).y);
    check_character_point(notes_text, wrap_boundary, wrapped);
    assert(atspi_text_set_selection(notes_text, 0, wrap_boundary - 1, wrap_boundary + 1, NULL));
    send_byte(command[1], 'l');
    expect_byte(output[0], 'l');
    line = atspi_text_get_string_at_offset(notes_text, wrap_boundary, ATSPI_TEXT_GRANULARITY_LINE,
                                           NULL);
    assert(line && line->start_offset == 0 && line->end_offset == paragraph_end);
    g_boxed_free(ATSPI_TYPE_TEXT_RANGE, line);
    const AtspiRect reflowed = text_character_bounds(notes_text, wrap_boundary);
    assert(reflowed.y == text_character_bounds(notes_text, 0).y && reflowed.y < wrapped.y);
    check_character_point(notes_text, wrap_boundary, reflowed);
    selection = atspi_text_get_selection(notes_text, 0, NULL);
    assert(selection && selection->start_offset == wrap_boundary - 1 &&
           selection->end_offset == wrap_boundary + 1);
    g_boxed_free(ATSPI_TYPE_RANGE, selection);
    current = atspi_text_get_text(notes_text, 0, -1, NULL);
    assert(current && strcmp(current, wrapped_notes_value) == 0);
    g_free(current);
    check_word(notes_text, 9, 7, 13, "alpha ");
    send_byte(command[1], 'l');
    expect_byte(output[0], 'l');
    check_word(notes_text, 254, 251, 265, "crossboundary ");
    check_word(notes_text, 260, 251, 265, "crossboundary ");
    line = atspi_text_get_string_at_offset(notes_text, 260, ATSPI_TEXT_GRANULARITY_LINE, NULL);
    assert(line && line->start_offset == 0 && line->end_offset == 269 &&
           strlen(line->content) == 269);
    g_boxed_free(ATSPI_TYPE_TEXT_RANGE, line);
    assert(atspi_text_set_selection(notes_text, 0, 253, 267, NULL));
    send_byte(command[1], 'l');
    expect_byte(output[0], 'l');
    selection = atspi_text_get_selection(notes_text, 0, NULL);
    assert(selection && selection->start_offset == 253 && selection->end_offset == 267);
    g_boxed_free(ATSPI_TYPE_RANGE, selection);
    send_byte(command[1], 'l');
    expect_byte(output[0], 'l');
    line = atspi_text_get_string_at_offset(notes_text, 125, ATSPI_TEXT_GRANULARITY_LINE, NULL);
    assert(line && line->start_offset > 0 && line->end_offset < 250);
    g_boxed_free(ATSPI_TYPE_TEXT_RANGE, line);
    char prefix_with_space[sizeof long_word_prefix + 1];
    snprintf(prefix_with_space, sizeof prefix_with_space, "%s ", long_word_prefix);
    check_word(notes_text, 125, 0, 251, prefix_with_space);
    assert(text_character_bounds(notes_text, 0).height <= 0);
    check_character_point(notes_text, 267, text_character_bounds(notes_text, 267));
    assert(atspi_text_set_caret_offset(notes_text, 0, NULL));
    send_byte(command[1], 'l');
    expect_byte(output[0], 'l');
    assert(atspi_text_get_caret_offset(notes_text, NULL) == 0);
    check_character_point(notes_text, 0, text_character_bounds(notes_text, 0));
    assert(text_character_bounds(notes_text, 267).height <= 0);
    send_byte(command[1], 'l');
    expect_byte(output[0], 'l');
    const gint unwrapped_end = (gint)g_utf8_strlen(unwrapped_notes_value, -1);
    assert(atspi_text_set_caret_offset(notes_text, unwrapped_end, NULL));
    send_byte(command[1], 'l');
    expect_byte(output[0], 'l');
    assert(atspi_text_get_caret_offset(notes_text, NULL) == unwrapped_end);
    assert(text_character_bounds(notes_text, 0).height <= 0);
    check_character_point(notes_text, unwrapped_end - 9,
                          text_character_bounds(notes_text, unwrapped_end - 9));
    check_character_point(notes_text, unwrapped_end - 1,
                          text_character_bounds(notes_text, unwrapped_end - 1));
    send_byte(command[1], 'l');
    notes_editable = atspi_accessible_get_editable_text_iface(notes);
    assert(notes_editable && atspi_editable_text_copy_text(notes_editable, 1, 5, NULL));
    send_byte(command[1], 'k');
    expect_byte(output[0], 'k');
    check_text_and_caret(notes_text, unwrapped_notes_value, unwrapped_end);
    assert(atspi_editable_text_delete_text(notes_editable, 1, 5, NULL));
    send_byte(command[1], 'k');
    expect_byte(output[0], 'k');
    check_text_and_caret(notes_text, "Owo\nThree\nFour\nFive\nSix\nSeven\nEight Δέλτα", 1);
    assert(atspi_editable_text_paste_text(notes_editable, 1, NULL));
    send_byte(command[1], 'k');
    expect_byte(output[0], 'k');
    check_text_and_caret(notes_text, unwrapped_notes_value, 5);
    assert(atspi_editable_text_cut_text(notes_editable, 1, 5, NULL));
    send_byte(command[1], 'k');
    expect_byte(output[0], 'k');
    check_text_and_caret(notes_text, "Owo\nThree\nFour\nFive\nSix\nSeven\nEight Δέλτα", 1);
    g_object_unref(notes_editable);
    send_byte(command[1], 'v');
    expect_byte(output[0], 'v');
    assert(has_state(notes, ATSPI_STATE_READ_ONLY) && has_state(notes, ATSPI_STATE_FOCUSED));
    assert(has_state(notes, ATSPI_STATE_ENABLED) && has_state(notes, ATSPI_STATE_SENSITIVE));
    assert(!has_state(notes, ATSPI_STATE_EDITABLE));
    current = atspi_text_get_text(notes_text, 0, -1, NULL);
    assert(current && strcmp(current, wrapped_notes_value) == 0);
    g_free(current);
    line = atspi_text_get_string_at_offset(notes_text, 0, ATSPI_TEXT_GRANULARITY_LINE, NULL);
    assert(line && line->start_offset == 0 && line->end_offset > 0 &&
           line->end_offset < paragraph_end);
    g_boxed_free(ATSPI_TYPE_TEXT_RANGE, line);

    AtspiAccessible *checkbox_for_focus = find_named(desktop, checkbox_label, 0);
    assert(checkbox_for_focus);
    AtspiComponent *checkbox_component = atspi_accessible_get_component_iface(checkbox_for_focus);
    assert(checkbox_component && atspi_component_grab_focus(checkbox_component, NULL));
    g_object_unref(checkbox_component);
    g_object_unref(checkbox_for_focus);
    send_byte(command[1], 'f');
    expect_byte(output[0], 'p');
    atspi_accessible_clear_cache_single(notes);
    assert(!atspi_accessible_get_text_iface(notes));
    g_object_unref(notes_text);
    g_object_unref(notes);
    atspi_accessible_clear_cache_single(cell);
    states = atspi_accessible_get_state_set(cell);
    assert(atspi_state_set_contains(states, ATSPI_STATE_SELECTED));
    g_object_unref(states);
    g_object_unref(cell);
    g_object_unref(table);
    node = await_checkbox(desktop, 1);
    assert(node);
    click(node);
    g_object_unref(node);
    send_byte(command[1], 'h');
    expect_byte(output[0], 'h');
    assert(!await_checkbox(desktop, -1));

    send_byte(command[1], 'r');
    expect_byte(output[0], 'i');
    node = await_checkbox(desktop, 1);
    assert(node);
    thumb = find_named(desktop, volume_thumb_label, 0);
    assert(thumb);
    value = atspi_accessible_get_value_iface(thumb);
    assert(value && atspi_value_get_current_value(value, NULL) == .75);
    g_object_unref(value);
    g_object_unref(thumb);
    click(node);
    g_object_unref(node);
    node = await_checkbox(desktop, 0);
    assert(node);
    g_object_unref(node);
    AtspiAccessible *reopened_table = find_named(desktop, "Retained files", 0);
    assert(reopened_table);
    AtspiAccessible *reopened_header = find_named(reopened_table, table_header_label, 0);
    assert(reopened_header);
    expect_description(reopened_header, "Sorted ascending");
    g_object_unref(reopened_header);
    g_object_unref(reopened_table);
    send_byte(command[1], 'q');
    int status;
    assert(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    g_object_unref(desktop);
    close(command[1]);
    close(output[0]);
    atspi_exit();
    puts("Retained AT-SPI Click/Set Value, typed delivery, hide/show and idle SDL wake passed");
    return 0;
}
