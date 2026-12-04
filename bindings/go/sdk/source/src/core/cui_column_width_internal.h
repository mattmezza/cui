/* SPDX-License-Identifier: MIT */
#ifndef CUI_COLUMN_WIDTH_INTERNAL_H
#define CUI_COLUMN_WIDTH_INTERNAL_H
#include "cui/cui.h"

/* Inner width of the open, unclipped column when its width can be resolved
 * before all children are submitted. Zero when the allocation is unknown. */
float cui_core_definite_column_inner_width(cui_context *);
/* Returns true and writes the width for a definite allocation, including zero. */
bool cui_core_query_column_inner_width(cui_context *, float *width);
/* Cap the open in-flow percentage box's width during horizontal allocation. */
void cui_core_cap_percent_width(cui_context *, float cap);
/* Cap the open in-flow percentage box during vertical allocation. */
void cui_core_cap_percent_height(cui_context *, float cap);
/* Upper bound from the open layout, including padding on intrinsic ancestors.
 * Sibling allocations in a Row are outside this bound. Zero means unknown. */
float cui_core_inherited_width_limit(cui_context *);
/* Minimum on an open grow-height box. The parent may give it more space. */
void cui_core_set_grow_min_height(cui_context *, float height);
/* Internal measurement for the open named in-flow fixed-height box. Copies
 * the payload into the frame arena. The callback runs during layout and may
 * query text metrics but must not issue UI mutations. The submitted fixed
 * height is a positive lower bound for the measured height. */
typedef float (*cui_width_height_fn)(cui_context *, float width, const void *payload);
/* Copy data for sharing between a private layout hook and a paint hook. */
void *cui_core_copy_layout_payload(cui_context *, const void *, size_t, const void *, size_t);
bool cui_core_measure_box_height(cui_context *, cui_width_height_fn, const void *, size_t);
/* Resolve an already-submitted scrollbar overlay from a width/height measure.
 * Track and thumb are floating children of the viewport and track respectively.
 * Rectangles are relative to those parents. A zero-length track is omitted from
 * the completed hit map and semantics. No input is processed during layout. */
bool cui_core_project_scrollbar(cui_context *, cui_id track_id, cui_id thumb_id, cui_rect track,
                                cui_rect thumb, float scroll, float maximum, bool disabled,
                                bool vertical);
#endif
