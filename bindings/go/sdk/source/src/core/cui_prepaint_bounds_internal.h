/* SPDX-License-Identifier: MIT */
#ifndef CUI_PREPAINT_BOUNDS_INTERNAL_H
#define CUI_PREPAINT_BOUNDS_INTERNAL_H
#include "cui/cui.h"

/* Current, unclipped named box bounds within the paint owner's layer. */
bool cui_core_prepaint_bounds(cui_prepaint_writer *, cui_id, cui_rect *);
/* Read-only layout observation across layers for positioned portals. */
bool cui_core_prepaint_layout_bounds(cui_prepaint_writer *, cui_id, cui_rect *);
/* Reuse immutable text captured in the frame arena. Text color spans are
 * unsupported here. The public writer still copies application text. */
bool cui_core_prepaint_frame_text(cui_prepaint_writer *, const cui_draw_command *);
/* Publish a textbox's current scroll range after resolving its viewport. */
void cui_core_prepaint_text_scroll(cui_prepaint_writer *, cui_id, float offset, float maximum);
#endif
