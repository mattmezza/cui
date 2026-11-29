/* SPDX-License-Identifier: MIT */
#ifndef CUI_OVERLAY_INTERNAL_H
#define CUI_OVERLAY_INTERNAL_H
#include "cui/cui_overlay.h"
/* Same dismissal reducer, with the winning input index when it closes. */
bool cui_overlay_update_event(cui_context *, cui_overlay *, size_t *closed_index);
#endif
