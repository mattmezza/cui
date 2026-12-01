/* SPDX-License-Identifier: MIT */
#ifndef CUI_OVERLAY_INTERNAL_H
#define CUI_OVERLAY_INTERNAL_H
#include "cui/cui_overlay.h"
/* Report the winning input index. An inline popup leaves the trigger to its
 * own toggle, admits an optional paired control, and preserves outside focus. */
bool cui_overlay_update_event(cui_context *, cui_overlay *, size_t *closed_index, bool inline_popup,
                              cui_id inline_control);
#endif
