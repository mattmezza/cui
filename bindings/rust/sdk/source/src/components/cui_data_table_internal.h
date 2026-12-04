/* SPDX-License-Identifier: MIT */
#ifndef CUI_DATA_TABLE_INTERNAL_H
#define CUI_DATA_TABLE_INTERNAL_H
#include "cui/cui_table_events.h"

typedef struct {
    float height_limit;
    cui_size *body;
} cui_data_table_fit_y;

cui_table_result cui_data_table_render_internal(
    cui_context *, cui_id, const cui_theme *, cui_table_model *, cui_table_state *,
    cui_table_options, const cui_data_table_parts_v1 *, cui_table_label_fn, cui_table_cell_fn,
    void *, const cui_table_event_handler *, const cui_table_set_event_handler *,
    cui_table_selection_workspace, cui_data_table_fit_y);
#endif
