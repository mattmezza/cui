/* SPDX-License-Identifier: MIT */
#ifndef CUI_LAYOUT_BOUNDS_INTERNAL_H
#define CUI_LAYOUT_BOUNDS_INTERNAL_H
#include "cui/cui.h"

/* Final named box from the latest successful layout only. The box need not
 * have semantics. Missing, inert and layout-only boxes produce no bounds. */
bool cui_core_completed_box_bounds(cui_context *, cui_id, cui_rect *);
/* A named, paint-capable box in the current submission. This is not visibility. */
bool cui_core_has_paint_box(const cui_context *, cui_id);
/* The height declared by a fixed direct child during the current submission.
 * Valid before layout, for a child whose height does not need deferred reflow. */
bool cui_core_submitted_child_fixed_height(const cui_context *, cui_id, float *);
/* Opt the current box's descendants into geometry-based omission.
 * Local mode requires a clip and stops here to preserve ancestor scroll reveal.
 * Ancestor mode includes enclosing clips even if this box has no clip. */
void cui_core_clip_semantic_descendants(cui_context *, cui_id, bool ancestor_clips);
/* A live, enabled, clipped pointer region in the preceding input snapshot. */
bool cui_core_previous_pointer_region(const cui_context *, cui_id);
/* Positive inner height of the current fixed-height Row, or zero. */
float cui_core_fixed_row_inner_height(cui_context *);
#endif
