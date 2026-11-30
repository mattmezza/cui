/* SPDX-License-Identifier: MIT */
#ifndef CUI_TREE_DROP_INTERNAL_H
#define CUI_TREE_DROP_INTERNAL_H
#include "cui/cui_tree_events.h"

/* Retained Tree enables context and drop capture independently. */
cui_tree_drop_result cui_tree_reduce_drop_internal(cui_context *, cui_id, cui_tree_model *,
                                                   cui_tree_state *, cui_id *selected,
                                                   cui_tree_options, cui_tree_interaction_handler,
                                                   bool context_requests, bool allow_start,
                                                   cui_tree_drop_options);
cui_tree_multi_drop_result
cui_tree_reduce_multi_drop_internal(cui_context *, cui_id, cui_tree_model *, cui_tree_state *,
                                    cui_tree_selection *, cui_tree_options, cui_tree_multi_handler,
                                    bool allow_start, cui_tree_drop_options);
#endif
