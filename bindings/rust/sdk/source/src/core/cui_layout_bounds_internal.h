/* SPDX-License-Identifier: MIT */
#ifndef CUI_LAYOUT_BOUNDS_INTERNAL_H
#define CUI_LAYOUT_BOUNDS_INTERNAL_H
#include "cui/cui.h"

/* Final named box from the latest successful layout only. The box need not
 * have semantics. Missing, inert and layout-only boxes produce no bounds. */
bool cui_core_completed_box_bounds(cui_context *, cui_id, cui_rect *);
/* A named, paint-capable box in the current submission. This is not visibility. */
bool cui_core_has_paint_box(const cui_context *, cui_id);
/* Attach both bottom-left corners. Keep the offset supplied at box begin. */
void cui_core_attach_open_box_bottom(cui_context *);
/* Height declared by a fixed box already submitted under the current box.
 * Call before layout, for a descendant whose height is already resolved. */
bool cui_core_submitted_descendant_fixed_height(const cui_context *, cui_id, float *);
/* Opt the current box's descendants into geometry-based omission.
 * Local mode requires a clip and stops here to preserve ancestor scroll reveal.
 * Ancestor mode includes enclosing clips even if this box has no clip. */
void cui_core_clip_semantic_descendants(cui_context *, cui_id, bool ancestor_clips);
/* Omit the submitted box range, including its detached paint roots, when
 * the named owner shrinks below one logical pixel in the current layout.
 * The first index is captured before beginning the owner and the end
 * follows its last descendant. Submission and input reduction are unchanged. */
bool cui_core_omit_collapsed_height(cui_context *, cui_id owner, size_t first_box);
typedef struct {
    float height, minimum;
} cui_core_vertical_slot;
typedef void (*cui_core_vertical_measure)(float, const void *, cui_core_vertical_slot *, size_t);
/* Resolve direct children with fixed or zero-percent heights in a gapless,
 * unpadded Column once its height is allocated. A zero-percent child stays
 * out of the Column's intrinsic demand. Copies inputs and divider IDs.
 * Measurement is pure and fills the final height. A divider after slot i
 * uses ID i, with count - 1 IDs. Each pane may grow up to the full height. */
bool cui_core_fit_vertical_children(cui_context *, cui_id, cui_core_vertical_measure, const void *,
                                    size_t, const cui_id *, size_t);
/* A live, enabled, clipped pointer region in the preceding input snapshot. */
bool cui_core_previous_pointer_region(const cui_context *, cui_id);
/* Positive inner height of the current fixed-height Row, or zero. */
float cui_core_fixed_row_inner_height(cui_context *);
#endif
