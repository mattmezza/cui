/* SPDX-License-Identifier: MIT */
#ifndef CUI_COLUMN_WIDTH_INTERNAL_H
#define CUI_COLUMN_WIDTH_INTERNAL_H
#include "cui/cui.h"

/* Inner width of the open, unclipped column when its width can be resolved
 * before all children are submitted. Zero when the allocation is unknown. */
float cui_core_definite_column_inner_width(cui_context *);
/* Upper bound from the open layout, including padding on intrinsic ancestors.
 * Sibling allocations in a Row are outside this bound. Zero means unknown. */
float cui_core_inherited_width_limit(cui_context *);
#endif
