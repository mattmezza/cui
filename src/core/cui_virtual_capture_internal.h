/* SPDX-License-Identifier: MIT */
#ifndef CUI_VIRTUAL_CAPTURE_INTERNAL_H
#define CUI_VIRTUAL_CAPTURE_INTERNAL_H
#include "cui/cui.h"

/* Renew the original row capture while its owning viewport remains submitted. */
bool cui_core_keep_virtual_capture(cui_context *, cui_id row, cui_id viewport,
                                   const cui_pointer_activation_sample *, cui_cursor);
bool cui_core_virtual_capture_position(cui_context *, cui_id row, float *x, float *y);
bool cui_core_has_pointer_capture(const cui_context *, cui_id);
/* Coordinates of the same contact that owns this live pointer capture. */
bool cui_core_capture_position(cui_context *, cui_id, float *x, float *y);
bool cui_core_captured_pointer(cui_context *, cui_id row, const cui_pointer_activation_sample *,
                               float *x, float *y);
bool cui_core_pointer_over(cui_context *, cui_id, float x, float y, cui_rect *clip);
cui_id cui_core_previous_child_at(cui_context *, cui_id owner, cui_role, float x, float y);
bool cui_core_completed_hit(cui_context *, cui_id, cui_role);
size_t cui_core_dispatch_capacity(void);
#endif
