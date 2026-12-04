/* SPDX-License-Identifier: MIT */
#ifndef CUI_TABLE_INTERNAL_H
#define CUI_TABLE_INTERNAL_H
#include "cui/cui_table_events.h"

#define CUI_TABLE_BODY_CELL_PADDING 4

/* Bytes requested by cui_table_create, excluding allocator overhead. */
size_t cui_table_model_allocation_size_internal(size_t capacity);

/* Skip unloaded positions within a logical half-open interval. */
size_t cui_table_next_loaded_row_internal(const cui_table_model *, size_t begin, size_t end);
/* Keep the focus request when an owned cache replaces its rows in the same source. */
void cui_table_copy_window_focus_internal(cui_table_model *destination,
                                          const cui_table_model *source);

bool cui_table_column_padding_valid_internal(cui_border_edges);
size_t cui_table_column_padding_allocation_size_internal(void);
size_t cui_table_column_padding_bytes_internal(const cui_table_model *);
/* The destination has no padding and the same bound column order. */
void cui_table_move_column_padding_internal(cui_table_model *destination, cui_table_model *source);
/* Replace the bound descriptors with a validated permutation of the same keys. */
void cui_table_update_columns_internal(cui_table_model *, const cui_table_column *);
cui_border_edges cui_table_fit_padding_internal(cui_border_edges, float width, float height);
/* Always writes the applied insets, returning true for an authored override. */
bool cui_table_body_padding_internal(const cui_table_model *, size_t column, float width,
                                     float height, cui_border_edges *out);

/* A stable vertical gutter lets the fitted grid resolve its columns before
 * its height is known. Immediate tables keep their normal scrollbar layout. */
float cui_table_scrollbar_thickness_internal(cui_table_options, bool stable_vertical);
cui_scroll_geometry cui_table_scroll_layout_internal(const cui_table_model *, cui_table_options,
                                                     bool stable_vertical);
cui_table_event_result cui_table_reduce_events_internal(cui_context *, cui_id, cui_table_model *,
                                                        cui_table_state *, cui_table_options,
                                                        cui_table_event_handler,
                                                        bool stable_vertical);
cui_table_set_event_result
cui_table_reduce_set_events_internal(cui_context *, cui_id, cui_table_model *, cui_table_state *,
                                     cui_table_options, cui_table_selection_workspace,
                                     cui_table_set_event_handler, bool stable_vertical);

/* Styled submission checks this before consuming a pending reveal. */
cui_table_set_preflight cui_table_events_preflight_v2_internal(cui_context *, cui_id,
                                                               const cui_table_model *,
                                                               const cui_table_state *,
                                                               cui_table_options,
                                                               const cui_table_event_handler_v2 *);

/* Sort caller-owned scratch by row and source column key without allocating. */
void cui_table_selection_sort_internal(cui_table_selection *items, size_t count);
void cui_table_submit_root_internal(cui_context *, cui_id, cui_table_model *, cui_table_state *,
                                    cui_table_options, unsigned extra_rows, unsigned extra_cols);
void cui_table_submit_header_internal(cui_context *, cui_id, cui_table_model *, cui_table_state *,
                                      cui_table_options, size_t column, cui_id semantic_parent,
                                      unsigned row_index, unsigned column_offset);
void cui_table_submit_row_internal(cui_context *, cui_id, cui_table_model *, cui_table_state *,
                                   cui_table_options, size_t row, unsigned row_offset);
void cui_table_submit_cell_internal(cui_context *, cui_id, cui_table_model *, cui_table_state *,
                                    cui_table_options, size_t row, size_t column,
                                    cui_table_label_fn, void *userdata, unsigned row_offset);
#endif
