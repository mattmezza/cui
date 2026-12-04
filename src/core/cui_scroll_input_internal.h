/* SPDX-License-Identifier: MIT */
#ifndef CUI_SCROLL_INPUT_INTERNAL_H
#define CUI_SCROLL_INPUT_INTERNAL_H
#include "cui/cui.h"

/* Admit one reducer attempt per routed target. Ancestor deferral admits a
 * fresh attempt without changing the event's payload or consumption. */
bool cui_core_begin_scroll_reduction(cui_context *, size_t index, cui_id target);
#endif
