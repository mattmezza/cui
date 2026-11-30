/* SPDX-License-Identifier: MIT */
#ifndef CUI_FOCUS_ENTRY_INTERNAL_H
#define CUI_FOCUS_ENTRY_INTERNAL_H
#include "cui/cui.h"

/* Select among the current scope's eligible Tab stops submitted at or after
 * first_semantic. Run after submitting the content and before layout. */
bool cui_core_focus_enter(cui_context *, cui_id scope, size_t first_semantic);
/* Remove current scope semantics without transferring focus. */
bool cui_core_withdraw_focus_scope(cui_context *, cui_id scope);
/* Align a held legacy Space with locally ordered keyboard focus. A zero
 * replacement disarms it. Pointer and key-release-policy state stay separate. */
void cui_core_retarget_space_capture(cui_context *, cui_id target, cui_id replacement);
#endif
