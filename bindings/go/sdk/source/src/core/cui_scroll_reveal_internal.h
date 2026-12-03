/* SPDX-License-Identifier: MIT */
#ifndef CUI_SCROLL_REVEAL_INTERNAL_H
#define CUI_SCROLL_REVEAL_INTERNAL_H
#include "cui/cui.h"

/* Call before rendering the pane, then mark its open clipping viewport. */
void cui_core_apply_scroll_reveal(cui_context *, cui_id owner, float *x, float *y);
void cui_core_mark_scroll_reveal_viewport(cui_context *, cui_id owner);

#endif
