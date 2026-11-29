/* SPDX-License-Identifier: MIT */
#ifndef CUI_TABS_REORDER_INTERNAL_H
#define CUI_TABS_REORDER_INTERNAL_H
#include "cui/cui_choice.h"

/* Copy the final admitted drop independently of the current insertion marker. */
typedef struct {
    cui_id moved, before;
    size_t event_index;
} cui_tab_drop;

bool cui_base_tabs_reorder(cui_context *, const cui_choice_item *, size_t count, cui_id *selected,
                           cui_tabs_options, cui_tab_drop *);

#endif
