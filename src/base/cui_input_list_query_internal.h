/* SPDX-License-Identifier: MIT */
#ifndef CUI_INPUT_LIST_QUERY_INTERNAL_H
#define CUI_INPUT_LIST_QUERY_INTERNAL_H
#include "cui/cui_base.h"

typedef struct cui_input_list_query_edits {
    /* One-based frame indices, zero when no such edit occurred. */
    size_t last_clipboard_or_host_edit, last_opening_edit;
    size_t only_host_edit; /* Set when exactly one event changes text and it is a host edit. */
} cui_input_list_query_edits;

/* Built-in query fields retain modified boundary editing while delegating
 * navigation to their result list. They accept host edits for published queries. */
cui_input_result cui_base_input_list_query(cui_context *, cui_id, cui_str, cui_edit *,
                                           cui_input_behavior_state *, cui_base_input_options,
                                           cui_input_list_query_edits *);
/* Publish the bounded focused value. Call again if a late edit changes the query. */
void cui_base_publish_query_text(cui_context *, cui_id, const cui_edit *);
/* Combobox also exposes its unfocused semantic query value. */
void cui_base_combobox_publish_value(cui_context *, cui_id, const cui_edit *);
#endif
