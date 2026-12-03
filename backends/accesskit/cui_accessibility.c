/* SPDX-License-Identifier: MIT */
#include "cui/cui_accessibility.h"
#include "../../src/core/cui_text_input_internal.h"
#include "../../src/core/cui_unicode_grapheme.h"
#include "../../src/core/cui_unicode_word.h"
#include <accesskit.h>
#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <threads.h>

#ifdef CUI_A11Y_TESTING
static atomic_uint_fast64_t test_live, test_released;
uint64_t cui_accessibility_test_live(void) {
    return atomic_load(&test_live);
}
uint64_t cui_accessibility_test_released(void) {
    return atomic_load(&test_released);
}
#endif

/* Private extension built from cui_lifetime.rs. */
typedef void (*range_handler)(uint64_t, accesskit_text_selection, const char *, size_t, void *);
typedef void (*clipboard_handler)(uint64_t, accesskit_text_selection, uint32_t, void *);
extern accesskit_unix_adapter *cui_accesskit_unix_adapter_new_owned_v3(
    accesskit_activation_handler_callback, accesskit_action_handler_callback, range_handler,
    clipboard_handler, accesskit_deactivation_handler_callback, void *, void (*)(void *));
typedef struct {
    cui_semantic semantic;
    cui_str text_value;
    uint64_t token, parent;
    cui_id active_option;
    cui_semantic_popup popup;
    bool expandable, toggle_button;
    unsigned actions, column_span;
    bool modal;
} record;
enum { FOCUSED_TEXT_LIMIT = 4096 };
typedef struct {
    float left, right;
} text_advance;
typedef struct {
    float x, y, height; /* Zero height marks a row without geometry. */
} text_advance_row;
enum { ADVANCE_RTL = 1, ADVANCE_RUN_START = 2 };
typedef struct {
    cui_str value, row_starts, advances, advance_rows, advance_flags;
    const uint8_t *lengths;
    accesskit_text_selection selection;
    uint64_t owner, first_run, generation;
    size_t line_count, run_count;
    bool editable, replaceable;
} focused_text;
typedef struct {
    record *nodes;
    char *strings;
    size_t count;
    cui_accessibility_window window;
    focused_text text;
} snapshot;
typedef struct {
    uint64_t token;
    cui_accessibility_action action;
    cui_accessibility_scroll_placement scroll_placement;
    uint64_t text_run;
    size_t anchor, cursor;
    cui_str replacement; /* Owned when data is present, including an empty replacement. */
    cui_event_type clipboard;
    bool replace_range;
} request;
static const struct {
    cui_accessibility_action core;
    accesskit_action native;
    bool numeric;
} actions[] = {
    {CUI_ACCESSIBILITY_FOCUS, ACCESSKIT_ACTION_FOCUS, false},
    {CUI_ACCESSIBILITY_ACTIVATE, ACCESSKIT_ACTION_CLICK, false},
    {CUI_ACCESSIBILITY_INCREMENT, ACCESSKIT_ACTION_INCREMENT, true},
    {CUI_ACCESSIBILITY_DECREMENT, ACCESSKIT_ACTION_DECREMENT, true},
    {CUI_ACCESSIBILITY_SET_VALUE, ACCESSKIT_ACTION_SET_VALUE, true},
    {CUI_ACCESSIBILITY_SCROLL_INTO_VIEW, ACCESSKIT_ACTION_SCROLL_INTO_VIEW, false},
};
#define ACTION_COUNT (sizeof(actions) / sizeof(actions[0]))
static size_t action_index(cui_accessibility_action kind) {
    for (size_t i = 0; i < ACTION_COUNT; ++i)
        if (actions[i].core == kind)
            return i;
    return ACTION_COUNT;
}
struct cui_accessibility {
    mtx_t mutex;
    atomic_uint references;
    bool closed;
    cui_accessibility_config config;
    snapshot banks[2];
    unsigned live;
    uint64_t next_token;
    request *requests;
    double *numeric_values; /* Optional sidecar. The request action identifies SET slots. */
    bool numeric_published;
    size_t head, count, replacement_bytes;
    cui_accessibility_stats stats;
    accesskit_unix_adapter *adapter;
};
static void release(void *opaque) {
    cui_accessibility *a = opaque;
    if (atomic_fetch_sub_explicit(&a->references, 1, memory_order_acq_rel) != 1)
        return;
#ifdef CUI_A11Y_TESTING
    atomic_fetch_sub(&test_live, 1);
    atomic_fetch_add(&test_released, 1);
#endif
    free(a->banks[0].nodes);
    free(a->banks[1].nodes);
    free(a->banks[0].strings);
    free(a->banks[1].strings);
    free(a->requests);
    free(a->numeric_values);
    mtx_destroy(&a->mutex);
    free(a);
}
static record *find_id(snapshot *s, cui_id id) {
    for (size_t i = 0; i < s->count; ++i)
        if (s->nodes[i].semantic.id == id)
            return &s->nodes[i];
    return NULL;
}
static record *find_token(snapshot *s, uint64_t token) {
    for (size_t i = 0; i < s->count; ++i)
        if (s->nodes[i].token == token)
            return &s->nodes[i];
    return NULL;
}
static uint64_t relation(snapshot *s, cui_id id) {
    record *r = find_id(s, id);
    return r ? r->token : 0;
}
static accesskit_role role(cui_semantic s) {
    static const accesskit_role roles[] = {ACCESSKIT_ROLE_GENERIC_CONTAINER,
                                           ACCESSKIT_ROLE_BUTTON,
                                           ACCESSKIT_ROLE_CHECK_BOX,
                                           ACCESSKIT_ROLE_SWITCH,
                                           ACCESSKIT_ROLE_RADIO_BUTTON,
                                           ACCESSKIT_ROLE_SLIDER,
                                           ACCESSKIT_ROLE_TEXT_INPUT,
                                           ACCESSKIT_ROLE_LABEL,
                                           ACCESSKIT_ROLE_TAB,
                                           ACCESSKIT_ROLE_GROUP,
                                           ACCESSKIT_ROLE_TAB_LIST,
                                           ACCESSKIT_ROLE_TAB_PANEL,
                                           ACCESSKIT_ROLE_LIST,
                                           ACCESSKIT_ROLE_LIST_BOX,
                                           ACCESSKIT_ROLE_LIST_BOX_OPTION,
                                           ACCESSKIT_ROLE_MENU,
                                           ACCESSKIT_ROLE_MENU_ITEM,
                                           ACCESSKIT_ROLE_DIALOG,
                                           ACCESSKIT_ROLE_ALERT,
                                           ACCESSKIT_ROLE_STATUS,
                                           ACCESSKIT_ROLE_IMAGE,
                                           ACCESSKIT_ROLE_PROGRESS_INDICATOR,
                                           ACCESSKIT_ROLE_TREE,
                                           ACCESSKIT_ROLE_TREE_ITEM,
                                           ACCESSKIT_ROLE_MENU_ITEM_CHECK_BOX,
                                           ACCESSKIT_ROLE_MENU_ITEM_RADIO,
                                           ACCESSKIT_ROLE_TABLE,
                                           ACCESSKIT_ROLE_ROW,
                                           ACCESSKIT_ROLE_CELL,
                                           ACCESSKIT_ROLE_COLUMN_HEADER,
                                           ACCESSKIT_ROLE_GRID_CELL,
                                           ACCESSKIT_ROLE_GRID,
                                           ACCESSKIT_ROLE_SCROLL_BAR,
                                           ACCESSKIT_ROLE_ROW_HEADER,
                                           ACCESSKIT_ROLE_ROW_GROUP,
                                           ACCESSKIT_ROLE_ALERT_DIALOG,
                                           ACCESSKIT_ROLE_LINK,
                                           ACCESSKIT_ROLE_LIST_ITEM,
                                           ACCESSKIT_ROLE_LOG,
                                           ACCESSKIT_ROLE_TOOLBAR,
                                           ACCESSKIT_ROLE_SPLITTER,
                                           ACCESSKIT_ROLE_REGION,
                                           ACCESSKIT_ROLE_RADIO_GROUP,
                                           ACCESSKIT_ROLE_TIME_INPUT,
                                           ACCESSKIT_ROLE_SPIN_BUTTON};
    _Static_assert(sizeof roles / sizeof roles[0] == CUI_ROLE_SPINBUTTON + 1, "role mapping");
    return s.role == CUI_ROLE_TEXTBOX && s.details.password    ? ACCESSKIT_ROLE_PASSWORD_INPUT
           : s.role == CUI_ROLE_TEXTBOX && s.details.multiline ? ACCESSKIT_ROLE_MULTILINE_TEXT_INPUT
                                                               : roles[s.role];
}
static accesskit_rect rectangle(cui_rect r) {
    return (accesskit_rect){r.x, r.y, (double)r.x + r.w, (double)r.y + r.h};
}
static uint64_t snapshot_focus(const snapshot *s) {
    for (size_t i = 0; i < s->count; ++i) {
        const record *root = &s->nodes[i];
        if (!root->semantic.focused)
            continue;
        if (root->semantic.role == CUI_ROLE_TIME_INPUT) {
            const unsigned focus_action = 1u << action_index(CUI_ACCESSIBILITY_FOCUS);
            for (size_t j = 0; j < s->count; ++j) {
                const record *child = &s->nodes[j];
                if (child->parent == root->token && child->semantic.role == CUI_ROLE_SPINBUTTON &&
                    child->semantic.details.selected && (child->actions & focus_action))
                    return child->token;
            }
        }
        return root->token;
    }
    return 1;
}
/* Grid and ColumnHeader semantic values use the DataTable direction encoding. */
typedef enum {
    SORT_DEFAULT,
    SORT_ASCENDING,
    SORT_DESCENDING,
} semantic_sort;

static semantic_sort table_sort_direction(float value) {
    if (value == SORT_ASCENDING)
        return SORT_ASCENDING;
    if (value == SORT_DESCENDING)
        return SORT_DESCENDING;
    return SORT_DEFAULT;
}

static cui_str table_sort_phrase(semantic_sort direction) {
    if (direction == SORT_ASCENDING)
        return cui_string("Sorted ascending");
    if (direction == SORT_DESCENDING)
        return cui_string("Sorted descending");
    return cui_string("Sorting cleared");
}

static void announce_table_sort(cui_accessibility *a, snapshot *current, const record *header,
                                accesskit_tree_update *tree, accesskit_node *window) {
    snapshot *previous = &a->banks[a->live ^ 1u];
    const record *old = find_id(previous, header->semantic.id);
    if (!old || old->token != header->token || old->parent != header->parent)
        return;
    semantic_sort direction = table_sort_direction(header->semantic.value);
    if (direction == table_sort_direction(old->semantic.value))
        return;
    const record *grid = find_token(current, header->parent);
    if (!grid || grid->semantic.role != CUI_ROLE_GRID ||
        direction != table_sort_direction(grid->semantic.value) || a->next_token == UINT64_MAX)
        return;

    /* Use a private, noninteractive live node so names and focus stay stable. */
    char announcement[256];
    cui_str label = header->semantic.name;
    cui_str message = table_sort_phrase(direction);
    if (label.length && label.length <= sizeof announcement - message.length - 2) {
        memcpy(announcement, label.data, label.length);
        memcpy(announcement + label.length, ". ", 2);
        memcpy(announcement + label.length + 2, message.data, message.length);
        message = (cui_str){announcement, label.length + 2 + message.length};
    }
    accesskit_node *notice = accesskit_node_new(ACCESSKIT_ROLE_STATUS);
    accesskit_node_set_live(notice, ACCESSKIT_LIVE_POLITE);
    accesskit_node_set_label_with_length(notice, message.data, message.length);
    uint64_t token = a->next_token++;
    accesskit_node_push_child(window, token);
    accesskit_tree_update_push_node(tree, token, notice);
}

typedef struct {
    const uint8_t *lengths;
    size_t offset, line;
    bool continued;
} text_run_cursor;
typedef struct {
    const uint8_t *lengths;
    size_t start, end, count;
    bool previous_on_line, next_on_line;
} text_run;

static text_run next_text_run(const focused_text *text, text_run_cursor *cursor) {
    const bool visual = text->row_starts.length != 0;
    size_t limit = text->value.length;
    if (visual && cursor->line + 1 < text->line_count) {
        uint16_t next;
        memcpy(&next, text->row_starts.data + (cursor->line + 1) * sizeof(next), sizeof(next));
        limit = next;
    }
    text_run run = {.lengths = cursor->lengths,
                    .start = cursor->offset,
                    .end = cursor->offset,
                    .previous_on_line = cursor->continued};
    const uint8_t *lengths = cursor->lengths;
    const size_t index = (size_t)(lengths - text->lengths);
    const char *flags = text->advance_flags.data;
    while (run.end < limit && run.count < UINT8_MAX) {
        if (run.count && flags && (flags[index + run.count] & ADVANCE_RUN_START))
            break;
        run.end += lengths[run.count++];
        if (!visual && text->value.data[run.end - 1] == '\n') {
            limit = run.end;
            break;
        }
    }
    // AccessKit word starts use byte-sized grapheme indices local to each run.
    run.next_on_line = run.end < limit;
    cursor->offset = run.end;
    cursor->lengths += run.count;
    cursor->continued = run.next_on_line;
    if (!cursor->continued)
        ++cursor->line;
    return run;
}

static size_t count_text_runs(const focused_text *text) {
    text_run_cursor cursor = {.lengths = text->lengths};
    size_t count = 0;
    while (cursor.line < text->line_count) {
        next_text_run(text, &cursor);
        ++count;
    }
    return count;
}

static void set_word_starts(accesskit_node *node, text_run run, const uint8_t *marks) {
    uint8_t starts[UINT8_MAX];
    size_t count = 0;
    size_t offset = run.start;
    for (size_t i = 0; i < run.count; ++i) {
        const size_t end = offset + run.lengths[i];
        for (; offset < end; ++offset) {
            if (marks[offset / 8] & (1u << (offset % 8))) {
                starts[count++] = (uint8_t)i;
                break;
            }
        }
        // A word boundary inside a grapheme maps to that grapheme's start.
        offset = end;
    }
    if (count)
        accesskit_node_set_word_starts(node, count, starts);
}

static text_advance read_text_advance(cui_str advances, size_t i) {
    text_advance advance;
    memcpy(&advance, advances.data + i * sizeof(advance), sizeof(advance));
    return advance;
}

static void set_character_geometry(accesskit_node *node, const focused_text *text, text_run run,
                                   size_t line) {
    if (!text->advance_rows.length || !run.count)
        return;
    text_advance_row row;
    memcpy(&row, text->advance_rows.data + line * sizeof(row), sizeof(row));
    if (row.height <= 0)
        return;
    const size_t index = (size_t)(run.lengths - text->lengths);
    const bool rtl = (text->advance_flags.data[index] & ADVANCE_RTL) != 0;
    text_advance first = read_text_advance(text->advances, index);
    text_advance last = read_text_advance(text->advances, index + run.count - 1);
    float left = rtl ? last.left : first.left;
    float right = rtl ? first.right : last.right;
    float positions[UINT8_MAX], widths[UINT8_MAX];
    for (size_t i = 0; i < run.count; ++i) {
        text_advance a = read_text_advance(text->advances, index + i);
        positions[i] = rtl ? right - a.right : a.left - left;
        widths[i] = a.right - a.left;
    }
    accesskit_node_set_bounds(node,
                              rectangle((cui_rect){row.x + left, row.y, right - left, row.height}));
    accesskit_node_set_text_direction(node, rtl ? ACCESSKIT_TEXT_DIRECTION_RIGHT_TO_LEFT
                                                : ACCESSKIT_TEXT_DIRECTION_LEFT_TO_RIGHT);
    accesskit_node_set_character_positions(node, run.count, positions);
    accesskit_node_set_character_widths(node, run.count, widths);
}

static void add_focused_text(const focused_text *text, accesskit_tree_update *tree,
                             accesskit_node *owner) {
    uint8_t word_marks[(FOCUSED_TEXT_LIMIT + 7) / 8] = {0};
    cui_word_scan_result words;
    const bool valid_words = cui_word_scan(text->value, 0, &words, word_marks);
    text_run_cursor cursor = {.lengths = text->lengths};
    for (size_t i = 0; i < text->run_count; ++i) {
        const size_t line = cursor.line;
        text_run run = next_text_run(text, &cursor);
        accesskit_node_id token = text->first_run + i;
        accesskit_node *node = accesskit_node_new(ACCESSKIT_ROLE_TEXT_RUN);
        accesskit_node_set_value_with_length(node, text->value.data + run.start,
                                             run.end - run.start);
        if (run.count)
            accesskit_node_set_character_lengths(node, run.count, run.lengths);
        if (valid_words)
            set_word_starts(node, run, word_marks);
        set_character_geometry(node, text, run, line);
        if (run.previous_on_line)
            accesskit_node_set_previous_on_line(node, token - 1);
        if (run.next_on_line)
            accesskit_node_set_next_on_line(node, token + 1);
        accesskit_node_push_child(owner, token);
        accesskit_tree_update_push_node(tree, token, node);
    }
    accesskit_node_set_text_selection(owner, text->selection);
    if (text->editable)
        accesskit_node_add_action(owner, ACCESSKIT_ACTION_SET_TEXT_SELECTION);
    if (text->replaceable) {
        accesskit_node_add_action(owner, ACCESSKIT_ACTION_SET_VALUE);
        accesskit_node_add_action(owner, ACCESSKIT_ACTION_REPLACE_SELECTED_TEXT);
    }
}
static accesskit_tree_update *make_tree_snapshot(void *opaque, bool updated) {
    cui_accessibility *a = opaque;
    mtx_lock(&a->mutex);
    if (a->closed) {
        mtx_unlock(&a->mutex);
        return NULL;
    }
    bool announce = updated && a->stats.native_active;
    a->stats.native_active = true;
    snapshot *s = &a->banks[a->live];
    accesskit_tree_update *tree = accesskit_tree_update_with_capacity_and_focus(
        s->count + 1 + s->text.run_count, snapshot_focus(s));
    accesskit_tree_update_set_tree_info(tree, accesskit_tree_info_new(1));
    accesskit_node *root = accesskit_node_new(ACCESSKIT_ROLE_WINDOW);
    accesskit_node_set_label_with_length(root, s->window.title.data, s->window.title.length);
    accesskit_node_set_bounds(root,
                              rectangle((cui_rect){0, 0, s->window.inner.w, s->window.inner.h}));
    for (size_t i = 0; i < s->count; ++i)
        if (s->nodes[i].parent == 1)
            accesskit_node_push_child(root, s->nodes[i].token);
    for (size_t i = 0; i < s->count; ++i) {
        record *r = &s->nodes[i];
        cui_semantic v = r->semantic;
        cui_semantic_details d = v.details;
        const bool editable_combo =
            v.role == CUI_ROLE_TEXTBOX && r->popup == CUI_SEMANTIC_POPUP_LISTBOX;
        accesskit_node *n =
            accesskit_node_new(editable_combo ? ACCESSKIT_ROLE_EDITABLE_COMBO_BOX : role(v));
        if (v.role == CUI_ROLE_LABEL)
            accesskit_node_set_value_with_length(n, v.name.data, v.name.length);
        else
            accesskit_node_set_label_with_length(n, v.name.data, v.name.length);
        if (v.role != CUI_ROLE_LABEL && r->text_value.length)
            accesskit_node_set_value_with_length(n, r->text_value.data, r->text_value.length);
        /* The Linux AT-SPI backend exposes numeric values but has no text
           interface for a TimeInput without an AccessKit text-run hierarchy. */
        cui_str description = d.description;
        if (!description.length && r->text_value.length &&
            (v.role == CUI_ROLE_TIME_INPUT || v.role == CUI_ROLE_SPINBUTTON))
            description = r->text_value;
        if (v.role == CUI_ROLE_COLUMNHEADER) {
            semantic_sort direction = table_sort_direction(v.value);
            if (direction != SORT_DEFAULT) {
                accesskit_node_set_sort_direction(n, direction == SORT_ASCENDING
                                                         ? ACCESSKIT_SORT_DIRECTION_ASCENDING
                                                         : ACCESSKIT_SORT_DIRECTION_DESCENDING);
                /* AccessKit's Unix bridge exposes the description through AT-SPI. */
                if (!description.length)
                    description = table_sort_phrase(direction);
            }
            if (announce)
                announce_table_sort(a, s, r, tree, root);
        }
        accesskit_node_set_description_with_length(n, description.data, description.length);
        accesskit_node_set_bounds(n, rectangle(v.bounds));
        if (v.disabled)
            accesskit_node_set_disabled(n);
        if (r->modal)
            accesskit_node_set_modal(n);
        if (d.readonly)
            accesskit_node_set_read_only(n);
        if (d.required)
            accesskit_node_set_required(n);
        if (d.busy)
            accesskit_node_set_busy(n);
        if (d.multiselectable)
            accesskit_node_set_multiselectable(n);
        if (d.invalid)
            accesskit_node_set_invalid(n, ACCESSKIT_INVALID_TRUE);
        if (r->toggle_button || v.role == CUI_ROLE_CHECKBOX || v.role == CUI_ROLE_SWITCH ||
            v.role == CUI_ROLE_RADIO || v.role == CUI_ROLE_MENUITEMCHECKBOX ||
            v.role == CUI_ROLE_MENUITEMRADIO)
            accesskit_node_set_toggled(n, v.checked ? ACCESSKIT_TOGGLED_TRUE
                                                    : ACCESSKIT_TOGGLED_FALSE);
        if (v.role == CUI_ROLE_OPTION || v.role == CUI_ROLE_TAB || v.role == CUI_ROLE_TREEITEM ||
            v.role == CUI_ROLE_ROW ||
            ((v.role == CUI_ROLE_GRIDCELL || v.role == CUI_ROLE_ROWHEADER) &&
             (!d.readonly || d.selected)) ||
            (v.role == CUI_ROLE_COLUMNHEADER && d.selected))
            accesskit_node_set_selected(n, d.selected);
        switch (r->popup) {
        case CUI_SEMANTIC_POPUP_MENU:
            accesskit_node_set_has_popup(n, ACCESSKIT_HAS_POPUP_MENU);
            break;
        case CUI_SEMANTIC_POPUP_LISTBOX:
            accesskit_node_set_has_popup(n, ACCESSKIT_HAS_POPUP_LISTBOX);
            break;
        case CUI_SEMANTIC_POPUP_DIALOG:
            accesskit_node_set_has_popup(n, ACCESSKIT_HAS_POPUP_DIALOG);
            break;
        case CUI_SEMANTIC_POPUP_NONE:
            break;
        }
        if (r->expandable)
            accesskit_node_set_expanded(n, d.expanded);
        if (v.role == CUI_ROLE_STATUS || v.role == CUI_ROLE_LOG)
            accesskit_node_set_live(n, ACCESSKIT_LIVE_POLITE);
        if (v.role == CUI_ROLE_ALERT || v.role == CUI_ROLE_ALERTDIALOG)
            accesskit_node_set_live(n, ACCESSKIT_LIVE_ASSERTIVE);
        if (d.scrollable) {
            accesskit_node_set_scroll_x(n, d.scroll_x);
            accesskit_node_set_scroll_x_min(n, 0);
            accesskit_node_set_scroll_x_max(n, d.scroll_max_x);
            accesskit_node_set_scroll_y(n, d.scroll_y);
            accesskit_node_set_scroll_y_min(n, 0);
            accesskit_node_set_scroll_y_max(n, d.scroll_max_y);
        }
        if (d.orientation)
            accesskit_node_set_orientation(n, d.orientation == CUI_ORIENTATION_HORIZONTAL
                                                  ? ACCESSKIT_ORIENTATION_HORIZONTAL
                                                  : ACCESSKIT_ORIENTATION_VERTICAL);
        if (v.role == CUI_ROLE_SLIDER || v.role == CUI_ROLE_PROGRESSBAR ||
            v.role == CUI_ROLE_SCROLLBAR || v.role == CUI_ROLE_SPINBUTTON ||
            (v.role == CUI_ROLE_SEPARATOR && d.focusable &&
             d.orientation != CUI_ORIENTATION_UNSPECIFIED)) {
            accesskit_node_set_numeric_value(n, v.value);
            accesskit_node_set_min_numeric_value(n, d.minimum);
            accesskit_node_set_max_numeric_value(n, d.maximum);
        }
        if (v.role == CUI_ROLE_SPINBUTTON &&
            (r->actions & (1u << action_index(CUI_ACCESSIBILITY_SET_VALUE))))
            accesskit_node_set_numeric_value_step(n, 1);
        if (d.level)
            accesskit_node_set_level(n, d.level);
        if (d.pos_in_set)
            accesskit_node_set_position_in_set(n, d.pos_in_set - 1);
        if (d.set_size)
            accesskit_node_set_size_of_set(n, d.set_size);
        if (d.row_count)
            accesskit_node_set_row_count(n, d.row_count);
        if (d.column_count)
            accesskit_node_set_column_count(n, d.column_count);
        if (d.row_index)
            accesskit_node_set_row_index(n, d.row_index - 1);
        if (d.column_index)
            accesskit_node_set_column_index(n, d.column_index - 1);
        if (r->column_span)
            accesskit_node_set_column_span(n, r->column_span);
        uint64_t target = relation(s, d.controls);
        if (target)
            accesskit_node_set_controls(n, 1, &target);
        target = relation(s, d.labelled_by);
        if (target)
            accesskit_node_set_labelled_by(n, 1, &target);
        target = relation(s, r->active_option);
        if (target)
            accesskit_node_set_active_descendant(n, target);
        for (size_t j = 0; j < s->count; ++j)
            if (s->nodes[j].parent == r->token)
                accesskit_node_push_child(n, s->nodes[j].token);
        if (r->token == s->text.owner)
            add_focused_text(&s->text, tree, n);
        for (size_t j = 0; j < ACTION_COUNT; ++j)
            if (r->actions & (1u << j))
                accesskit_node_add_action(n, actions[j].native);
        accesskit_tree_update_push_node(tree, r->token, n);
    }
    accesskit_tree_update_push_node(tree, 1, root);
    mtx_unlock(&a->mutex);
    return tree;
}
static accesskit_tree_update *make_tree(void *opaque) {
    return make_tree_snapshot(opaque, false);
}
static accesskit_tree_update *make_tree_update(void *opaque) {
    return make_tree_snapshot(opaque, true);
}
static void request_text_selection(cui_accessibility *, uint64_t, accesskit_text_selection);
static void request_text_replacement(cui_accessibility *, uint64_t, const char *, size_t,
                                     const accesskit_text_selection *);
static void request_text_clipboard(cui_accessibility *, uint64_t, accesskit_text_selection,
                                   cui_event_type);
static void action_replace_range(uint64_t token, accesskit_text_selection range, const char *value,
                                 size_t length, void *opaque) {
    request_text_replacement(opaque, token, value, length, &range);
}
static void action_clipboard_range(uint64_t token, accesskit_text_selection range,
                                   uint32_t operation, void *opaque) {
    static const cui_event_type clipboard[] = {CUI_EVENT_TEXT_COPY, CUI_EVENT_TEXT_CUT,
                                               CUI_EVENT_TEXT_PASTE};
    if (operation >= 1 && operation <= sizeof clipboard / sizeof *clipboard)
        request_text_clipboard(opaque, token, range, clipboard[operation - 1]);
}
static bool request_action(cui_accessibility *, uint64_t, cui_accessibility_action,
                           const cui_accessibility_set_value_v1 *,
                           cui_accessibility_scroll_placement);
static void action(accesskit_action_request *r, void *opaque) {
    cui_accessibility *a = opaque;
    if (r->action == ACCESSKIT_ACTION_SET_TEXT_SELECTION && r->data.has_value &&
        r->data.value.tag == ACCESSKIT_ACTION_DATA_SET_TEXT_SELECTION) {
        request_text_selection(a, r->target_node, r->data.value.set_text_selection);
        accesskit_action_request_free(r);
        return;
    }
    if (r->action == ACCESSKIT_ACTION_SET_VALUE && r->data.has_value &&
        r->data.value.tag == ACCESSKIT_ACTION_DATA_VALUE) {
        request_text_replacement(a, r->target_node, r->data.value.value, 0, NULL);
        accesskit_action_request_free(r);
        return;
    }
    for (size_t i = 0; i < ACTION_COUNT; ++i) {
        if (r->action != actions[i].native)
            continue;
        if (actions[i].numeric && !a->numeric_values)
            break;
        if (actions[i].core == CUI_ACCESSIBILITY_SET_VALUE) {
            if (r->data.has_value && r->data.value.tag == ACCESSKIT_ACTION_DATA_NUMERIC_VALUE) {
                cui_accessibility_set_value_v1 value = {.version = 1,
                                                        .value = r->data.value.numeric_value};
                cui_accessibility_request_set_value_v1(a, r->target_node, sizeof(value), &value);
            }
        } else if (actions[i].core == CUI_ACCESSIBILITY_SCROLL_INTO_VIEW) {
            static const cui_accessibility_scroll_placement hints[] = {
                [ACCESSKIT_SCROLL_HINT_TOP_LEFT] = CUI_ACCESSIBILITY_SCROLL_TOP_LEFT,
                [ACCESSKIT_SCROLL_HINT_BOTTOM_RIGHT] = CUI_ACCESSIBILITY_SCROLL_BOTTOM_RIGHT,
                [ACCESSKIT_SCROLL_HINT_TOP_EDGE] = CUI_ACCESSIBILITY_SCROLL_TOP_EDGE,
                [ACCESSKIT_SCROLL_HINT_BOTTOM_EDGE] = CUI_ACCESSIBILITY_SCROLL_BOTTOM_EDGE,
                [ACCESSKIT_SCROLL_HINT_LEFT_EDGE] = CUI_ACCESSIBILITY_SCROLL_LEFT_EDGE,
                [ACCESSKIT_SCROLL_HINT_RIGHT_EDGE] = CUI_ACCESSIBILITY_SCROLL_RIGHT_EDGE,
            };
            if (!r->data.has_value)
                request_action(a, r->target_node, actions[i].core, NULL,
                               CUI_ACCESSIBILITY_SCROLL_NEAREST);
            else if (r->data.value.tag == ACCESSKIT_ACTION_DATA_SCROLL_HINT &&
                     (unsigned)r->data.value.scroll_hint < sizeof(hints) / sizeof(*hints))
                request_action(a, r->target_node, actions[i].core, NULL,
                               hints[r->data.value.scroll_hint]);
        } else {
            cui_accessibility_request(a, r->target_node, actions[i].core);
        }
        break;
    }
    accesskit_action_request_free(r);
}
static void deactivate(void *opaque) {
    cui_accessibility *a = opaque;
    mtx_lock(&a->mutex);
    a->stats.native_active = false;
    mtx_unlock(&a->mutex);
}
static cui_accessibility *create(cui_accessibility_config c, bool numeric) {
    if (!c.max_nodes)
        c.max_nodes = 2048;
    if (!c.string_bytes)
        c.string_bytes = 65536;
    if (!c.max_actions)
        c.max_actions = 128;
    if (c.max_nodes > SIZE_MAX / sizeof(record) || c.max_actions > SIZE_MAX / sizeof(request) ||
        (numeric && c.max_actions > SIZE_MAX / sizeof(double)))
        return NULL;
    cui_accessibility *a = calloc(1, sizeof(*a));
    if (!a)
        return NULL;
    if (mtx_init(&a->mutex, mtx_plain) != thrd_success) {
        free(a);
        return NULL;
    }
#ifdef CUI_A11Y_TESTING
    atomic_fetch_add(&test_live, 1);
#endif
    atomic_init(&a->references, 1);
    a->config = c;
    a->next_token = 2;
    for (unsigned i = 0; i < 2; ++i) {
        a->banks[i].nodes = calloc(c.max_nodes, sizeof(record));
        a->banks[i].strings = malloc(c.string_bytes);
        if (!a->banks[i].nodes || !a->banks[i].strings) {
            release(a);
            return NULL;
        }
        a->banks[i].strings[0] = 0;
        a->banks[i].window.title = (cui_str){a->banks[i].strings, 0};
    }
    a->requests = calloc(c.max_actions, sizeof(request));
    if (numeric)
        a->numeric_values = calloc(c.max_actions, sizeof(double));
    if (!a->requests || (numeric && !a->numeric_values)) {
        release(a);
        return NULL;
    }
    atomic_fetch_add_explicit(&a->references, 1, memory_order_relaxed);
    a->adapter = cui_accesskit_unix_adapter_new_owned_v3(
        make_tree, action, action_replace_range, action_clipboard_range, deactivate, a, release);
    return a;
}
cui_accessibility *cui_accessibility_create(cui_accessibility_config c) {
    return create(c, false);
}
cui_accessibility *cui_accessibility_create_with_options_v1(cui_accessibility_config c,
                                                            uint32_t size,
                                                            const cui_accessibility_options_v1 *o) {
    if (!o || size != sizeof(*o) || o->version != CUI_ACCESSIBILITY_OPTIONS_V1 ||
        (o->flags & ~CUI_ACCESSIBILITY_ENABLE_NUMERIC) || o->reserved[0] || o->reserved[1])
        return NULL;
    return create(c, (o->flags & CUI_ACCESSIBILITY_ENABLE_NUMERIC) != 0);
}
/* Reject invalid UTF-8/NUL instead of panicking inside AccessKit's FFI. */
static bool valid_string(cui_str s) {
    if (s.length && !s.data)
        return false;
    for (size_t i = 0; i < s.length;) {
        unsigned char c = (unsigned char)s.data[i++];
        unsigned n = 0;
        uint32_t cp = 0, min = 0;
        if (!c)
            return false;
        if (c < 128)
            continue;
        if (c >= 0xc2 && c <= 0xdf) {
            n = 1;
            cp = c & 31u;
            min = 0x80;
        } else if (c >= 0xe0 && c <= 0xef) {
            n = 2;
            cp = c & 15u;
            min = 0x800;
        } else if (c >= 0xf0 && c <= 0xf4) {
            n = 3;
            cp = c & 7u;
            min = 0x10000;
        } else
            return false;
        if (n > s.length - i)
            return false;
        while (n--) {
            unsigned char b = (unsigned char)s.data[i++];
            if ((b & 0xc0) != 0x80)
                return false;
            cp = (cp << 6) | (b & 63u);
        }
        if (cp < min || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff))
            return false;
    }
    return true;
}
static bool valid_rect(cui_rect r) {
    return isfinite(r.x) && isfinite(r.y) && isfinite(r.w) && isfinite(r.h) && r.w >= 0 && r.h >= 0;
}
static bool add_string(size_t *size, cui_str s, size_t limit) {
    if (*size >= limit || s.length > limit - *size - 1)
        return false;
    *size += s.length + 1;
    return true;
}
static cui_str copy_string(snapshot *s, size_t *offset, cui_str text) {
    char *p = s->strings + *offset;
    if (text.length)
        memcpy(p, text.data, text.length);
    p[text.length] = 0;
    *offset += text.length + 1;
    return (cui_str){p, text.length};
}
static bool same_string(cui_str a, cui_str b) {
    return a.length == b.length && (!a.length || memcmp(a.data, b.data, a.length) == 0);
}
static bool valid_visual_lines(const size_t *starts, size_t rows, cui_str value,
                               const uint8_t *lengths) {
    if (!rows || starts[0] != 0 || starts[rows - 1] > value.length)
        return false;
    size_t offset = 0;
    for (size_t row = 1; row < rows; ++row) {
        if (starts[row] <= starts[row - 1] || starts[row] > value.length)
            return false;
        while (offset < starts[row])
            offset += *lengths++;
        if (offset != starts[row])
            return false;
    }
    return true;
}
static accesskit_text_selection find_text_selection(const focused_text *text, size_t anchor,
                                                    size_t cursor) {
    accesskit_text_selection selection = {0};
    text_run_cursor position = {.lengths = text->lengths};
    for (size_t index = 0; index < text->run_count; ++index) {
        text_run run = next_text_run(text, &position);
        const bool last = index + 1 == text->run_count;
        for (size_t i = 0, offset = run.start; offset < run.end || (offset == run.end && last);
             ++i) {
            if (offset == anchor)
                selection.anchor = (accesskit_text_position){index + 1, i};
            if (offset == cursor)
                selection.focus = (accesskit_text_position){index + 1, i};
            if (offset == run.end)
                break;
            offset += run.lengths[i];
        }
    }
    return selection;
}
static int compare_cluster_bytes(const void *a, const void *b) {
    const cui_text_selection_rect *left = a, *right = b;
    return (left->byte_start > right->byte_start) - (left->byte_start < right->byte_start);
}

static int compare_cluster_x(const void *a, const void *b) {
    const cui_rect x = ((const cui_text_selection_rect *)a)->bounds;
    const cui_rect y = ((const cui_text_selection_rect *)b)->bounds;
    if (x.x != y.x)
        return (x.x > y.x) - (x.x < y.x);
    return (x.w > y.w) - (x.w < y.w);
}

static bool cluster_direction(const cui_text_geometry *geometry,
                              const cui_text_selection_rect *first,
                              const cui_text_selection_rect *last, bool *rtl) {
    if (first->bounds.x != last->bounds.x) {
        *rtl = first->bounds.x > last->bounds.x;
        return true;
    }
    cui_text_caret carets[2];
    size_t count;
    if (geometry->ops->carets(geometry->session, first->byte_start, carets, 2, &count) !=
        CUI_TEXT_LAYOUT_OK)
        return false;
    for (size_t i = 0; i < count; ++i)
        if (carets[i].affinity == CUI_TEXT_DOWNSTREAM && carets[i].run_index == first->run_index &&
            isfinite(carets[i].x)) {
            *rtl = carets[i].x > first->bounds.x;
            return true;
        }
    return false;
}

static bool copy_cluster_advances(const cui_text_geometry *geometry,
                                  cui_text_selection_rect *clusters, size_t drawn, size_t byte,
                                  const uint8_t *lengths, char *storage, char *flags) {
    qsort(clusters, drawn, sizeof(*clusters), compare_cluster_bytes);
    for (size_t start = 0, end; start < drawn; start = end) {
        end = start + 1;
        while (end < drawn && clusters[end].run_index == clusters[start].run_index)
            ++end;
        bool rtl;
        if (!cluster_direction(geometry, &clusters[start], &clusters[end - 1], &rtl))
            return false;
        text_advance previous = {0};
        for (size_t i = start; i < end; ++i) {
            const cui_text_selection_rect *cluster = &clusters[i];
            const float left = cluster->bounds.x, right = left + cluster->bounds.w;
            if (cluster->byte_start != byte || cluster->byte_end != byte + lengths[i] ||
                (i != start && (rtl ? right > previous.left : left < previous.right)))
                return false;
            const text_advance advance = {left, right};
            memcpy(storage + i * sizeof(advance), &advance, sizeof(advance));
            flags[i] = (rtl ? ADVANCE_RTL : 0) | (i == start && start ? ADVANCE_RUN_START : 0);
            byte += lengths[i];
            previous = advance;
        }
    }
    return true;
}

static bool copy_row_advances(const cui_core_text_input_row *row, const cui_text_geometry *geometry,
                              const uint8_t *lengths, size_t count, char *storage, char *flags,
                              text_advance_row *placement) {
    const cui_text_line_source source = row->source;
    const size_t unpainted = row->next - row->start - (source.byte_end - source.byte_start);
    if (unpainted && (count < 2 || lengths[count - 1] != unpainted))
        return false;
    const size_t drawn = count - (unpainted != 0);
    size_t cluster_count;
    if (geometry->ops->selection(geometry->session, source.byte_start, source.byte_end, NULL, 0,
                                 &cluster_count) != CUI_TEXT_LAYOUT_OK ||
        cluster_count != drawn)
        return false;
    cui_text_selection_rect *clusters = malloc(drawn * sizeof(*clusters));
    if (!clusters)
        return false;
    bool valid = geometry->ops->selection(geometry->session, source.byte_start, source.byte_end,
                                          clusters, drawn, &cluster_count) == CUI_TEXT_LAYOUT_OK &&
                 cluster_count == drawn;
    bool multiple_runs = false;
    for (size_t i = 0; valid && i < drawn; ++i) {
        const cui_rect box = clusters[i].bounds;
        const float right = box.x + box.w;
        valid = isfinite(box.x) && isfinite(right) && box.w >= 0 && isfinite(row->band.x + box.x) &&
                isfinite(row->band.x + right);
        multiple_runs |= clusters[i].run_index != clusters[0].run_index;
    }
    if (valid && multiple_runs) {
        /* Distinct runs must also have unambiguous hit boxes in visual order. */
        qsort(clusters, drawn, sizeof(*clusters), compare_cluster_x);
        for (size_t i = 1; valid && i < drawn; ++i)
            valid = clusters[i].bounds.x >= clusters[i - 1].bounds.x + clusters[i - 1].bounds.w;
    }
    if (valid)
        valid = copy_cluster_advances(geometry, clusters, drawn, source.byte_start, lengths,
                                      storage, flags);
    free(clusters);
    if (!valid)
        return false;
    if (unpainted) {
        text_advance previous;
        memcpy(&previous, storage + (drawn - 1) * sizeof(previous), sizeof(previous));
        const bool rtl = (flags[drawn - 1] & ADVANCE_RTL) != 0;
        const float edge = rtl ? previous.left : previous.right;
        /* A line separator is in the accessible text and has no drawn advance. */
        const text_advance separator = {edge, edge};
        memcpy(storage + drawn * sizeof(separator), &separator, sizeof(separator));
        flags[drawn] = rtl ? ADVANCE_RTL : 0;
    }
    *placement = (text_advance_row){row->band.x, row->band.y, row->band.h};
    return true;
}

static void copy_character_geometry(cui_context *ui, focused_text *text, char *storage,
                                    size_t bytes, size_t count) {
    const size_t advance_bytes = count * sizeof(text_advance);
    const size_t row_bytes = text->line_count * sizeof(text_advance_row);
    const size_t total = advance_bytes + row_bytes + count;
    if (!count || total > bytes)
        return;
    size_t visual_count;
    const cui_core_text_input_row *visuals = cui_core_text_input_rows(ui, &visual_count);
    if (!visuals)
        return;
    char *rows = storage + advance_bytes;
    char *flags = rows + row_bytes;
    memset(storage, 0, total);
    text_run_cursor cursor = {.lengths = text->lengths};
    size_t visual = 0;
    bool any = false;
    while (cursor.line < text->line_count && visual < visual_count) {
        const size_t line = cursor.line, start = cursor.offset;
        const uint8_t *lengths = cursor.lengths;
        text_run run;
        do {
            run = next_text_run(text, &cursor);
        } while (run.next_on_line);
        while (visual < visual_count && visuals[visual].start < start)
            ++visual;
        if (visual == visual_count || visuals[visual].start != start)
            continue;
        const cui_core_text_input_row *row = &visuals[visual++];
        if (row->next != cursor.offset || row->band.h <= 0 || lengths == cursor.lengths)
            continue;
        cui_text_geometry owned = {0};
        const cui_text_geometry *geometry = row->geometry;
        if (!geometry && cui_get_text_geometry_line(ui, row->source, row->font_size, row->style,
                                                    &owned) == CUI_TEXT_LAYOUT_OK)
            geometry = &owned;
        const size_t index = (size_t)(lengths - text->lengths);
        const size_t length = (size_t)(cursor.lengths - lengths);
        char *advances = storage + index * sizeof(text_advance);
        text_advance_row placement;
        if (geometry && copy_row_advances(row, geometry, lengths, length, advances, flags + index,
                                          &placement)) {
            memcpy(rows + line * sizeof(placement), &placement, sizeof(placement));
            any = true;
        } else {
            memset(advances, 0, length * sizeof(text_advance));
            memset(flags + index, 0, length);
        }
        cui_release_text_geometry(&owned);
    }
    if (any) {
        text->advances = (cui_str){storage, advance_bytes};
        text->advance_rows = (cui_str){rows, row_bytes};
        text->advance_flags = (cui_str){flags, count};
    }
}

static bool same_text_run_splits(cui_str a, cui_str b) {
    if (same_string(a, b))
        return true;
    const size_t count = a.length > b.length ? a.length : b.length;
    for (size_t i = 0; i < count; ++i) {
        const unsigned x = i < a.length ? (unsigned char)a.data[i] : 0;
        const unsigned y = i < b.length ? (unsigned char)b.data[i] : 0;
        if ((x ^ y) & ADVANCE_RUN_START)
            return false;
    }
    return true;
}

static void copy_focused_text(cui_accessibility *a, cui_context *ui, const snapshot *old,
                              snapshot *next, size_t offset, uint64_t *generation) {
    next->text = (focused_text){0};
    cui_text_input_value_v1 input;
    if (!next->window.focused || !cui_core_get_focused_text(ui, &input))
        return;
    const record *owner = find_id(next, cui_focused(ui));
    const size_t available = a->config.string_bytes - offset;
    if (!owner || !available || input.value.length > FOCUSED_TEXT_LIMIT ||
        input.value.length > (available - 1) / 2)
        return;
    const bool editable = !owner->semantic.details.readonly;
    cui_text_input_state editor = {0};
    if (editable && !cui_get_text_input_config(ui, &editor))
        return;

    /* Keep the owned value and one byte per grapheme in the unused string bank.
     * Local run numbers start at one so zero can represent an unmapped endpoint. */
    uint8_t *lengths = (uint8_t *)(next->strings + offset + input.value.length + 1);
    focused_text text = {.owner = owner->token,
                         .lengths = lengths,
                         .line_count = 1,
                         .generation = editor.generation,
                         .editable = editable,
                         .replaceable = cui_core_focused_text_can_replace(ui),
                         .value = input.value};
    size_t count = 0;
    for (size_t i = 0; i < input.value.length;) {
        size_t end = cui_core_grapheme_next_valid(input.value, i);
        if (end == SIZE_MAX || end - i > UINT8_MAX)
            return;
        lengths[count++] = (uint8_t)(end - i);
        if (input.value.data[end - 1] == '\n')
            ++text.line_count;
        i = end;
    }
    const size_t logical_lines = text.line_count;
    const size_t *starts;
    size_t rows, remaining = available - input.value.length - 1 - count;
    const size_t nodes = a->config.max_nodes - next->count;
    if (cui_core_focused_text_line_starts(ui, &starts, &rows) && rows <= nodes &&
        rows <= remaining / sizeof(uint16_t) &&
        valid_visual_lines(starts, rows, input.value, lengths)) {
        char *packed = (char *)(lengths + count);
        for (size_t row = 0; row < rows; ++row) {
            uint16_t position = (uint16_t)starts[row];
            memcpy(packed + row * sizeof(position), &position, sizeof(position));
        }
        text.row_starts = (cui_str){packed, rows * sizeof(uint16_t)};
        text.line_count = rows;
    }
    text.run_count = count_text_runs(&text);
    if (text.run_count > nodes && text.row_starts.length) {
        text.row_starts = (cui_str){0};
        text.line_count = logical_lines;
        text.run_count = count_text_runs(&text);
    }
    if (text.run_count > nodes)
        return;
    copy_character_geometry(ui, &text, (char *)(lengths + count) + text.row_starts.length,
                            remaining - text.row_starts.length, count);
    if (text.advance_flags.length) {
        const size_t shaped_runs = count_text_runs(&text);
        if (shaped_runs <= nodes)
            text.run_count = shaped_runs;
        else
            text.advances = text.advance_rows = text.advance_flags = (cui_str){0};
    }
    text.selection = find_text_selection(&text, input.anchor, input.cursor);
    if (!text.selection.anchor.node || !text.selection.focus.node)
        return;
    if (old->text.owner == text.owner && old->text.generation == text.generation &&
        old->text.editable == text.editable && old->text.replaceable == text.replaceable &&
        old->text.run_count == text.run_count && same_string(old->text.value, input.value) &&
        same_string(old->text.row_starts, text.row_starts) &&
        same_text_run_splits(old->text.advance_flags, text.advance_flags))
        text.first_run = old->text.first_run;
    else {
        if (text.run_count > UINT64_MAX - *generation)
            return;
        text.first_run = *generation;
        *generation += text.run_count;
    }
    text.selection.anchor.node += text.first_run - 1;
    text.selection.focus.node += text.first_run - 1;
    text.value = copy_string(next, &offset, input.value);
    next->text = text;
}
static bool same_rect(cui_rect a, cui_rect b) {
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}
static bool same_snapshot(snapshot *a, snapshot *b) {
    focused_text x = a->text, y = b->text;
    if (x.owner != y.owner || x.first_run != y.first_run || x.run_count != y.run_count ||
        x.editable != y.editable || x.replaceable != y.replaceable ||
        x.selection.anchor.node != y.selection.anchor.node ||
        x.selection.anchor.character_index != y.selection.anchor.character_index ||
        x.selection.focus.node != y.selection.focus.node ||
        x.selection.focus.character_index != y.selection.focus.character_index ||
        !same_string(x.value, y.value) || !same_string(x.row_starts, y.row_starts) ||
        !same_string(x.advances, y.advances) || !same_string(x.advance_rows, y.advance_rows) ||
        !same_string(x.advance_flags, y.advance_flags))
        return false;
    if (a->count != b->count || !same_rect(a->window.outer, b->window.outer) ||
        !same_rect(a->window.inner, b->window.inner) || a->window.focused != b->window.focused ||
        a->window.has_screen_position != b->window.has_screen_position ||
        !same_string(a->window.title, b->window.title))
        return false;
    for (size_t i = 0; i < a->count; ++i) {
        record x = a->nodes[i], y = b->nodes[i];
        cui_semantic u = x.semantic, v = y.semantic;
        cui_semantic_details d = u.details, e = v.details;
        if (x.token != y.token || x.parent != y.parent || x.active_option != y.active_option ||
            x.modal != y.modal || x.popup != y.popup || x.actions != y.actions ||
            x.expandable != y.expandable || x.toggle_button != y.toggle_button ||
            x.column_span != y.column_span || u.role != v.role || u.disabled != v.disabled ||
            u.checked != v.checked || u.focused != v.focused || u.value != v.value ||
            !same_rect(u.bounds, v.bounds) || !same_string(u.name, v.name) ||
            !same_string(d.description, e.description) || !same_string(x.text_value, y.text_value))
            return false;
#define EQ(field)                                                                                  \
    if (d.field != e.field)                                                                        \
    return false
        EQ(secret);
        EQ(password);
        EQ(readonly);
        EQ(required);
        EQ(busy);
        EQ(multiselectable);
        EQ(invalid);
        EQ(selected);
        EQ(expanded);
        EQ(multiline);
        EQ(orientation);
        EQ(minimum);
        EQ(maximum);
        EQ(level);
        EQ(pos_in_set);
        EQ(set_size);
        EQ(row_count);
        EQ(column_count);
        EQ(row_index);
        EQ(column_index);
        EQ(controls);
        EQ(labelled_by);
        EQ(scrollable);
        EQ(scroll_x);
        EQ(scroll_y);
        EQ(scroll_max_x);
        EQ(scroll_max_y);
#undef EQ
    }
    return true;
}
static void release_replacement(cui_accessibility *a, request q) {
    if (q.replacement.data) {
        a->replacement_bytes -= q.replacement.length + 1;
        free((void *)q.replacement.data);
    }
}
/* Preserve the order of surviving requests. Rejected publications keep prior
 * Focus/Activate targets, but a published token removal is final. */
static void prune_requests(cui_accessibility *a, snapshot *published) {
    size_t kept = 0;
    for (size_t i = 0; i < a->count; ++i) {
        size_t from = (a->head + i) % a->config.max_actions;
        request q = a->requests[from];
        double value = a->numeric_values ? a->numeric_values[from] : 0;
        if (a->numeric_values)
            a->numeric_values[from] = 0;
        size_t index = action_index(q.action);
        if (q.text_run) {
            if (!published || published->text.owner != q.token ||
                published->text.first_run != q.text_run) {
                release_replacement(a, q);
                ++a->stats.rejected;
                continue;
            }
        } else {
            record *r = published ? find_token(published, q.token) : NULL;
            if ((!r && published) ||
                (actions[index].numeric && (!r || !(r->actions & (1u << index))))) {
                ++a->stats.rejected;
                continue;
            }
        }
        size_t to = (a->head + kept++) % a->config.max_actions;
        a->requests[to] = q;
        if (a->numeric_values)
            a->numeric_values[to] = value;
    }
    a->count = kept;
}
static void suspend_numeric(cui_accessibility *a) {
    a->numeric_published = false;
    prune_requests(a, NULL);
}
/* Reject the update while dropping the transient focused value. A failed frame
 * cannot establish that last frame's editor is still live, public and focused. */
static bool reject_snapshot_locked(cui_accessibility *a, cui_accessibility_status error) {
    suspend_numeric(a);
    a->stats.status = error;
    snapshot *old = &a->banks[a->live];
    const bool refresh = !a->closed && old->text.owner != 0;
    if (refresh) {
        old->text = (focused_text){0};
        ++a->stats.snapshots;
    }
    mtx_unlock(&a->mutex);
    if (refresh)
        accesskit_unix_adapter_update_if_active(a->adapter, make_tree, a);
    return false;
}
bool cui_accessibility_update(cui_accessibility *a, cui_context *ui,
                              cui_accessibility_window window) {
    if (!a || !ui)
        return false;
    if (a->numeric_values && !cui_accessibility_numeric_snapshot_ready(ui)) {
        mtx_lock(&a->mutex);
        return reject_snapshot_locked(a, a->closed ? CUI_A11Y_CLOSED : CUI_A11Y_INVALID);
    }
    size_t count = 0;
    const cui_semantic *sem = cui_semantics(ui, &count);
    cui_accessibility_status error = cui_last_error(ui) == CUI_OK ? CUI_A11Y_OK : CUI_A11Y_INVALID;
    size_t bytes = 0, visible = 0;
    if (!add_string(&bytes, window.title, a->config.string_bytes))
        error = CUI_A11Y_CAPACITY;
    if (!valid_rect(window.outer) || !valid_rect(window.inner) || !valid_string(window.title))
        error = CUI_A11Y_INVALID;
    for (size_t i = 0; i < count && error == CUI_A11Y_OK; ++i) {
        const cui_semantic_modal_state modal = cui_semantic_modal_state_v1(ui, i);
        if (modal == CUI_SEMANTIC_MODAL_BLOCKED)
            continue;
        if (modal == CUI_SEMANTIC_MODAL_UNAVAILABLE) {
            error = CUI_A11Y_INVALID;
            break;
        }
        if (++visible > a->config.max_nodes) {
            error = CUI_A11Y_CAPACITY;
            break;
        }
        cui_str value = cui_semantic_text_value_v1(ui, i);
        if (!sem[i].id || sem[i].role < CUI_ROLE_NONE || sem[i].role > CUI_ROLE_SPINBUTTON ||
            sem[i].details.orientation < CUI_ORIENTATION_UNSPECIFIED ||
            sem[i].details.orientation > CUI_ORIENTATION_VERTICAL || !valid_rect(sem[i].bounds) ||
            !valid_string(sem[i].name) || !valid_string(sem[i].details.description) ||
            !valid_string(value) || !isfinite(sem[i].value) || !isfinite(sem[i].details.minimum) ||
            !isfinite(sem[i].details.maximum) || !isfinite(sem[i].details.scroll_x) ||
            !isfinite(sem[i].details.scroll_y) || !isfinite(sem[i].details.scroll_max_x) ||
            !isfinite(sem[i].details.scroll_max_y))
            error = CUI_A11Y_INVALID;
        else if (!add_string(&bytes, sem[i].name, a->config.string_bytes) ||
                 !add_string(&bytes, sem[i].details.description, a->config.string_bytes) ||
                 (value.length && !add_string(&bytes, value, a->config.string_bytes)))
            error = CUI_A11Y_CAPACITY;
    }
    mtx_lock(&a->mutex);
    if (a->closed)
        error = CUI_A11Y_CLOSED;
    if (error != CUI_A11Y_OK)
        return reject_snapshot_locked(a, error);
    snapshot *old = &a->banks[a->live], *next = &a->banks[a->live ^ 1u];
    uint64_t generation = a->next_token;
    uint64_t modal_root = 1;
    size_t offset = 0;
    next->count = 0;
    next->window = window;
    next->window.title = copy_string(next, &offset, window.title);
    for (size_t i = 0; i < count; ++i) {
        const cui_semantic_modal_state modal = cui_semantic_modal_state_v1(ui, i);
        if (modal == CUI_SEMANTIC_MODAL_BLOCKED)
            continue;
        record *r = &next->nodes[next->count++], *previous = find_id(old, sem[i].id);
        *r = (record){.semantic = sem[i],
                      .active_option = cui_semantic_active_option_v1(ui, i),
                      .popup = cui_semantic_popup_v1(ui, i),
                      .expandable = cui_semantic_expandable_v1(ui, i),
                      .toggle_button = cui_semantic_toggle_button_v1(ui, i),
                      .column_span = cui_semantic_column_span_v1(ui, i),
                      .modal = modal == CUI_SEMANTIC_MODAL_ROOT};
        r->semantic.name = copy_string(next, &offset, sem[i].name);
        r->semantic.details.description = copy_string(next, &offset, sem[i].details.description);
        cui_str value = cui_semantic_text_value_v1(ui, i);
        if (value.length)
            r->text_value = copy_string(next, &offset, value);
        /* A controlled size or divider offset belongs to the published axis
         * and controlled object. Retire queued actions when either changes. */
        const bool controlled_range =
            sem[i].role == CUI_ROLE_SEPARATOR ||
            (sem[i].role == CUI_ROLE_SLIDER &&
             (sem[i].details.controls || (previous && previous->semantic.details.controls)));
        bool reuse = previous && previous->semantic.role == sem[i].role;
        if (reuse && a->numeric_values) {
            const cui_semantic_details before = previous->semantic.details, after = sem[i].details;
            if (controlled_range)
                reuse =
                    before.orientation == after.orientation && before.controls == after.controls;
            if (sem[i].role == CUI_ROLE_SPINBUTTON)
                reuse = before.focus_target == after.focus_target &&
                        before.minimum == after.minimum && before.maximum == after.maximum;
        }
        if (reuse)
            r->token = previous->token;
        else {
            if (generation == UINT64_MAX) {
                error = CUI_A11Y_CAPACITY;
                break;
            }
            r->token = generation++;
        }
        if (r->modal)
            modal_root = r->token;
        for (size_t j = 0; j < ACTION_COUNT; ++j)
            if ((!actions[j].numeric || a->numeric_values) &&
                cui_accessibility_action_supported(ui, sem[i].id, actions[j].core))
                r->actions |= 1u << j;
        if (a->numeric_values &&
            (sem[i].role == CUI_ROLE_SLIDER || sem[i].role == CUI_ROLE_SPINBUTTON) &&
            !(r->actions & (1u << action_index(CUI_ACCESSIBILITY_SET_VALUE))))
            r->semantic.details.readonly = true;
    }
    for (size_t i = 0; i < next->count && error == CUI_A11Y_OK; ++i) {
        record *r = &next->nodes[i];
        r->parent = r->modal ? 1 : relation(next, cui_semantic_parent(ui, r->semantic.id));
        if (!r->parent)
            r->parent = modal_root;
    }
    for (size_t i = 0; i < next->count && error == CUI_A11Y_OK; ++i) {
        record *r = &next->nodes[i];
        uint64_t ancestor = r->parent;
        for (size_t depth = 0; ancestor != 1; ++depth) {
            record *p = find_token(next, ancestor);
            if (!p || depth >= next->count || ancestor == r->token) {
                error = CUI_A11Y_INVALID;
                break;
            }
            ancestor = p->parent;
        }
    }
    if (error != CUI_A11Y_OK)
        return reject_snapshot_locked(a, error);
    a->stats.status = CUI_A11Y_OK;
    copy_focused_text(a, ui, old, next, offset, &generation);
    a->numeric_published = a->numeric_values != NULL;
    if (same_snapshot(old, next)) {
        mtx_unlock(&a->mutex);
        return true;
    }
    prune_requests(a, next);
    a->live ^= 1u;
    a->next_token = generation;
    ++a->stats.snapshots;
    mtx_unlock(&a->mutex);
    if (window.has_screen_position)
        accesskit_unix_adapter_set_root_window_bounds(a->adapter, rectangle(window.outer),
                                                      rectangle(window.inner));
    accesskit_unix_adapter_update_window_focus_state(a->adapter, window.focused);
    accesskit_unix_adapter_update_if_active(a->adapter, make_tree_update, a);
    return true;
}
uint64_t cui_accessibility_token(cui_accessibility *a, cui_id id) {
    if (!a)
        return 0;
    mtx_lock(&a->mutex);
    record *r = find_id(&a->banks[a->live], id);
    uint64_t token = r && !a->closed ? r->token : 0;
    mtx_unlock(&a->mutex);
    return token;
}
static bool enqueue_request(cui_accessibility *a, request q, double numeric_value) {
    if (a->count == a->config.max_actions) {
        ++a->stats.overflow;
        a->stats.status = CUI_A11Y_CAPACITY;
        return false;
    }
    size_t slot = (a->head + a->count) % a->config.max_actions;
    a->requests[slot] = q;
    if (a->numeric_values)
        a->numeric_values[slot] = numeric_value;
    ++a->count;
    /* Locked invocation lets destroy synchronously stop the caller-owned wake user.
     * wake must not reenter this backend or block on the UI thread. */
    if (a->config.wake)
        a->config.wake(a->config.user);
    return true;
}
static bool text_position_offset(const focused_text *text, accesskit_text_position position,
                                 size_t *out) {
    if (position.node < text->first_run || position.node - text->first_run >= text->run_count)
        return false;
    text_run_cursor cursor = {.lengths = text->lengths};
    const size_t index = position.node - text->first_run;
    for (size_t i = 0; i < index; ++i)
        next_text_run(text, &cursor);
    const text_run run = next_text_run(text, &cursor);
    if (position.character_index > run.count)
        return false;
    size_t offset = run.start;
    for (size_t i = 0; i < position.character_index; ++i)
        offset += run.lengths[i];
    *out = offset;
    return true;
}
static void request_text_selection(cui_accessibility *a, uint64_t token,
                                   accesskit_text_selection selection) {
    mtx_lock(&a->mutex);
    const focused_text *text = &a->banks[a->live].text;
    request q = {.token = token, .text_run = text->first_run};
    if (a->closed || !text->editable || !q.text_run || text->owner != token ||
        !text_position_offset(text, selection.anchor, &q.anchor) ||
        !text_position_offset(text, selection.focus, &q.cursor))
        ++a->stats.rejected;
    else
        (void)enqueue_request(a, q, 0);
    mtx_unlock(&a->mutex);
}
static void request_text_replacement(cui_accessibility *a, uint64_t token, const char *value,
                                     size_t length, const accesskit_text_selection *range) {
    mtx_lock(&a->mutex);
    const focused_text *text = &a->banks[a->live].text;
    request q = {.token = token, .text_run = text->first_run, .replace_range = range != NULL};
    if (a->closed || !text->replaceable || !q.text_run || text->owner != token || !value ||
        (range && (!text_position_offset(text, range->anchor, &q.anchor) ||
                   !text_position_offset(text, range->focus, &q.cursor) || q.anchor > q.cursor))) {
        ++a->stats.rejected;
    } else {
        size_t limit = FOCUSED_TEXT_LIMIT + 1 - a->replacement_bytes;
        if (!range)
            while (length < limit && value[length])
                ++length;
        if (length >= limit || a->count == a->config.max_actions) {
            ++a->stats.overflow;
            a->stats.status = CUI_A11Y_CAPACITY;
        } else {
            char *copy = malloc(length + 1);
            if (copy) {
                if (length)
                    memcpy(copy, value, length);
                copy[length] = '\0';
                q.replacement = (cui_str){copy, length};
                if (enqueue_request(a, q, 0))
                    a->replacement_bytes += length + 1;
                else
                    free(copy);
            } else {
                ++a->stats.overflow;
                a->stats.status = CUI_A11Y_CAPACITY;
            }
        }
    }
    mtx_unlock(&a->mutex);
}
static void request_text_clipboard(cui_accessibility *a, uint64_t token,
                                   accesskit_text_selection selection, cui_event_type operation) {
    mtx_lock(&a->mutex);
    const focused_text *text = &a->banks[a->live].text;
    request q = {.token = token, .text_run = text->first_run, .clipboard = operation};
    if (a->closed || !text->replaceable || !q.text_run || text->owner != token ||
        !text_position_offset(text, selection.anchor, &q.anchor) ||
        !text_position_offset(text, selection.focus, &q.cursor) || q.anchor > q.cursor ||
        (operation == CUI_EVENT_TEXT_PASTE && q.anchor != q.cursor))
        ++a->stats.rejected;
    else
        (void)enqueue_request(a, q, 0);
    mtx_unlock(&a->mutex);
}
static bool request_action(cui_accessibility *a, uint64_t token, cui_accessibility_action kind,
                           const cui_accessibility_set_value_v1 *value,
                           cui_accessibility_scroll_placement placement) {
    if (!a)
        return false;
    mtx_lock(&a->mutex);
    record *r = find_token(&a->banks[a->live], token);
    size_t index = action_index(kind);
    bool queued = false;
    if (a->closed || index == ACTION_COUNT || !r || !(r->actions & (1u << index)) ||
        (actions[index].numeric && !a->numeric_published) ||
        (kind == CUI_ACCESSIBILITY_SET_VALUE &&
         (!value || value->version != 1 || value->reserved || !isfinite(value->value))))
        ++a->stats.rejected;
    else
        queued = enqueue_request(
            a, (request){.token = token, .action = kind, .scroll_placement = placement},
            value ? value->value : 0);
    mtx_unlock(&a->mutex);
    return queued;
}
bool cui_accessibility_request(cui_accessibility *a, uint64_t token,
                               cui_accessibility_action kind) {
    return request_action(a, token, kind, NULL, CUI_ACCESSIBILITY_SCROLL_NEAREST);
}
bool cui_accessibility_request_set_value_v1(cui_accessibility *a, uint64_t token, uint32_t size,
                                            const cui_accessibility_set_value_v1 *value) {
    return request_action(a, token, CUI_ACCESSIBILITY_SET_VALUE,
                          size == sizeof(*value) ? value : NULL, CUI_ACCESSIBILITY_SCROLL_NEAREST);
}
size_t cui_accessibility_drain(cui_accessibility *a, cui_context *ui) {
    if (!a || !ui)
        return 0;
    size_t accepted = 0;
    mtx_lock(&a->mutex);
    if (a->numeric_published && !cui_accessibility_numeric_snapshot_ready(ui)) {
        suspend_numeric(a);
        a->stats.status = CUI_A11Y_INVALID;
    }
    while (a->count && !a->closed) {
        request q = a->requests[a->head];
        snapshot *s = &a->banks[a->live];
        record *r = find_token(s, q.token);
        size_t index = action_index(q.action);
        bool numeric = actions[index].numeric;
        if (q.text_run) {
            cui_text_input_state editor;
            cui_text_input_value_v1 value;
            bool valid = r && s->text.owner == q.token && s->text.first_run == q.text_run &&
                         cui_get_text_input_config(ui, &editor) && editor.owner == r->semantic.id &&
                         editor.generation == s->text.generation &&
                         cui_get_text_input_value_v1(ui, &value) &&
                         same_string(value.value, s->text.value);
            bool queued = false;
            if (valid) {
                if (q.clipboard)
                    queued = cui_queue_accessibility_text_clipboard_v1(
                        ui, editor.generation, editor.owner, q.clipboard, q.anchor, q.cursor);
                else if (q.replace_range)
                    queued = cui_queue_accessibility_text_replace_range_v1(
                        ui, editor.generation, editor.owner, q.anchor, q.cursor, q.replacement);
                else if (q.replacement.data)
                    queued = cui_queue_accessibility_text_replace_v1(ui, editor.generation,
                                                                     editor.owner, q.replacement);
                else
                    queued = cui_queue_text_input_selection_v1(ui, editor.generation, editor.owner,
                                                               q.anchor, q.cursor);
            }
            if (queued) {
                ++a->stats.accepted;
                ++accepted;
            } else if (valid && cui_last_error(ui) == CUI_ERROR_CAPACITY) {
                a->stats.status = CUI_A11Y_CAPACITY;
                break;
            } else
                ++a->stats.rejected;
        } else if (!r || (numeric && !(r->actions & (1u << index))) ||
                   !cui_accessibility_action_supported(ui, r->semantic.id, q.action))
            ++a->stats.rejected;
        else {
            cui_accessibility_set_value_v1 value = {.version = 1};
            bool queued;
            if (q.action == CUI_ACCESSIBILITY_SET_VALUE) {
                value.value = a->numeric_values[a->head];
                queued =
                    cui_queue_accessibility_set_value_v1(ui, r->semantic.id, sizeof(value), &value);
            } else if (q.action == CUI_ACCESSIBILITY_SCROLL_INTO_VIEW) {
                queued = cui_queue_accessibility_scroll_into_view_v1(ui, r->semantic.id,
                                                                     q.scroll_placement);
            } else {
                queued = cui_queue_accessibility_action(ui, r->semantic.id, q.action);
            }
            if (!queued && (!numeric || cui_last_error(ui) == CUI_ERROR_CAPACITY)) {
                a->stats.status = CUI_A11Y_CAPACITY;
                break;
            }
            if (queued) {
                ++a->stats.accepted;
                ++accepted;
            } else {
                a->stats.status = CUI_A11Y_INVALID;
                ++a->stats.rejected;
            }
        }
        if (a->numeric_values)
            a->numeric_values[a->head] = 0;
        release_replacement(a, q);
        a->head = (a->head + 1) % a->config.max_actions;
        --a->count;
    }
    mtx_unlock(&a->mutex);
    return accepted;
}
cui_accessibility_stats cui_accessibility_get_stats(cui_accessibility *a) {
    if (!a)
        return (cui_accessibility_stats){.status = CUI_A11Y_INVALID};
    mtx_lock(&a->mutex);
    cui_accessibility_stats s = a->stats;
    s.pending = a->count;
    mtx_unlock(&a->mutex);
    return s;
}
void cui_accessibility_destroy(cui_accessibility *a) {
    if (!a)
        return;
    mtx_lock(&a->mutex);
    a->closed = true;
    a->config.wake = NULL;
    suspend_numeric(a);
    a->count = 0;
    mtx_unlock(&a->mutex);
    accesskit_unix_adapter_free(a->adapter);
    release(a);
}
