/* SPDX-License-Identifier: MIT */
#ifndef CUI_TEXT_INPUT_INTERNAL_H
#define CUI_TEXT_INPUT_INTERNAL_H
#include "cui/cui.h"

/* The open paint box anchors the focused single-line editor. The paint
 * session is context-owned and stays valid through the finalized frame. */
void cui_core_track_focused_input_visual(cui_context *, cui_id owner, cui_str visible,
                                         const cui_text_geometry *);
/* Read on the context thread after end_frame. The session expires at the
 * next frame, value capacity change or context destruction. */
bool cui_core_focused_input_visual(cui_context *, cui_rect *band, const cui_text_geometry **);
#endif
