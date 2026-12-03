/* SPDX-License-Identifier: MIT */
#include "../core/cui_virtual_capture_internal.h"
#include "cui/cui_tree_events.h"
#include "cui_search_internal.h"
#include "cui_tree_drop_internal.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
typedef struct {
    size_t *parent, *end, *visible, *position, *indices, *ordinal, *children;
    size_t roots;
    cui_id *keys;
} cui_tree_bank;
typedef struct {
    double explicit_height;
    size_t fallback_rows;
} cui_tree_height_prefix;

struct cui_tree_model {
    size_t capacity, slots, count, visible_count, bytes;
    unsigned active;
    cui_tree_bank banks[2];
    const cui_tree_node *nodes;
    bool *expanded;
    const cui_tree_branch_state *branches;
    const float *row_heights;
    cui_tree_height_prefix *height_prefix;
    unsigned char *filter_flags;
    size_t filter_length;
    char filter[CUI_TREE_FILTER_MAX_BYTES];
};
enum { CUI_TREE_FILTER_KEEP = 1, CUI_TREE_FILTER_SUBTREE = 2, CUI_TREE_FILTER_OPEN = 4 };
static uint64_t cui_tree_hash(uint64_t x) {
    x ^= x >> 30;
    x *= UINT64_C(0xbf58476d1ce4e5b9);
    x ^= x >> 27;
    x *= UINT64_C(0x94d049bb133111eb);
    return x ^ (x >> 31);
}
cui_tree_model *cui_tree_create(size_t capacity) {
    if (!capacity || capacity > 100000)
        return NULL;
    cui_tree_model *m = calloc(1, sizeof(*m));
    if (!m)
        return NULL;
    m->capacity = capacity;
    m->filter_flags = malloc(capacity * sizeof *m->filter_flags);
    if (!m->filter_flags) {
        free(m);
        return NULL;
    }
    m->slots = 1;
    while (m->slots < capacity * 2)
        m->slots *= 2;
    m->bytes = sizeof(*m) + capacity * sizeof *m->filter_flags +
               2 * (capacity * 6 * sizeof(size_t) + m->slots * (sizeof(size_t) + sizeof(cui_id)));
    for (unsigned i = 0; i < 2; ++i) {
        cui_tree_bank *b = &m->banks[i];
        b->parent = malloc(capacity * sizeof(size_t));
        b->end = malloc(capacity * sizeof(size_t));
        b->visible = malloc(capacity * sizeof(size_t));
        b->position = malloc(capacity * sizeof(size_t));
        b->ordinal = malloc(capacity * sizeof(size_t));
        b->children = malloc(capacity * sizeof(size_t));
        b->indices = malloc(m->slots * sizeof(size_t));
        b->keys = calloc(m->slots, sizeof(cui_id));
        if (!b->parent || !b->end || !b->visible || !b->position || !b->indices || !b->keys ||
            !b->ordinal || !b->children) {
            cui_tree_destroy(m);
            return NULL;
        }
    }
    return m;
}
void cui_tree_destroy(cui_tree_model *m) {
    if (!m)
        return;
    for (unsigned i = 0; i < 2; ++i) {
        free(m->banks[i].parent);
        free(m->banks[i].end);
        free(m->banks[i].visible);
        free(m->banks[i].position);
        free(m->banks[i].indices);
        free(m->banks[i].keys);
        free(m->banks[i].ordinal);
        free(m->banks[i].children);
    }
    free(m->filter_flags);
    free(m->height_prefix);
    free(m);
}

static bool cui_tree_filter_opens(const cui_tree_model *m, size_t index) {
    return m->filter_length && (m->filter_flags[index] & CUI_TREE_FILTER_OPEN) &&
           m->banks[m->active].end[index] > index + 1;
}

static void cui_tree_mark_filter(cui_tree_model *m, const cui_tree_bank *b) {
    cui_str query = {m->filter, m->filter_length};
    bool ascii_query = cui_search_is_ascii(query);
    for (size_t i = 0; i < m->count; ++i) {
        size_t parent = b->parent[i];
        if (parent != SIZE_MAX && (m->filter_flags[parent] & CUI_TREE_FILTER_SUBTREE))
            m->filter_flags[i] = CUI_TREE_FILTER_KEEP | CUI_TREE_FILTER_SUBTREE;
        else if (cui_search_contains(m->nodes[i].label, query, ascii_query))
            m->filter_flags[i] =
                CUI_TREE_FILTER_KEEP | CUI_TREE_FILTER_SUBTREE | CUI_TREE_FILTER_OPEN;
        else
            m->filter_flags[i] = 0;
    }
    for (size_t i = m->count; i-- > 0;) {
        size_t parent = b->parent[i];
        if (parent != SIZE_MAX && (m->filter_flags[i] & CUI_TREE_FILTER_KEEP) &&
            !(m->filter_flags[parent] & CUI_TREE_FILTER_SUBTREE))
            m->filter_flags[parent] |= CUI_TREE_FILTER_KEEP | CUI_TREE_FILTER_OPEN;
    }
}

static void cui_tree_project(cui_tree_model *m) {
    cui_tree_bank *b = &m->banks[m->active];
    if (m->filter_length)
        cui_tree_mark_filter(m, b);
    memset(b->children, 0, m->count * sizeof *b->children);
    b->roots = 0;
    m->visible_count = 0;
    cui_tree_height_prefix *prefix = m->row_heights ? m->height_prefix : NULL;
    if (prefix)
        prefix[0] = (cui_tree_height_prefix){0};
    for (size_t i = 0; i < m->count; ++i) {
        size_t parent = b->parent[i];
        b->position[i] = SIZE_MAX;
        if (m->filter_length && !(m->filter_flags[i] & CUI_TREE_FILTER_KEEP))
            continue;
        if (parent != SIZE_MAX && (b->position[parent] == SIZE_MAX ||
                                   (!m->expanded[parent] && !cui_tree_filter_opens(m, parent))))
            continue;
        b->ordinal[i] = parent == SIZE_MAX ? ++b->roots : ++b->children[parent];
        b->position[i] = m->visible_count;
        b->visible[m->visible_count++] = i;
        if (prefix) {
            cui_tree_height_prefix entry = prefix[m->visible_count - 1];
            float height = m->row_heights[i];
            if (height)
                entry.explicit_height += height;
            else
                entry.fallback_rows++;
            prefix[m->visible_count] = entry;
        }
    }
}

cui_tree_error cui_tree_set_filter(cui_tree_model *m, cui_str query) {
    if (!m || (query.length && !query.data))
        return CUI_TREE_INVALID;
    if (query.length > CUI_TREE_FILTER_MAX_BYTES)
        return CUI_TREE_CAPACITY;
    for (size_t at = 0, width; at < query.length; at += width) {
        uint32_t scalar;
        if (!cui_utf8_decode((const unsigned char *)query.data + at, query.length - at, &width,
                             &scalar) ||
            !scalar)
            return CUI_TREE_INVALID;
    }
    if (query.length == m->filter_length &&
        (!query.length || !memcmp(m->filter, query.data, query.length)))
        return CUI_TREE_OK;
    if (query.length)
        memcpy(m->filter, query.data, query.length);
    m->filter_length = query.length;
    cui_tree_project(m);
    return CUI_TREE_OK;
}

cui_tree_error cui_tree_rebuild(cui_tree_model *m, const cui_tree_node *nodes, bool *expanded,
                                size_t count) {
    return cui_tree_rebuild_branches(m, nodes, expanded, NULL, count);
}
cui_tree_error cui_tree_rebuild_branches(cui_tree_model *m, const cui_tree_node *nodes,
                                         bool *expanded, const cui_tree_branch_state *branches,
                                         size_t count) {
    return cui_tree_rebuild_rows(m, nodes, expanded, branches, NULL, count);
}

cui_tree_error cui_tree_rebuild_rows(cui_tree_model *m, const cui_tree_node *nodes, bool *expanded,
                                     const cui_tree_branch_state *branches,
                                     const float *row_heights, size_t count) {
    if (!m || ((!nodes || !expanded) && count))
        return CUI_TREE_INVALID;
    if (count > m->capacity)
        return CUI_TREE_CAPACITY;
    cui_tree_bank *b = &m->banks[1 - m->active];
    memset(b->keys, 0, m->slots * sizeof(cui_id));
    size_t stack[64], depth = 0;
    bool overridden = false;
    for (size_t i = 0; i < count; ++i) {
        if (!nodes[i].key || (!nodes[i].label.data && nodes[i].label.length) ||
            nodes[i].depth > 63 || (!i && nodes[i].depth) ||
            (i && nodes[i].depth > nodes[i - 1].depth + 1) ||
            (branches && (unsigned)branches[i] > CUI_TREE_BRANCH_LOADING))
            return CUI_TREE_INVALID;
        if (row_heights && row_heights[i] != 0) {
            float height = row_heights[i];
            if (!isfinite(height) || height < 1 || height > 4096)
                return CUI_TREE_INVALID;
            overridden = true;
        }
        size_t slot = (size_t)cui_tree_hash(nodes[i].key) & (m->slots - 1);
        while (b->keys[slot] && b->keys[slot] != nodes[i].key)
            slot = (slot + 1) & (m->slots - 1);
        if (b->keys[slot])
            return CUI_TREE_DUPLICATE_KEY;
        b->keys[slot] = nodes[i].key;
        b->indices[slot] = i;
        while (depth > nodes[i].depth)
            b->end[stack[--depth]] = i;
        b->parent[i] = nodes[i].depth ? stack[nodes[i].depth - 1] : SIZE_MAX;
        stack[nodes[i].depth] = i;
        depth = nodes[i].depth + 1;
    }
    while (depth)
        b->end[stack[--depth]] = count;
    if (overridden && !m->height_prefix) {
        size_t bytes = (m->capacity + 1) * sizeof *m->height_prefix;
        m->height_prefix = malloc(bytes);
        if (!m->height_prefix)
            return CUI_TREE_OUT_OF_MEMORY;
        m->bytes += bytes;
    }
    m->active = 1 - m->active;
    m->count = count;
    m->nodes = nodes;
    m->expanded = expanded;
    m->branches = branches;
    m->row_heights = overridden ? row_heights : NULL;
    cui_tree_project(m);
    return CUI_TREE_OK;
}
size_t cui_tree_count(const cui_tree_model *m) {
    return m ? m->count : 0;
}
size_t cui_tree_visible_count(const cui_tree_model *m) {
    return m ? m->visible_count : 0;
}
size_t cui_tree_memory_bytes(const cui_tree_model *m) {
    return m ? m->bytes : 0;
}
bool cui_tree_get_node(const cui_tree_model *m, size_t index, cui_tree_node *node) {
    if (!m || !node || index >= m->count)
        return false;
    *node = m->nodes[index];
    return true;
}
bool cui_tree_expanded(const cui_tree_model *m, size_t index) {
    return m && index < m->count && m->expanded[index];
}
bool cui_tree_visible_node(const cui_tree_model *m, size_t visible, size_t *index) {
    if (!m || !index || visible >= m->visible_count)
        return false;
    *index = m->banks[m->active].visible[visible];
    return true;
}
bool cui_tree_node_index(const cui_tree_model *m, cui_id key, size_t *index) {
    if (!m || !key || !index)
        return false;
    const cui_tree_bank *b = &m->banks[m->active];
    size_t slot = (size_t)cui_tree_hash(key) & (m->slots - 1);
    while (b->keys[slot]) {
        if (b->keys[slot] == key) {
            *index = b->indices[slot];
            return true;
        }
        slot = (slot + 1) & (m->slots - 1);
    }
    return false;
}
bool cui_tree_parent(const cui_tree_model *m, size_t index, size_t *parent) {
    if (!m || !parent || index >= m->count || m->banks[m->active].parent[index] == SIZE_MAX)
        return false;
    *parent = m->banks[m->active].parent[index];
    return true;
}
cui_tree_branch_state cui_tree_branch_state_at(const cui_tree_model *m, size_t index) {
    return m && m->branches && index < m->count ? m->branches[index] : CUI_TREE_BRANCH_AUTO;
}
bool cui_tree_is_branch(const cui_tree_model *m, size_t index) {
    return m && index < m->count &&
           (m->banks[m->active].end[index] > index + 1 ||
            cui_tree_branch_state_at(m, index) != CUI_TREE_BRANCH_AUTO);
}
bool cui_tree_effectively_expanded(const cui_tree_model *m, size_t index) {
    return cui_tree_is_branch(m, index) && (m->expanded[index] || cui_tree_filter_opens(m, index));
}
bool cui_tree_has_toggle(const cui_tree_model *m, size_t index) {
    return cui_tree_is_branch(m, index) && !cui_tree_filter_opens(m, index);
}
bool cui_tree_set_expanded(cui_tree_model *m, cui_id key, bool expanded) {
    size_t index;
    if (!cui_tree_node_index(m, key, &index) || !cui_tree_is_branch(m, index) ||
        m->expanded[index] == expanded)
        return false;
    m->expanded[index] = expanded;
    return cui_tree_rebuild_rows(m, m->nodes, m->expanded, m->branches, m->row_heights, m->count) ==
           CUI_TREE_OK;
}
static bool cui_tree_selection_valid(const cui_tree_selection *selection) {
    return selection && (!selection->capacity || selection->keys) &&
           selection->count <= selection->capacity &&
           selection->capacity <= SIZE_MAX / sizeof *selection->keys;
}
bool cui_tree_selection_init(cui_tree_selection *selection, cui_id *keys, size_t capacity) {
    cui_tree_selection empty = {.keys = keys, .capacity = capacity};
    if (!selection || !cui_tree_selection_valid(&empty))
        return false;
    *selection = empty;
    return true;
}
static size_t cui_tree_selection_position(const cui_tree_selection *selection, cui_id key) {
    size_t lo = 0, hi = selection->count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (selection->keys[mid] < key)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}
bool cui_tree_selection_contains(const cui_tree_selection *selection, cui_id key) {
    if (!key || !cui_tree_selection_valid(selection))
        return false;
    size_t at = cui_tree_selection_position(selection, key);
    return at < selection->count && selection->keys[at] == key;
}
cui_tree_error cui_tree_selection_set(cui_tree_selection *selection, cui_id key, bool selected) {
    if (!key || !cui_tree_selection_valid(selection))
        return CUI_TREE_INVALID;
    size_t at = cui_tree_selection_position(selection, key);
    bool previous = at < selection->count && selection->keys[at] == key;
    if (previous == selected)
        return CUI_TREE_OK;
    if (selected) {
        if (selection->count == selection->capacity)
            return CUI_TREE_CAPACITY;
        memmove(selection->keys + at + 1, selection->keys + at,
                (selection->count - at) * sizeof *selection->keys);
        selection->keys[at] = key;
        ++selection->count;
    } else {
        --selection->count;
        memmove(selection->keys + at, selection->keys + at + 1,
                (selection->count - at) * sizeof *selection->keys);
    }
    return CUI_TREE_OK;
}
static float cui_tree_default_row(float height) {
    return isfinite(height) && height > 0 ? fminf(height, 4096) : 32;
}

static double cui_tree_row_offset(const cui_tree_model *m, size_t position, float fallback) {
    if (!m->row_heights)
        return (double)position * fallback;
    cui_tree_height_prefix prefix = m->height_prefix[position];
    return prefix.explicit_height + (double)prefix.fallback_rows * fallback;
}

static float cui_tree_row_extent(const cui_tree_model *m, size_t position, float fallback) {
    if (m->row_heights) {
        float height = m->row_heights[m->banks[m->active].visible[position]];
        if (height)
            return height;
    }
    return fallback;
}

bool cui_tree_row_metrics(const cui_tree_model *m, size_t position, float row, float *top,
                          float *height) {
    if (!m || position >= m->visible_count)
        return false;
    float fallback = cui_tree_default_row(row);
    if (top)
        *top = (float)cui_tree_row_offset(m, position, fallback);
    if (height)
        *height = cui_tree_row_extent(m, position, fallback);
    return true;
}

static size_t cui_tree_find_row_edge(const cui_tree_model *m, float row, double target,
                                     bool row_end) {
    size_t lo = 0, hi = m->visible_count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        double edge = cui_tree_row_offset(m, row_end ? mid + 1 : mid, row);
        if (edge < target || (row_end && edge == target))
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

cui_tree_view cui_tree_viewport(const cui_tree_model *m, float scroll, float height, float row,
                                size_t overscan) {
    cui_tree_view view = {0};
    if (!m)
        return view;
    row = cui_tree_default_row(row);
    if (!isfinite(height) || height < 0)
        height = 0;
    double total = m->row_heights ? cui_tree_row_offset(m, m->visible_count, row)
                                  : (float)m->visible_count * row;
    view.total = (float)total;
    view.scroll = !isfinite(scroll) ? 0 : fmaxf(0, fminf(scroll, fmaxf(0, view.total - height)));
    size_t first, last;
    if (m->row_heights) {
        first = cui_tree_find_row_edge(m, row, view.scroll, true);
        last = cui_tree_find_row_edge(m, row, (double)view.scroll + height, false);
    } else {
        double start = view.scroll / row;
        double end = ceil(((double)view.scroll + height) / row);
        first = start > (double)m->visible_count ? m->visible_count : (size_t)start;
        last = end > (double)m->visible_count ? m->visible_count : (size_t)end;
    }
    if (last < first)
        last = first;
    view.begin = first > overscan ? first - overscan : 0;
    view.end = overscan > m->visible_count - last ? m->visible_count : last + overscan;
    if (m->row_heights) {
        view.before = (float)cui_tree_row_offset(m, view.begin, row);
        view.after = (float)(total - cui_tree_row_offset(m, view.end, row));
    } else {
        view.before = (float)view.begin * row;
        view.after = (float)(m->visible_count - view.end) * row;
    }
    return view;
}
static float cui_tree_row_height(cui_tree_options options) {
    return cui_tree_default_row(options.row_height);
}
static float cui_tree_height(cui_tree_options options) {
    return isfinite(options.height) && options.height > 0 ? options.height : 240;
}
static float cui_tree_nearest_row(float current, float top, float bottom) {
    float first = fminf(top, bottom), last = fmaxf(top, bottom);
    return fminf(fmaxf(current, first), last);
}

bool cui_tree_reveal_item(cui_tree_model *m, cui_tree_state *s, cui_id key,
                          cui_tree_options options, cui_tree_reveal_alignment alignment,
                          bool expand_ancestors) {
    size_t index;
    if (!s || alignment < CUI_TREE_REVEAL_NEAREST || alignment > CUI_TREE_REVEAL_BOTTOM ||
        !cui_tree_node_index(m, key, &index))
        return false;

    const cui_tree_bank *bank = &m->banks[m->active];
    if (bank->position[index] == SIZE_MAX) {
        if (!expand_ancestors ||
            (m->filter_length && !(m->filter_flags[index] & CUI_TREE_FILTER_KEEP)))
            return false;
        for (size_t parent = bank->parent[index]; parent != SIZE_MAX; parent = bank->parent[parent])
            if (!cui_tree_filter_opens(m, parent))
                m->expanded[parent] = true;
        cui_tree_project(m);
    }

    float row = cui_tree_row_height(options), height = cui_tree_height(options);
    size_t position = bank->position[index];
    float top = (float)cui_tree_row_offset(m, position, row);
    float extent = cui_tree_row_extent(m, position, row), bottom = top + extent - height;
    float offset = top;
    switch (alignment) {
    case CUI_TREE_REVEAL_NEAREST: {
        float current = cui_tree_viewport(m, s->scroll, height, row, 0).scroll;
        offset = cui_tree_nearest_row(current, top, bottom);
        break;
    }
    case CUI_TREE_REVEAL_TOP:
        break;
    case CUI_TREE_REVEAL_CENTER:
        offset = top + (extent - height) / 2;
        break;
    case CUI_TREE_REVEAL_BOTTOM:
        offset = bottom;
        break;
    }
    s->scroll = cui_tree_viewport(m, offset, height, row, 0).scroll;
    return true;
}
cui_id cui_tree_row_id(cui_id root, cui_id key) {
    return root ^ cui_tree_hash(key + UINT64_C(0x3977b83c42e1d193));
}
cui_id cui_tree_toggle_id(cui_id root, cui_id key) {
    return cui_tree_row_id(root, key) ^ UINT64_C(0xb092ae86e31fc8f9);
}
static uint64_t cui_tree_unhash(uint64_t x) {
    x ^= (x >> 31) ^ (x >> 62);
    x *= UINT64_C(0x319642b2d24d8ec3);
    x ^= (x >> 27) ^ (x >> 54);
    x *= UINT64_C(0x96de1b173f119089);
    return x ^ (x >> 30) ^ (x >> 60);
}
static bool cui_tree_hit(const cui_tree_model *m, cui_id root, cui_id target, size_t *index) {
    cui_id key = cui_tree_unhash(target ^ root) - UINT64_C(0x3977b83c42e1d193);
    if (cui_tree_node_index(m, key, index) && m->banks[m->active].position[*index] != SIZE_MAX)
        return true;
    key = cui_tree_unhash(target ^ root ^ UINT64_C(0xb092ae86e31fc8f9)) -
          UINT64_C(0x3977b83c42e1d193);
    return cui_tree_node_index(m, key, index) && m->banks[m->active].position[*index] != SIZE_MAX &&
           !cui_tree_filter_opens(m, *index);
}
static cui_str cui_tree_typeahead(cui_tree_state *state, const cui_event *event) {
    cui_str input = cui_search_event_text(event);
    if (input.length > sizeof(event->text))
        input.length = sizeof(event->text);
    size_t capacity = sizeof(state->search) - 1;
    if (state->search_length > capacity)
        state->search_length = 0;
    if (!cui_search_repeated_scalar((cui_str){state->search, state->search_length}, input)) {
        while (input.length && state->search_length < capacity) {
            uint32_t scalar;
            size_t width = 1;
            if (cui_utf8_decode((const unsigned char *)input.data, input.length, &width, &scalar) &&
                scalar >= 0x20 && (scalar < 0x7f || scalar >= 0xa0)) {
                if (width > capacity - state->search_length)
                    break;
                memcpy(state->search + state->search_length, input.data, width);
                state->search_length += width;
            }
            input.data += width;
            input.length -= width;
        }
    }
    state->search[state->search_length] = 0;
    state->search_time = 0;
    return (cui_str){state->search, state->search_length};
}
static size_t cui_tree_enabled_position(const cui_tree_model *m, size_t position, int direction) {
    const cui_tree_bank *b = &m->banks[m->active];
    for (size_t n = 0; n < m->visible_count; ++n) {
        if (direction < 0) {
            if (!position)
                return SIZE_MAX;
            --position;
        } else {
            if (position + 1 >= m->visible_count)
                return SIZE_MAX;
            ++position;
        }
        if (!m->nodes[b->visible[position]].disabled)
            return position;
    }
    return SIZE_MAX;
}
static bool cui_tree_event_evidence(cui_context *ui, cui_id id, size_t index, cui_event_type type,
                                    cui_component_event_metadata *out) {
    if (!cui_frame_paint_enabled(ui) || !cui_frame_sequence(ui))
        return false;
    cui_activation_snapshot snapshot;
    if (cui_event_activation_snapshot(ui, index, &snapshot) &&
        cui_component_event_from_activation(out, CUI_COMPONENT_EVENT_CHANGE, &snapshot)) {
        out->target = id;
        return true;
    }
    cui_component_event_source source = CUI_COMPONENT_EVENT_SOURCE_UNKNOWN;
    switch (type) {
    case CUI_EVENT_POINTER_UP:
        source = CUI_COMPONENT_EVENT_SOURCE_POINTER;
        break;
    case CUI_EVENT_KEY_DOWN:
    case CUI_EVENT_KEY_UP:
        source = CUI_COMPONENT_EVENT_SOURCE_KEYBOARD;
        break;
    case CUI_EVENT_ACCESSIBILITY_ACTION:
        source = CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY;
        break;
    default:
        break;
    }
    return cui_component_event_init(out, CUI_COMPONENT_EVENT_CHANGE, id, source) &&
           cui_component_event_set_frame_index(out, cui_frame_sequence(ui), index);
}
static void cui_tree_selection_notify(cui_tree_event_result *out, cui_tree_handler handler,
                                      cui_component_event_metadata evidence, cui_id previous,
                                      cui_id value, size_t index) {
    if (!handler.on_selection_change || previous == value)
        return;
    cui_tree_selection_change change = {evidence, previous, value, index};
    handler.on_selection_change(handler.user, &change);
    if (out->selection_count == SIZE_MAX)
        out->count_overflow = true;
    else
        ++out->selection_count;
}
static bool cui_tree_expand_observed(cui_tree_model *model, size_t index, bool expanded,
                                     cui_tree_handler handler, cui_tree_event_result *out,
                                     const cui_component_event_metadata *evidence) {
    cui_id key = model->nodes[index].key;
    bool previous = model->expanded[index];
    bool changed = cui_tree_set_expanded(model, key, expanded);
    if (evidence && handler.on_expansion_change && previous != model->expanded[index]) {
        cui_tree_expansion_change event = {*evidence, key, index, previous, model->expanded[index]};
        handler.on_expansion_change(handler.user, &event);
        if (out->expansion_count == SIZE_MAX)
            out->count_overflow = true;
        else
            ++out->expansion_count;
    }
    return changed;
}
static void cui_tree_activation_notify(cui_tree_event_result *out, cui_tree_handler handler,
                                       cui_component_event_metadata evidence, cui_id key,
                                       size_t index) {
    if (!handler.on_activate)
        return;
    evidence.kind = CUI_COMPONENT_EVENT_ACTIVATE;
    cui_tree_activation event = {evidence, key, index};
    handler.on_activate(handler.user, &event);
    if (out->activation_count == SIZE_MAX)
        out->count_overflow = true;
    else
        ++out->activation_count;
}
static void cui_tree_request_context(cui_context *ui, cui_id id, const cui_tree_model *model,
                                     size_t hit, size_t event_index, const cui_event *input,
                                     cui_tree_interaction_handler handler,
                                     cui_tree_interaction_result *out) {
    uint64_t frame = cui_frame_sequence(ui);
    if (!frame || !cui_pointer_scope_allowed(ui, 0) || model->nodes[hit].disabled)
        return;
    bool pointer = input->type == CUI_EVENT_POINTER_DOWN;
    cui_id key = model->nodes[hit].key;
    cui_tree_context_request request = {.node_key = key,
                                        .row_id = cui_tree_row_id(id, key),
                                        .node_index = hit,
                                        .modifiers = input->modifiers};
    cui_component_event_source source =
        pointer ? CUI_COMPONENT_EVENT_SOURCE_POINTER : CUI_COMPONENT_EVENT_SOURCE_KEYBOARD;
    if (!cui_component_event_init(&request.event, CUI_COMPONENT_EVENT_REQUEST, id, source) ||
        !cui_component_event_set_frame_index(&request.event, frame, event_index))
        return;
    if (pointer) {
        if (!isfinite(input->x) || !isfinite(input->y))
            return;
        request.anchor = (cui_rect){input->x, input->y, 0, 0};
        request.has_anchor = true;
        request.pointer_type = input->pointer_type;
        request.pointer_id = input->pointer_id;
        request.pointer_device = input->pointer_device;
        request.click_count = input->click_count;
    } else {
        request.key = input->key;
        cui_rect row = cui_bounds(ui, request.row_id), body = cui_bounds(ui, id);
        float x = fmaxf(row.x, body.x), y = fmaxf(row.y, body.y);
        float w = fminf(row.x + row.w, body.x + body.w) - x;
        float h = fminf(row.y + row.h, body.y + body.h) - y;
        if (isfinite(x) && isfinite(y) && isfinite(w) && isfinite(h) && w > 0 && h > 0) {
            request.anchor = (cui_rect){x, y, w, h};
            request.has_anchor = true;
        }
    }
    if (!cui_consume_event(ui, event_index))
        return;
    out->context_count++;
    out->last_context = request;
    if (handler.on_context_request)
        handler.on_context_request(handler.user, &request);
}
typedef struct {
    cui_tree_selection *selection;
    cui_tree_multi_result *result;
    void (*on_membership_change)(void *, const cui_tree_membership_change *);
    void *user;
} cui_tree_multi_dispatch;

static void cui_tree_change_membership(cui_tree_multi_dispatch *multi, cui_id key, size_t index,
                                       const cui_component_event_metadata *evidence) {
    bool previous = cui_tree_selection_contains(multi->selection, key);
    cui_tree_error error = cui_tree_selection_set(multi->selection, key, !previous);
    if (error != CUI_TREE_OK) {
        multi->result->selection_capacity_reached |= error == CUI_TREE_CAPACITY;
        return;
    }
    ++multi->result->membership_changes;
    if (evidence && multi->on_membership_change) {
        cui_tree_membership_change change = {*evidence, key, index, previous, !previous};
        multi->on_membership_change(multi->user, &change);
    }
}

typedef struct {
    cui_tree_drop_options options;
    size_t *count;
    cui_tree_drop_request *last;
    bool allow_start;
    cui_tree_transfer_release transfer;
} cui_tree_drop_dispatch;

static bool cui_tree_drop_node(const cui_tree_model *model, cui_id key, size_t *index) {
    return cui_tree_node_index(model, key, index) &&
           model->banks[model->active].position[*index] != SIZE_MAX &&
           !model->nodes[*index].disabled;
}

static cui_pointer_activation_sample cui_tree_drop_sample(const cui_event *input) {
    return (cui_pointer_activation_sample){.x = input->x,
                                           .y = input->y,
                                           .modifiers = input->modifiers,
                                           .click_count = input->click_count,
                                           .type = input->pointer_type,
                                           .button = input->pointer_button,
                                           .contact = input->pointer_id,
                                           .device = input->pointer_device};
}

static cui_tree_drop_target cui_tree_drop_at(cui_context *ui, cui_id id, const cui_tree_model *m,
                                             const cui_tree_state *state, cui_tree_options options,
                                             size_t index, float x, float y, size_t source) {
    cui_tree_view view = cui_tree_viewport(m, state->scroll, cui_tree_height(options),
                                           cui_tree_row_height(options), options.overscan);
    const cui_tree_bank *bank = &m->banks[m->active];
    for (size_t p = view.begin; p < view.end; ++p) {
        size_t hit = bank->visible[p];
        if (m->nodes[hit].disabled)
            continue;
        cui_id key = m->nodes[hit].key, row = cui_tree_row_id(id, key);
        cui_rect bounds = cui_bounds(ui, row);
        if (bounds.h <= 0 || y < bounds.y || y >= bounds.y + bounds.h)
            continue;
        bool hovered = index == SIZE_MAX ? cui_core_pointer_over(ui, row, x, y, NULL)
                                         : cui_event_hovered(ui, index, row);
        if (!hovered)
            continue;
        for (size_t ancestor = hit; ancestor != SIZE_MAX; ancestor = bank->parent[ancestor])
            if (ancestor == source)
                return (cui_tree_drop_target){0};
        float fraction = (y - bounds.y) / bounds.h;
        cui_tree_drop_placement placement = CUI_TREE_DROP_BEFORE;
        if (cui_tree_is_branch(m, hit)) {
            if (fraction >= 2.f / 3.f)
                placement = CUI_TREE_DROP_AFTER;
            else if (fraction >= 1.f / 3.f)
                placement = CUI_TREE_DROP_INTO;
        } else if (fraction >= .5f) {
            placement = CUI_TREE_DROP_AFTER;
        }
        return (cui_tree_drop_target){m->nodes[source].key, key, placement};
    }
    return (cui_tree_drop_target){0};
}

static void cui_tree_drop_preview(cui_context *ui, cui_tree_drop_state *state,
                                  cui_tree_drop_target next) {
    if (next.source != state->preview.source || next.anchor != state->preview.anchor ||
        next.placement != state->preview.placement) {
        state->preview = next;
        cui_invalidate(ui);
    }
}

float cui_tree_drop_scroll_delta(cui_context *ui, cui_rect clip, float y) {
    float dt = cui_frame_delta(ui), zone = fminf(32, clip.h / 3);
    if (!isfinite(dt) || dt <= 0 || zone <= 0)
        return 0;
    float pressure = (fmaxf(0, y - (clip.y + clip.h - zone)) - fmaxf(0, clip.y + zone - y)) / zone;
    return pressure * 480 * fminf(dt, .05f);
}

static void cui_tree_drop_scroll(cui_context *ui, cui_id id, const cui_tree_model *model,
                                 cui_tree_state *view, cui_tree_options options,
                                 cui_tree_drop_state *drag, float previous_scroll, float maximum) {
    size_t source;
    if (maximum <= 0 || (!drag->dragging && !drag->cancelled) ||
        !cui_tree_drop_node(model, drag->source, &source))
        return;
    cui_id row = cui_tree_row_id(id, drag->source);
    if (!cui_core_keep_virtual_capture(ui, row, id, &drag->press,
                                       drag->dragging ? CUI_CURSOR_GRABBING : CUI_CURSOR_DEFAULT) ||
        !drag->dragging)
        return;
    float x, y;
    cui_rect clip;
    cui_tree_drop_target preview = {0};
    if (cui_core_virtual_capture_position(ui, row, &x, &y) &&
        cui_core_pointer_over(ui, id, x, y, &clip)) {
        view->scroll =
            fminf(maximum, fmaxf(0, view->scroll + cui_tree_drop_scroll_delta(ui, clip, y)));
        if (view->scroll == previous_scroll)
            preview = cui_tree_drop_at(ui, id, model, view, options, SIZE_MAX, x, y, source);
    }
    /* Old row bounds cannot describe a preview after the viewport moves. */
    cui_tree_drop_preview(ui, drag, preview);
}

static void cui_tree_drop_reset(cui_context *ui, cui_tree_drop_state *state) {
    if (state->dragging || state->preview.anchor)
        cui_invalidate(ui);
    state->source = 0;
    state->preview = (cui_tree_drop_target){0};
    state->dragging = false;
    state->cancelled = false;
}

static void cui_tree_drop_emit(cui_context *ui, cui_id id, cui_tree_drop_dispatch *drop,
                               size_t index, const cui_event *input, cui_tree_drop_target target) {
    cui_tree_drop_request request = {.target = target,
                                     .press = drop->options.state->press,
                                     .release = cui_tree_drop_sample(input)};
    if (!cui_component_event_init(&request.event, CUI_COMPONENT_EVENT_REQUEST, id,
                                  CUI_COMPONENT_EVENT_SOURCE_POINTER) ||
        !cui_component_event_set_frame_index(&request.event, cui_frame_sequence(ui), index))
        return;
    if (!target.anchor) {
        drop->transfer(drop->options.user, &request);
        return;
    }
    *drop->last = request;
    ++*drop->count; /* Bounded by this frame's dispatched event count. */
    if (drop->options.on_request)
        drop->options.on_request(drop->options.user, &request);
}

/* True bypasses legacy reduction for this input. Press and ordinary tap still
 * follow the established Tree routing and activation path. */
static bool cui_tree_drop_step(cui_context *ui, cui_id id, const cui_tree_model *model,
                               const cui_tree_state *view, cui_tree_options options,
                               cui_tree_drop_dispatch *drop, size_t index, const cui_event *input) {
    cui_tree_drop_state *state = drop->options.state;
    cui_id target = cui_event_target(ui, index);
    cui_id source_row = state->source ? cui_tree_row_id(id, state->source) : 0;
    bool same_contact = input->pointer_type == state->press.type &&
                        input->pointer_id == state->press.contact &&
                        input->pointer_device == state->press.device;
    bool consumed = cui_event_consumed(ui, index);
    if (input->type == CUI_EVENT_CANCEL && source_row &&
        (input->pointer_type != CUI_POINTER_TOUCH || same_contact || target == source_row)) {
        cui_tree_drop_reset(ui, state);
        return false;
    }
    if (input->type == CUI_EVENT_KEY_DOWN && input->key == CUI_KEY_ESCAPE && state->dragging &&
        !consumed && !input->ime_composing && !input->prefer_character_input) {
        state->dragging = false;
        state->cancelled = true;
        cui_tree_drop_preview(ui, state, (cui_tree_drop_target){0});
        cui_invalidate(ui);
        cui_consume_event(ui, index);
        return true;
    }

    size_t source;
    bool finite = isfinite(input->x) && isfinite(input->y);
    if (input->type == CUI_EVENT_POINTER_DOWN && input->pointer_button == CUI_POINTER_PRIMARY &&
        drop->allow_start && !consumed && finite && !source_row && target &&
        (input->pointer_type != CUI_POINTER_TOUCH || drop->options.touch) &&
        cui_tree_hit(model, id, target, &source) && !model->nodes[source].disabled &&
        target == cui_tree_row_id(id, model->nodes[source].key)) {
        state->source = model->nodes[source].key;
        state->press = cui_tree_drop_sample(input);
        return false;
    }
    if (!source_row || !same_contact)
        return false;
    if (state->press.type == CUI_POINTER_TOUCH && !drop->options.touch && !state->cancelled) {
        if (!state->dragging) {
            cui_tree_drop_reset(ui, state);
            return false;
        }
        state->cancelled = true;
        state->dragging = false;
        cui_tree_drop_preview(ui, state, (cui_tree_drop_target){0});
        cui_invalidate(ui);
    }

    bool valid_source = cui_tree_drop_node(model, state->source, &source);
    if (input->type == CUI_EVENT_POINTER_MOVE && !consumed && finite && !state->cancelled &&
        target == source_row && valid_source) {
        float dx = input->x - state->press.x, dy = input->y - state->press.y;
        if (!state->dragging && dx * dx + dy * dy >= 64) {
            state->dragging = true;
            cui_invalidate(ui);
        }
        if (state->dragging) {
            cui_tree_drop_preview(
                ui, state,
                cui_tree_drop_at(ui, id, model, view, options, index, input->x, input->y, source));
            cui_consume_event(ui, index);
            return true;
        }
    }
    if (input->type != CUI_EVENT_POINTER_UP || input->pointer_button != CUI_POINTER_PRIMARY)
        return false;

    bool suppress = state->dragging || state->cancelled;
    bool admitted = state->dragging && !consumed && finite && target == source_row && valid_source;
    cui_tree_drop_target destination = {0};
    if (admitted)
        destination =
            cui_tree_drop_at(ui, id, model, view, options, index, input->x, input->y, source);
    if (suppress) {
        if (target == source_row)
            cui_cancel_event_activation(ui, index);
        if (target == source_row && !consumed)
            cui_consume_event(ui, index);
        if (destination.anchor)
            cui_tree_drop_emit(ui, id, drop, index, input, destination);
        else if (admitted && drop->transfer)
            cui_tree_drop_emit(ui, id, drop, index, input,
                               (cui_tree_drop_target){.source = state->source});
    }
    cui_tree_drop_reset(ui, state);
    return suppress && target == source_row;
}

static cui_tree_result
cui_tree_reduce_common(cui_context *ui, cui_id id, cui_tree_model *m, cui_tree_state *s,
                       cui_id *selected, cui_tree_options o, cui_tree_interaction_handler observers,
                       cui_tree_event_result *out, cui_tree_interaction_result *interactions,
                       cui_tree_multi_dispatch *multi, cui_tree_drop_dispatch *drop) {
    cui_tree_result result = {0};
    if (!ui || !m || !s || !selected) {
        result.error = CUI_TREE_INVALID;
        return result;
    }
    cui_id before = *selected;
    float scroll_before = s->scroll;
    cui_tree_handler handler = observers.events;
    if (s->search_length >= sizeof(s->search))
        s->search_length = 0;
    if (!isfinite(s->search_time) || s->search_time < 0)
        s->search_time = 0;
    if (isfinite(o.dt) && o.dt > 0)
        s->search_time = o.dt > .75f ? .76f : s->search_time + o.dt;
    if (s->search_time > .75f)
        s->search_length = 0;
    size_t cursor;
    if (!cui_tree_node_index(m, s->cursor, &cursor) ||
        m->banks[m->active].position[cursor] == SIZE_MAX || m->nodes[cursor].disabled) {
        bool found = false;
        if (cui_tree_node_index(m, *selected, &cursor) &&
            m->banks[m->active].position[cursor] != SIZE_MAX && !m->nodes[cursor].disabled)
            found = true;
        if (!found)
            for (size_t p = 0; p < m->visible_count; ++p) {
                size_t candidate = m->banks[m->active].visible[p];
                if (m->nodes[candidate].disabled)
                    continue;
                if (!found) {
                    cursor = candidate;
                    found = true;
                }
                if (!multi ||
                    cui_tree_selection_contains(multi->selection, m->nodes[candidate].key)) {
                    cursor = candidate;
                    break;
                }
            }
        s->cursor = found ? m->nodes[cursor].key : 0;
    }
    size_t count;
    const cui_event *events = cui_frame_events(ui, &count);
    const cui_id routed_focus = cui_focused(ui);
    cui_id source = 0, reveal = 0;
    if (drop && drop->options.state) {
        cui_tree_drop_state *drag = drop->options.state;
        uint64_t frame = cui_frame_sequence(ui);
        uint64_t next = drag->frame == UINT64_MAX ? 1 : drag->frame + 1;
        bool enabled = frame && !o.disabled && cui_frame_input_snapshot_ready(ui) &&
                       cui_frame_paint_enabled(ui) && cui_pointer_scope_allowed(ui, 0);
        if (drag->tree != id || frame != next || !enabled)
            cui_tree_drop_reset(ui, drag);
        drag->tree = id;
        drag->frame = frame;
        if (!enabled)
            drop = NULL;
        else {
            size_t slot;
            if (drag->preview.anchor && !cui_tree_drop_node(m, drag->preview.anchor, &slot))
                cui_tree_drop_preview(ui, drag, (cui_tree_drop_target){0});
        }
    } else {
        drop = NULL;
    }
    for (size_t e = 0; e < count && !o.disabled; ++e) {
        if (drop && cui_tree_drop_step(ui, id, m, s, o, drop, e, &events[e]))
            continue;
        if (cui_event_consumed(ui, e))
            continue;
        cui_id activation = cui_event_activation(ui, e), target = cui_event_target(ui, e);
        size_t hit = SIZE_MAX;
        if (!cui_tree_hit(m, id, target, &hit))
            continue;
        if (hit == SIZE_MAX || m->nodes[hit].disabled)
            continue;
        if (interactions) {
            const cui_event *input = &events[e];
            bool secondary =
                input->pointer_button == CUI_POINTER_SECONDARY &&
                (input->type == CUI_EVENT_POINTER_DOWN || input->type == CUI_EVENT_POINTER_UP);
            bool context_key =
                (input->type == CUI_EVENT_KEY_DOWN || input->type == CUI_EVENT_KEY_UP) &&
                (input->key == CUI_KEY_CONTEXT_MENU || input->key == CUI_KEY_F10);
            bool shortcut = input->type == CUI_EVENT_KEY_DOWN && !input->repeat &&
                            !input->ime_composing && !input->prefer_character_input &&
                            ((input->key == CUI_KEY_CONTEXT_MENU && !input->modifiers) ||
                             (input->key == CUI_KEY_F10 && input->modifiers == CUI_MOD_SHIFT));
            if (secondary || context_key) {
                size_t row = hit, local;
                if (shortcut && source == target && cui_tree_node_index(m, s->cursor, &local) &&
                    m->banks[m->active].position[local] != SIZE_MAX)
                    row = local;
                if (shortcut || input->type == CUI_EVENT_POINTER_DOWN)
                    cui_tree_request_context(ui, id, m, row, e, input, observers, interactions);
                continue;
            }
        }
        bool accessibility = events[e].type == CUI_EVENT_ACCESSIBILITY_ACTION;
        if (accessibility) {
            if (!cui_frame_sequence(ui) || !cui_pointer_scope_allowed(ui, 0))
                continue;
            if (events[e].accessibility_action == CUI_ACCESSIBILITY_FOCUS) {
                source = target;
                s->cursor = m->nodes[hit].key;
                s->search_length = 0;
                reveal = target;
                /* The router may have already focused the last target before
                 * this reducer handles preceding local navigation. */
                if (target == routed_focus && target != cui_focused(ui))
                    cui_focus(ui, target);
                continue;
            }
            if (!activation)
                continue;
        }
        cui_component_event_metadata evidence;
        bool observe = out &&
                       (handler.on_selection_change || handler.on_expansion_change ||
                        handler.on_activate || (multi && multi->on_membership_change)) &&
                       cui_tree_event_evidence(ui, id, e, events[e].type, &evidence);
        if (activation == cui_tree_toggle_id(id, m->nodes[hit].key)) {
            if (cui_tree_expand_observed(m, hit, !m->expanded[hit], handler, out,
                                         observe ? &evidence : NULL))
                result.expansion_changed = true;
            s->cursor = m->nodes[hit].key;
            cui_id row = cui_tree_row_id(id, s->cursor);
            cui_focus(ui, row);
            if (accessibility)
                reveal = row;
            continue;
        }
        if (activation == cui_tree_row_id(id, m->nodes[hit].key)) {
            cui_id key = m->nodes[hit].key;
            if (multi) {
                cui_tree_change_membership(multi, key, hit, observe ? &evidence : NULL);
            } else {
                cui_id previous = *selected;
                *selected = key;
                if (observe)
                    cui_tree_selection_notify(out, handler, evidence, previous, key, hit);
                key = *selected;
            }
            s->cursor = key;
            result.activated = key;
            if (accessibility && target == cui_focused(ui))
                reveal = target;
            if (observe)
                cui_tree_activation_notify(out, handler, evidence, key, hit);
        }
        if (source != target && (source || s->cursor != m->nodes[hit].key))
            s->cursor = m->nodes[hit].key;
        source = target;
        if (!cui_tree_node_index(m, s->cursor, &cursor))
            continue;
        size_t position = m->banks[m->active].position[cursor], next = SIZE_MAX;
        bool was_expanded = m->expanded[cursor];
        if (cui_search_is_typeahead(&events[e])) {
            cui_str prefix = cui_tree_typeahead(s, &events[e]);
            if (prefix.length)
                for (size_t p = 1; p <= m->visible_count; ++p) {
                    size_t candidate = (position + p) % m->visible_count,
                           index = m->banks[m->active].visible[candidate];
                    if (!m->nodes[index].disabled &&
                        cui_search_has_prefix(m->nodes[index].label, prefix)) {
                        next = candidate;
                        break;
                    }
                }
        } else if (events[e].type == CUI_EVENT_KEY_DOWN) {
            cui_key key = events[e].key;
            if (key == CUI_KEY_UP || key == CUI_KEY_DOWN)
                next = cui_tree_enabled_position(m, position, key == CUI_KEY_UP ? -1 : 1);
            else if (key == CUI_KEY_HOME || key == CUI_KEY_END) {
                for (size_t p = 0; p < m->visible_count; ++p) {
                    size_t candidate = key == CUI_KEY_HOME ? p : m->visible_count - 1 - p;
                    if (!m->nodes[m->banks[m->active].visible[candidate]].disabled) {
                        next = candidate;
                        break;
                    }
                }
            } else if (key == CUI_KEY_LEFT) {
                if (cui_tree_has_toggle(m, cursor) && m->expanded[cursor])
                    result.expansion_changed |= cui_tree_expand_observed(
                        m, cursor, false, handler, out, observe ? &evidence : NULL);
                else {
                    size_t parent = cursor;
                    while (cui_tree_parent(m, parent, &parent))
                        if (!m->nodes[parent].disabled) {
                            next = m->banks[m->active].position[parent];
                            break;
                        }
                }
            } else if (key == CUI_KEY_RIGHT && cui_tree_is_branch(m, cursor)) {
                if (!cui_tree_effectively_expanded(m, cursor))
                    result.expansion_changed |= cui_tree_expand_observed(
                        m, cursor, true, handler, out, observe ? &evidence : NULL);
                else {
                    for (size_t candidate = position + 1; candidate < m->visible_count;
                         ++candidate) {
                        size_t child = m->banks[m->active].visible[candidate];
                        if (m->nodes[child].depth <= m->nodes[cursor].depth)
                            break;
                        if (m->banks[m->active].parent[child] == cursor &&
                            !m->nodes[child].disabled) {
                            next = candidate;
                            break;
                        }
                    }
                }
            }
        }
        if (events[e].type == CUI_EVENT_KEY_DOWN &&
            (events[e].key == CUI_KEY_LEFT || events[e].key == CUI_KEY_RIGHT) &&
            (m->expanded[cursor] != was_expanded || (next != SIZE_MAX && next != position)))
            cui_consume_event(ui, e);
        if (next != SIZE_MAX && next < m->visible_count) {
            cursor = m->banks[m->active].visible[next];
            s->cursor = m->nodes[cursor].key;
            if (!multi && !o.manual_selection) {
                cui_id previous = *selected;
                *selected = s->cursor;
                if (observe)
                    cui_tree_selection_notify(out, handler, evidence, previous, *selected, cursor);
            }
            reveal = cui_tree_row_id(id, s->cursor);
            cui_focus(ui, reveal);
        }
    }
    float row = cui_tree_row_height(o), height = cui_tree_height(o);
    if (reveal && reveal == cui_focused(ui) && cui_tree_hit(m, id, reveal, &cursor)) {
        size_t position = m->banks[m->active].position[cursor];
        float top = (float)cui_tree_row_offset(m, position, row);
        float extent = cui_tree_row_extent(m, position, row);
        if (m->row_heights)
            s->scroll = cui_tree_nearest_row(s->scroll, top, top + extent - height);
        else if (top < s->scroll)
            s->scroll = top;
        else if (top + row > s->scroll + height)
            s->scroll = top + row - height;
    }
    cui_tree_view view = cui_tree_viewport(m, s->scroll, height, row, o.overscan);
    s->scroll = view.scroll;
    float maximum = fmaxf(0, view.total - height);
    if (!o.disabled && cui_pointer_scope_allowed(ui, 0)) {
        for (size_t e = 0; e < count; ++e) {
            const cui_event *event = &events[e];
            if (event->type != CUI_EVENT_SCROLL || cui_event_consumed(ui, e) ||
                cui_event_target(ui, e) != id || !isfinite(event->dy) || event->dy == 0)
                continue;
            float delta = event->dy * (event->scroll_precise ? 1 : row);
            float next = fminf(maximum, fmaxf(0, s->scroll - delta));
            if (next != s->scroll) {
                s->scroll = next;
                cui_consume_event(ui, e);
            } else {
                cui_defer_scroll_event(ui, e, id);
            }
        }
    }
    if (drop && drop->options.state->preview.anchor) {
        size_t slot;
        if (s->scroll != scroll_before ||
            !cui_tree_drop_node(m, drop->options.state->source, &slot) ||
            !cui_tree_drop_node(m, drop->options.state->preview.anchor, &slot))
            cui_tree_drop_preview(ui, drop->options.state, (cui_tree_drop_target){0});
    }
    if (drop)
        cui_tree_drop_scroll(ui, id, m, s, o, drop->options.state, scroll_before, maximum);
    result.selection_changed = *selected != before;
    if (result.selection_changed || result.expansion_changed || result.activated ||
        s->scroll != scroll_before)
        cui_invalidate(ui);
    return result;
}

cui_tree_result cui_tree_reduce(cui_context *ui, cui_id id, cui_tree_model *m, cui_tree_state *s,
                                cui_id *selected, cui_tree_options options) {
    return cui_tree_reduce_common(ui, id, m, s, selected, options,
                                  (cui_tree_interaction_handler){0}, NULL, NULL, NULL, NULL);
}
cui_tree_event_result cui_tree_reduce_events(cui_context *ui, cui_id id, cui_tree_model *m,
                                             cui_tree_state *s, cui_id *selected,
                                             cui_tree_options options, cui_tree_handler handler) {
    cui_tree_event_result out = {0};
    if (!ui || !id || !m || !s || !selected) {
        out.result.error = CUI_TREE_INVALID;
        return out;
    }
    out.result = cui_tree_reduce_common(ui, id, m, s, selected, options,
                                        (cui_tree_interaction_handler){.events = handler}, &out,
                                        NULL, NULL, NULL);
    return out;
}

cui_tree_interaction_result cui_tree_reduce_interactions(cui_context *ui, cui_id id,
                                                         cui_tree_model *model,
                                                         cui_tree_state *state, cui_id *selected,
                                                         cui_tree_options options,
                                                         cui_tree_interaction_handler handler) {
    cui_tree_interaction_result out = {0};
    if (!ui || !id || !model || !state || !selected || !cui_frame_is_submitting(ui)) {
        out.events.result.error = CUI_TREE_INVALID;
        return out;
    }
    out.events.result = cui_tree_reduce_common(ui, id, model, state, selected, options, handler,
                                               &out.events, &out, NULL, NULL);
    return out;
}

static cui_tree_multi_result
cui_tree_reduce_multi_common(cui_context *ui, cui_id id, cui_tree_model *model,
                             cui_tree_state *state, cui_tree_selection *selection,
                             cui_tree_options options, cui_tree_multi_handler handler,
                             cui_tree_drop_dispatch *drop) {
    cui_tree_multi_result out = {0};
    if (!ui || !id || !model || !state || !cui_tree_selection_valid(selection) ||
        !cui_frame_is_submitting(ui)) {
        out.interactions.events.result.error = CUI_TREE_INVALID;
        return out;
    }
    if (!cui_frame_sequence(ui) || !cui_pointer_scope_allowed(ui, 0)) {
        if (drop && drop->options.state)
            cui_tree_drop_reset(ui, drop->options.state);
        return out;
    }
    cui_tree_interaction_handler observers = {
        .events = {.on_expansion_change = handler.on_expansion_change,
                   .on_activate = handler.on_activate,
                   .user = handler.user},
        .on_context_request = handler.on_context_request,
        .user = handler.user};
    cui_tree_multi_dispatch multi = {selection, &out, handler.on_membership_change, handler.user};
    cui_id single = 0;
    out.interactions.events.result = cui_tree_reduce_common(
        ui, id, model, state, &single, options, observers, &out.interactions.events,
        handler.skip_context_requests ? NULL : &out.interactions, &multi, drop);
    return out;
}

cui_tree_multi_result cui_tree_reduce_multi(cui_context *ui, cui_id id, cui_tree_model *model,
                                            cui_tree_state *state, cui_tree_selection *selection,
                                            cui_tree_options options,
                                            cui_tree_multi_handler handler) {
    return cui_tree_reduce_multi_common(ui, id, model, state, selection, options, handler, NULL);
}

cui_tree_multi_drop_result cui_tree_reduce_multi_drop_internal(
    cui_context *ui, cui_id id, cui_tree_model *model, cui_tree_state *state,
    cui_tree_selection *selection, cui_tree_options options, cui_tree_multi_handler handler,
    bool allow_start, cui_tree_drop_options drop, cui_tree_transfer_release transfer) {
    cui_tree_multi_drop_result out = {0};
    cui_tree_drop_dispatch dispatch = {drop, &out.drop_count, &out.last_drop, allow_start,
                                       transfer};
    out.multi =
        cui_tree_reduce_multi_common(ui, id, model, state, selection, options, handler, &dispatch);
    return out;
}

cui_tree_multi_drop_result
cui_tree_reduce_multi_with_drop(cui_context *ui, cui_id id, cui_tree_model *model,
                                cui_tree_state *state, cui_tree_selection *selection,
                                cui_tree_options options, cui_tree_multi_handler handler,
                                cui_tree_drop_options drop) {
    return cui_tree_reduce_multi_drop_internal(ui, id, model, state, selection, options, handler,
                                               true, drop, NULL);
}

cui_tree_drop_result cui_tree_reduce_drop_internal(
    cui_context *ui, cui_id id, cui_tree_model *model, cui_tree_state *state, cui_id *selected,
    cui_tree_options options, cui_tree_interaction_handler handler, bool context_requests,
    bool allow_start, cui_tree_drop_options drop, cui_tree_transfer_release transfer) {
    cui_tree_drop_result result = {0};
    if (!ui || !id || !model || !state || !selected || !cui_frame_is_submitting(ui)) {
        result.interactions.events.result.error = CUI_TREE_INVALID;
        return result;
    }
    cui_tree_drop_dispatch dispatch = {drop, &result.drop_count, &result.last_drop, allow_start,
                                       transfer};
    result.interactions.events.result = cui_tree_reduce_common(
        ui, id, model, state, selected, options, handler, &result.interactions.events,
        context_requests ? &result.interactions : NULL, NULL, &dispatch);
    return result;
}

cui_tree_drop_result cui_tree_reduce_with_drop(cui_context *ui, cui_id id, cui_tree_model *model,
                                               cui_tree_state *state, cui_id *selected,
                                               cui_tree_options options,
                                               cui_tree_interaction_handler handler,
                                               cui_tree_drop_options drop) {
    return cui_tree_reduce_drop_internal(ui, id, model, state, selected, options, handler, true,
                                         true, drop, NULL);
}

void cui_tree_submit_drop_targets(cui_context *ui, cui_id id, const cui_tree_model *m,
                                  const cui_tree_state *state, cui_tree_options options,
                                  cui_tree_drop_options drop) {
    if (!ui || !id || !m || !state || !drop.state || options.disabled ||
        !cui_pointer_scope_allowed(ui, 0))
        return;
    cui_tree_view view = cui_tree_viewport(m, state->scroll, cui_tree_height(options),
                                           cui_tree_row_height(options), options.overscan);
    for (size_t p = view.begin; p < view.end; ++p) {
        size_t i = m->banks[m->active].visible[p];
        if (m->nodes[i].disabled)
            continue;
        cui_id key = m->nodes[i].key;
        cui_id row = cui_tree_row_id(id, key);
        bool dragging = drop.state->dragging && drop.state->source == key;
        cui_set_cursor(ui, row, dragging ? CUI_CURSOR_GRABBING : CUI_CURSOR_GRAB);
        if (drop.touch)
            cui_set_touch_drag_priority(ui, row, true);
    }
}

static void cui_tree_submit_common(cui_context *ui, cui_id id, cui_tree_model *m, cui_tree_state *s,
                                   cui_id selected, const cui_tree_selection *multiple,
                                   cui_tree_options o) {
    if (!ui || !m || !s)
        return;
    float row = cui_tree_row_height(o), height = cui_tree_height(o);
    cui_tree_view view = cui_tree_viewport(m, s->scroll, height, row, o.overscan);
    cui_interact(ui, id, CUI_ROLE_TREE, cui_string("Tree"), o.disabled, false,
                 (float)m->visible_count);
    cui_set_tab_stop(ui, id, false);
    float maximum = fmaxf(0, view.total - height);
    cui_set_semantic_details(ui, id,
                             (cui_semantic_details){.multiselectable = multiple != NULL,
                                                    .scrollable = !o.disabled && maximum > 0,
                                                    .scroll_y = view.scroll,
                                                    .scroll_max_y = maximum});
    for (size_t p = view.begin; p < view.end; ++p) {
        size_t i = m->banks[m->active].visible[p], parent = m->banks[m->active].parent[i];
        cui_id key = m->nodes[i].key, row_id = cui_tree_row_id(id, key);
        bool expanded = cui_tree_effectively_expanded(m, i);
        bool active = multiple ? cui_tree_selection_contains(multiple, key) : selected == key;
        cui_interact(ui, row_id, CUI_ROLE_TREEITEM, m->nodes[i].label,
                     o.disabled || m->nodes[i].disabled, active, (float)m->nodes[i].depth);
        cui_set_semantic_details(
            ui, row_id,
            (cui_semantic_details){
                .selected = active,
                .level = m->nodes[i].depth + 1,
                .pos_in_set = (unsigned)m->banks[m->active].ordinal[i],
                .set_size = (unsigned)(parent == SIZE_MAX ? m->banks[m->active].roots
                                                          : m->banks[m->active].children[parent]),
                .expanded = expanded,
                .busy = expanded && cui_tree_branch_state_at(m, i) == CUI_TREE_BRANCH_LOADING,
                .pointer_activatable = !o.disabled && !m->nodes[i].disabled,
                .parent = parent == SIZE_MAX ? id : cui_tree_row_id(id, m->nodes[parent].key)});
        if (cui_tree_is_branch(m, i))
            (void)cui_set_semantic_expandable_v1(ui, row_id, true);
        cui_set_tab_stop(ui, row_id, key == s->cursor);
        if (cui_tree_has_toggle(m, i)) {
            cui_id toggle = cui_tree_toggle_id(id, key);
            cui_interact(ui, toggle, CUI_ROLE_BUTTON,
                         m->expanded[i] ? cui_string("Collapse") : cui_string("Expand"),
                         o.disabled || m->nodes[i].disabled, false, 0);
            cui_set_semantic_details(
                ui, toggle, (cui_semantic_details){.parent = row_id, .expanded = m->expanded[i]});
            (void)cui_set_semantic_expandable_v1(ui, toggle, true);
            cui_set_tab_stop(ui, toggle, false);
        }
    }
}
void cui_tree_submit(cui_context *ui, cui_id id, cui_tree_model *m, cui_tree_state *s,
                     cui_id selected, cui_tree_options options) {
    cui_tree_submit_common(ui, id, m, s, selected, NULL, options);
}
void cui_tree_submit_multi(cui_context *ui, cui_id id, cui_tree_model *m, cui_tree_state *s,
                           const cui_tree_selection *selection, cui_tree_options options) {
    if (cui_tree_selection_valid(selection))
        cui_tree_submit_common(ui, id, m, s, 0, selection, options);
}
cui_tree_result cui_base_tree(cui_context *ui, cui_id id, cui_tree_model *m, cui_tree_state *s,
                              cui_id *selected, cui_tree_options o) {
    cui_tree_result result = cui_tree_reduce(ui, id, m, s, selected, o);
    if (selected)
        cui_tree_submit(ui, id, m, s, *selected, o);
    return result;
}

cui_tree_event_result cui_base_tree_events(cui_context *ui, cui_id id, cui_tree_model *m,
                                           cui_tree_state *s, cui_id *selected,
                                           cui_tree_options options, cui_tree_handler handler) {
    cui_tree_event_result out = cui_tree_reduce_events(ui, id, m, s, selected, options, handler);
    if (ui && id && m && s && selected)
        cui_tree_submit(ui, id, m, s, *selected, options);
    return out;
}
