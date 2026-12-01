/* SPDX-License-Identifier: MIT */
#ifndef CUI_FOCUS_ENTRY_INTERNAL_H
#define CUI_FOCUS_ENTRY_INTERNAL_H
#include "cui/cui.h"

/* Trap keyboard focus while preserving the enclosing pointer policy. */
bool cui_core_begin_trapped_focus_scope(cui_context *, cui_id scope);
/* Select among the current scope's eligible Tab stops submitted at or after
 * first_semantic. Run after submitting the content and before layout. */
bool cui_core_focus_enter(cui_context *, cui_id scope, size_t first_semantic);
/* Remove current scope semantics without transferring focus. */
bool cui_core_withdraw_focus_scope(cui_context *, cui_id scope);
/* Retain Escape for the next input pass only when the open, nonmodal scope's
 * own semantic has focus. A disabled policy passes Escape to the ancestor. */
void cui_core_focus_scope_own_escape_when_focused(cui_context *, cui_id scope, bool enabled);
/* Align a held legacy Space with locally ordered keyboard focus. A zero
 * replacement disarms it. Pointer and key-release-policy state stay separate. */
void cui_core_retarget_space_capture(cui_context *, cui_id target, cui_id replacement);
#endif
