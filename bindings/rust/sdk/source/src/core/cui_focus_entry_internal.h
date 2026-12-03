/* SPDX-License-Identifier: MIT */
#ifndef CUI_FOCUS_ENTRY_INTERNAL_H
#define CUI_FOCUS_ENTRY_INTERNAL_H
#include "cui/cui.h"

/* Trap keyboard focus while preserving the enclosing pointer policy. */
bool cui_core_begin_trapped_focus_scope(cui_context *, cui_id scope);
/* Query host keyboard trapping from the last successful completed frame. */
bool cui_core_keyboard_trapped(const cui_context *);
/* Is the last published mixed keyboard trap this scope or its descendant? */
bool cui_core_previous_trap_within(const cui_context *, cui_id scope);
/* Check the routed target before the enclosing scope submits for this frame. */
bool cui_core_previous_event_target_in_scope(const cui_context *, size_t event_index, cui_id scope);
/* Restore an opener when its mixed scope closes before it submits again. */
bool cui_core_restore_after_trap(cui_context *, cui_id scope, cui_id trigger);
/* Select among the current scope's eligible Tab stops submitted at or after
 * first_semantic. Run after submitting the content and before layout. */
bool cui_core_focus_enter(cui_context *, cui_id scope, size_t first_semantic);
/* Apply an exact focus request when publishing this frame's geometry. */
void cui_core_request_submitted_focus(cui_context *, cui_id target);
/* Restore focus to a submitted trigger if focus belonged to the previous
 * subtree and that focus is lost when this frame is published. */
void cui_core_request_subtree_focus_fallback(cui_context *, cui_id subtree, cui_id trigger);
/* Remove current scope semantics without transferring focus. */
bool cui_core_withdraw_focus_scope(cui_context *, cui_id scope);
/* Retire previously routed input before either of the two scopes submits. */
bool cui_core_replace_unsubmitted_scope(cui_context *, cui_id outgoing, cui_id incoming,
                                        cui_id restore_focus);
/* Preserve the live frame and context while a synchronous observer borrows it. */
void cui_core_borrow_frame_for_callback(cui_context *, bool borrowed);
/* Retain Escape for the next input pass only when the open, nonmodal scope's
 * own semantic has focus. A disabled policy passes Escape to the ancestor. */
void cui_core_focus_scope_own_escape_when_focused(cui_context *, cui_id scope, bool enabled);
/* Align a held legacy Space with locally ordered keyboard focus. A zero
 * replacement disarms it. Pointer and key-release-policy state stay separate. */
void cui_core_retarget_space_capture(cui_context *, cui_id target, cui_id replacement);
#endif
