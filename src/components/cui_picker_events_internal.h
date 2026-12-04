/* SPDX-License-Identifier: MIT */
#ifndef CUI_PICKER_EVENTS_INTERNAL_H
#define CUI_PICKER_EVENTS_INTERNAL_H
#include "cui/cui_picker_events.h"

bool cui_picker_date_entry_height(cui_context *, cui_id, const cui_theme *, cui_date_selection,
                                  bool range, cui_date_entry_options, bool submitted, float *);
#endif
