/* SPDX-License-Identifier: MIT */
#ifndef CUI_SCROLL_REVEAL_INTERNAL_H
#define CUI_SCROLL_REVEAL_INTERNAL_H
#include "cui/cui.h"

/* Call before rendering the pane, then mark its open clipping viewport. */
void cui_core_apply_scroll_reveal(cui_context *, cui_id owner, float *x, float *y);
/* Retire requests and staged moves from the previous open surface. */
void cui_core_discard_scope_scroll_reveals(cui_context *, cui_id scope);
/* A vertically scrolling clip can share X offsets for wheel routing while
 * a separate inner clip owns horizontal reveal. */
void cui_core_mark_scroll_reveal_viewport(cui_context *, cui_id owner, bool vertical_only);

#endif
