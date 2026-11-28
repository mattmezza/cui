/* SPDX-License-Identifier: MIT */
#ifndef CUI_TABLE_INTERNAL_H
#define CUI_TABLE_INTERNAL_H
#include "cui/cui_table.h"

#define CUI_TABLE_BODY_CELL_PADDING 4

/* Bytes requested by cui_table_create, excluding allocator overhead. */
size_t cui_table_model_allocation_size_internal(size_t capacity);

/* Sort caller-owned scratch by row and source column key without allocating. */
void cui_table_selection_sort_internal(cui_table_selection *items, size_t count);
#endif
