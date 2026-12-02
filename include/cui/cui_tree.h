/* SPDX-License-Identifier: MIT */
#ifndef CUI_TREE_H
#define CUI_TREE_H
#include "cui.h"
#include "cui_theme.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    cui_id key;
    cui_str label;
    unsigned depth;
    bool disabled;
} cui_tree_node;
typedef struct cui_tree_model cui_tree_model;
typedef enum {
    CUI_TREE_OK,
    CUI_TREE_INVALID,
    CUI_TREE_CAPACITY,
    CUI_TREE_DUPLICATE_KEY,
    CUI_TREE_OUT_OF_MEMORY
} cui_tree_error;
typedef enum {
    CUI_TREE_BRANCH_AUTO = 0,
    CUI_TREE_BRANCH_UNLOADED,
    CUI_TREE_BRANCH_LOADING
} cui_tree_branch_state;
cui_tree_model *cui_tree_create(size_t capacity);
void cui_tree_destroy(cui_tree_model *);
/* Preorder: first depth=0, depth may increase only by one, maximum depth=63.
 * Borrowed nodes/expanded arrays must remain valid until next successful rebuild.
 * Rebuild is atomic on validation failure; no allocation after create. */
cui_tree_error cui_tree_rebuild(cui_tree_model *, const cui_tree_node *, bool *expanded,
                                size_t count);
/* Optional parallel branch states. UNLOADED and LOADING keep a folder
 * expandable before children arrive. An expanded LOADING row is busy.
 * The array is borrowed and immutable through the next successful rebuild.
 * NULL gives the same inferred branches as cui_tree_rebuild. Loading work
 * and commits of new data are caller-owned. */
cui_tree_error cui_tree_rebuild_branches(cui_tree_model *, const cui_tree_node *, bool *expanded,
                                         const cui_tree_branch_state *branches, size_t count);
/* Optional row heights parallel to nodes. Zero uses the Tree fallback. Other
 * entries must be finite and within [1, 4096] logical pixels. Borrow heights
 * unchanged until the next successful rebuild. Expansion and filtering keep
 * the overrides. The first mixed model allocates bounded projection storage
 * retained until destroy. Failure preserves the previous model. */
cui_tree_error cui_tree_rebuild_rows(cui_tree_model *, const cui_tree_node *, bool *expanded,
                                     const cui_tree_branch_state *branches,
                                     const float *row_heights, size_t count);
cui_tree_branch_state cui_tree_branch_state_at(const cui_tree_model *, size_t index);
enum { CUI_TREE_FILTER_MAX_BYTES = 255 };
/* Copy a UTF-8 label substring query. Empty clears the filter. Matching
 * folders keep their known subtree. Matching folders and paths to matches
 * open in the projection without changing stored expansion or selection.
 * Rebuilds reapply the query. Invalid or oversized queries leave it intact.
 * Apply between submissions, outside interaction observers. */
cui_tree_error cui_tree_set_filter(cui_tree_model *, cui_str query);
/* Projected row state for custom rendering. A forced-open branch has no
 * toggle. The stored expansion remains available through cui_tree_expanded. */
bool cui_tree_effectively_expanded(const cui_tree_model *, size_t node_index);
bool cui_tree_has_toggle(const cui_tree_model *, size_t node_index);
size_t cui_tree_count(const cui_tree_model *);
size_t cui_tree_visible_count(const cui_tree_model *);
size_t cui_tree_memory_bytes(const cui_tree_model *);
bool cui_tree_get_node(const cui_tree_model *, size_t index, cui_tree_node *);
bool cui_tree_expanded(const cui_tree_model *, size_t index);
bool cui_tree_visible_node(const cui_tree_model *, size_t visible_index, size_t *node_index);
bool cui_tree_node_index(const cui_tree_model *, cui_id key, size_t *node_index);
bool cui_tree_parent(const cui_tree_model *, size_t node_index, size_t *parent_index);
bool cui_tree_is_branch(const cui_tree_model *, size_t node_index);
bool cui_tree_set_expanded(cui_tree_model *, cui_id key, bool expanded);
/* Bounded selection backed by caller storage. Initialize before use and keep
 * the array writable while the Tree is submitted. Entries [0, count) are
 * sorted by key and can be read directly. Change membership through the API.
 * Keys survive model rebuilds and filtering. Zero is reserved. */
typedef struct {
    cui_id *keys;
    size_t count, capacity;
} cui_tree_selection;
bool cui_tree_selection_init(cui_tree_selection *, cui_id *storage, size_t capacity);
bool cui_tree_selection_contains(const cui_tree_selection *, cui_id key);
/* Idempotent and silent. Inserting into a full set preserves its contents. */
cui_tree_error cui_tree_selection_set(cui_tree_selection *, cui_id key, bool selected);
typedef struct {
    size_t begin, end;
    float before, after, total, scroll;
} cui_tree_view;
cui_tree_view cui_tree_viewport(const cui_tree_model *, float scroll, float height,
                                float row_height, size_t overscan);
/* Project a visible row's offset from the unscrolled content start and its
 * height. Either output may be NULL. Use the viewport's same fallback height. */
bool cui_tree_row_metrics(const cui_tree_model *, size_t visible_position, float row_height,
                          float *top, float *height);
typedef struct {
    cui_id cursor;
    char search[64]; /* Complete UTF-8 prefix, up to 63 bytes plus NUL. */
    size_t search_length;
    float search_time, scroll;
} cui_tree_state;
typedef struct {
    bool disabled, manual_selection;
    /* Styled Tree width -1 fits a definite enclosing Column's inner width.
     * A definite zero width omits the Tree. An unresolved width defaults to 320. */
    float width, height, row_height, dt; /* Row height is also the non-precise wheel step. */
    size_t overscan;
    const cui_scrollbar_style *scrollbar_style;
} cui_tree_options;
typedef enum {
    CUI_TREE_REVEAL_NEAREST,
    CUI_TREE_REVEAL_TOP,
    CUI_TREE_REVEAL_CENTER,
    CUI_TREE_REVEAL_BOTTOM,
} cui_tree_reveal_alignment;
/* Reveal a loaded key before submitting the Tree with the same options.
 * True means the key was resolved, even when scrolling was unnecessary.
 * False leaves expansion and scroll unchanged. When requested, open the
 * collapsed ancestors needed to show the row in the current filter.
 * This changes only expansion and scroll and dispatches no events. */
bool cui_tree_reveal_item(cui_tree_model *, cui_tree_state *, cui_id key, cui_tree_options,
                          cui_tree_reveal_alignment, bool expand_ancestors);
typedef struct {
    bool selection_changed, expansion_changed;
    cui_id activated;
    cui_tree_error error;
} cui_tree_result;
typedef struct {
    cui_tree_node node;
    size_t node_index;
    cui_id row_id;
    bool branch, expanded, selected, focused, disabled;
    cui_color text_color;
} cui_tree_row_info;
typedef void (*cui_tree_row_content_fn)(cui_context *, const cui_theme *, const cui_tree_row_info *,
                                        void *user);
typedef struct {
    cui_tree_row_content_fn content;
    void *user;
} cui_tree_presentation;
cui_id cui_tree_row_id(cui_id container, cui_id node_key);
cui_id cui_tree_toggle_id(cui_id container, cui_id node_key);
/* Applied input observers: see cui_tree_events.h. */
/* Base handles input and semantics without drawing. Lay out visible row and
 * toggle IDs. Enabled published rows accept targeted accessibility Focus and
 * Activate. Focus moves the cursor without changing selection. */
cui_tree_result cui_tree_reduce(cui_context *, cui_id, cui_tree_model *, cui_tree_state *,
                                cui_id *selected, cui_tree_options);
void cui_tree_submit(cui_context *, cui_id, cui_tree_model *, cui_tree_state *, cui_id selected,
                     cui_tree_options);
/* Use after cui_tree_reduce_multi when providing row geometry in Base C. */
void cui_tree_submit_multi(cui_context *, cui_id, cui_tree_model *, cui_tree_state *,
                           const cui_tree_selection *, cui_tree_options);
cui_tree_result cui_base_tree(cui_context *, cui_id, cui_tree_model *, cui_tree_state *,
                              cui_id *selected, cui_tree_options);
cui_tree_result cui_tree(cui_context *, cui_id, const cui_theme *, cui_tree_model *,
                         cui_tree_state *, cui_id *selected, cui_tree_options);
/* Replaces the visible label with passive content in each submitted row,
 * including overscan. Tree keeps its label for semantics and typeahead, and
 * owns indentation, the branch control and all row interactions. NULL content
 * uses the ordinary label. The callback runs after reduction; row info and
 * userdata are borrowed during submission. Keep submitted paint data valid
 * through rendering. Use normal child layout, with no portals or input work. */
cui_tree_result cui_tree_present(cui_context *, cui_id, const cui_theme *, cui_tree_model *,
                                 cui_tree_state *, cui_id *selected, cui_tree_options,
                                 cui_tree_presentation);
#ifdef __cplusplus
}
#endif
#endif
