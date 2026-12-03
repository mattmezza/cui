/* SPDX-License-Identifier: MIT */
#ifndef CUI_INPUT_LIST_QUERY_INTERNAL_H
#define CUI_INPUT_LIST_QUERY_INTERNAL_H
#include "cui/cui_base.h"

typedef struct {
    /* One-based frame indices, zero when no such edit occurred. */
    size_t last_clipboard_or_host_edit, last_opening_edit;
} cui_input_list_query_edits;

/* Built-in query fields retain modified boundary editing while delegating
 * navigation to their result list. Combobox supplies edit tracking and accepts
 * host edits. Command passes NULL and does not publish a host-editable value. */
cui_input_result cui_base_input_list_query(cui_context *, cui_id, cui_str, cui_edit *,
                                           cui_input_behavior_state *, cui_base_input_options,
                                           cui_input_list_query_edits *);
/* Publish query text after any synchronous choice handler has run. */
void cui_base_combobox_publish_value(cui_context *, cui_id, const cui_edit *);
#endif
