/* SPDX-License-Identifier: MIT */
#ifndef CUI_LAYOUT_BOUNDS_INTERNAL_H
#define CUI_LAYOUT_BOUNDS_INTERNAL_H
#include "cui/cui.h"

/* Final named box from the latest successful layout only. The box need not
 * have semantics. Missing, inert and layout-only boxes produce no bounds. */
bool cui_core_completed_box_bounds(cui_context *, cui_id, cui_rect *);
/* Opt the current clipped box's descendants into geometry-based omission.
 * Stops at this box's clip so ancestor scroll reveal keeps its normal policy. */
void cui_core_clip_semantic_descendants(cui_context *, cui_id);
/* A live, enabled, clipped pointer region in the preceding input snapshot. */
bool cui_core_previous_pointer_region(const cui_context *, cui_id);
#endif
