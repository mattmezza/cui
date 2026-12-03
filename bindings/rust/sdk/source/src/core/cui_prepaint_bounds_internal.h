/* SPDX-License-Identifier: MIT */
#ifndef CUI_PREPAINT_BOUNDS_INTERNAL_H
#define CUI_PREPAINT_BOUNDS_INTERNAL_H
#include "cui/cui.h"

/* Register an internal painter whose visible output is only known after layout.
 * These painters share the command capacity left by fixed reservations. The
 * payload follows the usual frame-copy rules. Capacity errors discard the frame. */
bool cui_core_set_prepaint_shared(cui_context *, cui_prepaint_fn, const void *, size_t);

/* Current, unclipped named box bounds within the paint owner's layer. */
bool cui_core_prepaint_bounds(cui_prepaint_writer *, cui_id, cui_rect *);
/* Read-only layout observation across layers for positioned portals. */
bool cui_core_prepaint_layout_bounds(cui_prepaint_writer *, cui_id, cui_rect *);
/* Reuse immutable text captured in the frame arena. Text color spans are
 * unsupported here. The public writer still copies application text. */
bool cui_core_prepaint_frame_text(cui_prepaint_writer *, const cui_draw_command *);
/* Publish a textbox's current scroll range after resolving its viewport. */
void cui_core_prepaint_text_scroll(cui_prepaint_writer *, cui_id, cui_size offset,
                                   cui_size maximum);
/* Frame producers write all row starts immediately when storage is available.
 * The committed bytes must match the public value already submitted by owner. */
enum { CUI_FOCUSED_TEXT_MAX_LINES = 256 };
size_t *cui_core_text_input_line_buffer(cui_context *, cui_id owner, cui_str, size_t count);
#endif
