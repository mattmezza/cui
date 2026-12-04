/* SPDX-License-Identifier: MIT */
#ifndef CUI_TREE_PAINT_INTERNAL_H
#define CUI_TREE_PAINT_INTERNAL_H
#include "../core/cui_scroll_reveal_internal.h"
#include "cui/cui_tree_events.h"

/* Submit semantics and paint after input reduction. A predicate lets the
 * retained bridge substitute content on individual rows. NULL applies
 * presentation to every row, as the public Styled entry points do. */
typedef bool (*cui_tree_row_content_predicate)(size_t node_index, void *user);
typedef struct {
    float height_limit, reveal_offset;
    cui_scroll_y_anchor anchor;
} cui_tree_fit_y;
bool cui_tree_paint_internal(cui_context *, cui_id, const cui_theme *, cui_tree_model *,
                             cui_tree_state *, cui_id selected, const cui_tree_selection *,
                             cui_tree_options, cui_tree_presentation,
                             cui_tree_row_content_predicate, cui_tree_drop_options,
                             const cui_tree_drop_target *incoming, cui_tree_fit_y);
#endif
