/* SPDX-License-Identifier: MIT */
#ifndef CUI_LAYOUT_BOUNDS_INTERNAL_H
#define CUI_LAYOUT_BOUNDS_INTERNAL_H
#include "cui/cui.h"

/* Final named box from the latest successful layout only. The box need not
 * have semantics. Missing, inert and layout-only boxes produce no bounds. */
bool cui_core_completed_box_bounds(cui_context *, cui_id, cui_rect *);
/* A named, paint-capable box in the current submission. This is not visibility. */
bool cui_core_has_paint_box(const cui_context *, cui_id);
/* Opt the current clipped box's descendants into geometry-based omission.
 * The local mode stops at this box to preserve ancestor scroll reveal.
 * Include ancestor clips for controls owned by an already virtualized pane. */
void cui_core_clip_semantic_descendants(cui_context *, cui_id, bool ancestor_clips);
/* A live, enabled, clipped pointer region in the preceding input snapshot. */
bool cui_core_previous_pointer_region(const cui_context *, cui_id);
#endif
