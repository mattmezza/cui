/* SPDX-License-Identifier: MIT */
#ifndef CUI_TABLE_INTERNAL_H
#define CUI_TABLE_INTERNAL_H
#include "cui/cui_table.h"

#define CUI_TABLE_BODY_CELL_PADDING 4

/* Bytes requested by cui_table_create, excluding allocator overhead. */
size_t cui_table_model_allocation_size_internal(size_t capacity);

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

/* Sort caller-owned scratch by row and source column key without allocating. */
void cui_table_selection_sort_internal(cui_table_selection *items, size_t count);
#endif
