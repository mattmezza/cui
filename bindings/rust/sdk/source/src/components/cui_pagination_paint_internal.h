/* SPDX-License-Identifier: MIT */
#ifndef CUI_PAGINATION_PAINT_INTERNAL_H
#define CUI_PAGINATION_PAINT_INTERNAL_H
#include "cui/cui_numeric.h"

/* Paint an extended pager in a positive, definite width. */
bool cui_pagination_in_width(cui_context *, cui_id, const cui_theme *, size_t *page, size_t total,
                             cui_pagination_options, float width);
#endif
