/* SPDX-License-Identifier: MIT */
#ifndef CUI_CHART_FOCUS_INTERNAL_H
#define CUI_CHART_FOCUS_INTERNAL_H
#include "cui/cui_chart.h"

typedef struct {
    cui_str text;
    cui_color outline;
    bool visible;
} cui_chart_focus_readout;

bool cui_chart_tooltip_style_valid_internal(const cui_chart_tooltip_style *);

/* Current-frame presenter. readout and its text remain borrowed through
 * end-frame paint, so the owner can update them after input admission.
 * tooltip_failed, if supplied, is set on a tooltip prepaint failure. */
bool cui_chart_with_focus_internal(cui_context *, cui_id, cui_chart_state *,
                                   const cui_chart_options *, cui_str,
                                   const cui_chart_focus_readout *, bool *tooltip_failed);
#endif
