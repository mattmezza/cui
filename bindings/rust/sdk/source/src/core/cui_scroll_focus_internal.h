/* SPDX-License-Identifier: MIT */
#ifndef CUI_SCROLL_FOCUS_INTERNAL_H
#define CUI_SCROLL_FOCUS_INTERNAL_H
#include "cui/cui.h"

/* Use the last completed semantic layout. Returns untrimmed bounds when
 * visible focus newly enters a live layout descendant of this viewport. */
bool cui_core_new_focus_bounds(const cui_context *, cui_id viewport, cui_rect *);
/* Composed bodies opt in without changing the public layout reducer. */
bool cui_core_layout_scroll_body_v2(cui_context *, const cui_scroll_body_layout_v2 *,
                                    float *outer_y, float *body_y, bool reveal_focus);
#endif
