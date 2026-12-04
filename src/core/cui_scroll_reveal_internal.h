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
/* Current-frame, explicit target for a standalone vertical clamp. */
bool cui_core_layout_scroll_clamp_reveal(cui_context *, const cui_scroll_clamp_v1 *, float *,
                                         cui_id target, cui_id semantic_owner);

/* Fit a zero-height viewport and its scrollbar after a wrapped header in a
 * definite column. Offset and range destinations must remain writable through
 * end_frame. Results publish only after successful layout. */
bool cui_core_project_fitted_scroll_y(cui_context *, cui_id panel, cui_id header, cui_id owner,
                                      cui_id viewport, cui_id content, cui_id bar, cui_id thumb,
                                      float thickness, float min_thumb, cui_color active_thumb,
                                      cui_color inactive_thumb, bool disabled, bool show_bar,
                                      bool align_end, float requested_offset, float *offset,
                                      float *maximum);

#endif
