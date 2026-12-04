/* SPDX-License-Identifier: MIT */
#ifndef CUI_COMBOBOX_QUERY_INTERNAL_H
#define CUI_COMBOBOX_QUERY_INTERNAL_H
#include "cui/cui_choice.h"

/* Styled controls supply a synchronous hit test using their own query layout.
 * Base callers use the geometry already provided by the popup state. */
typedef struct {
    cui_input_hit_test_fn test;
    void *user;
} cui_combobox_query_hit;

cui_combobox_result
cui_base_combobox_with_query_hit(cui_context *, cui_id, cui_str, cui_edit *,
                                 const cui_choice_item *, size_t, cui_choice_item *, size_t,
                                 cui_id *, cui_choice_popup *, bool disabled, cui_selection_handler,
                                 cui_selection_event_result *, const cui_combobox_query_hit *);
cui_combobox_result cui_base_combobox_multi_with_query_hit(
    cui_context *, cui_id, cui_str, cui_edit *, const cui_choice_item *, size_t, cui_choice_item *,
    bool *, size_t, bool *, cui_choice_popup *, bool disabled, const cui_combobox_query_hit *);
#endif
