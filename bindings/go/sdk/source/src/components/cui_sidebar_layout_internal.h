/* SPDX-License-Identifier: MIT */
#ifndef CUI_SIDEBAR_LAYOUT_INTERNAL_H
#define CUI_SIDEBAR_LAYOUT_INTERNAL_H
#include "cui/cui_sidebar.h"

/* Let the enclosing Column assign the rail height after input. Mount enough
 * rows for any height up to the bound, while reducing against the old body. */
bool cui_sidebar_fit_height_internal(cui_context *, cui_id, const cui_theme *, cui_sidebar_state *,
                                     const cui_sidebar_entry *, size_t, cui_sidebar_options,
                                     float height_limit);
#endif
