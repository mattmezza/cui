/* SPDX-License-Identifier: MIT */
#ifndef CUI_TREE_DROP_INTERNAL_H
#define CUI_TREE_DROP_INTERNAL_H
#include "cui/cui_tree_events.h"

/* Retained Tree enables context and drop capture independently. A transfer
 * hook observes an admitted release for which no local row accepted placement. */
typedef void (*cui_tree_transfer_release)(void *, const cui_tree_drop_request *);
float cui_tree_drop_scroll_delta(cui_context *, cui_rect clip, float y);
cui_tree_drop_result cui_tree_reduce_drop_internal(cui_context *, cui_id, cui_tree_model *,
                                                   cui_tree_state *, cui_id *selected,
                                                   cui_tree_options, cui_tree_interaction_handler,
                                                   bool context_requests, bool allow_start,
                                                   cui_tree_drop_options,
                                                   cui_tree_transfer_release);
cui_tree_multi_drop_result
cui_tree_reduce_multi_drop_internal(cui_context *, cui_id, cui_tree_model *, cui_tree_state *,
                                    cui_tree_selection *, cui_tree_options, cui_tree_multi_handler,
                                    bool allow_start, cui_tree_drop_options,
                                    cui_tree_transfer_release);
#endif
