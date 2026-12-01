/* SPDX-License-Identifier: MIT */
#ifndef CUI_EDIT_CARET_INTERNAL_H
#define CUI_EDIT_CARET_INTERNAL_H
#include "cui/cui.h"

typedef struct {
    uint64_t revision;
    size_t cursor, anchor;
    unsigned affinity;
    bool changed, composing;
} cui_edit_caret_activity;

/* Mark the currently open rectangle as an insertion caret. Its bounds remain
 * available for the IME even in the hidden phase. */
void cui_core_mark_edit_caret(cui_context *, cui_id, cui_edit_caret_activity, double *);

/* Publish resolved geometry from the viewport that marked the caret. A
 * read-only viewport can publish its anchor without scheduling caret paint. */
bool cui_core_prepaint_edit_caret(cui_prepaint_writer *, cui_id, cui_rect);

/* Hosts can suspend caret paint while window input is inactive without clearing
 * the selected field or its IME geometry. Resuming starts a new visible phase. */
void cui_core_set_edit_caret_suspended(cui_context *, bool);

#endif
