/* SPDX-License-Identifier: MIT */
#ifndef CUI_INPUT_LIST_QUERY_INTERNAL_H
#define CUI_INPUT_LIST_QUERY_INTERNAL_H
#include "cui/cui_base.h"

typedef struct {
    /* One-based frame indices, zero when no such edit occurred. */
    size_t last_clipboard_edit, last_paste;
} cui_input_list_query_edits;

/* Built-in query fields retain modified boundary editing while delegating
 * navigation to their result list. Public delegation options remain explicit. */
cui_input_result cui_base_input_list_query(cui_context *, cui_id, cui_str, cui_edit *,
                                           cui_input_behavior_state *, cui_base_input_options,
                                           cui_input_list_query_edits *);
/* Publish query text after any synchronous choice handler has run. */
void cui_base_combobox_publish_value(cui_context *, cui_id, const cui_edit *);
#endif
