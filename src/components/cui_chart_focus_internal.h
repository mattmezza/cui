/* SPDX-License-Identifier: MIT */
#ifndef CUI_CHART_FOCUS_INTERNAL_H
#define CUI_CHART_FOCUS_INTERNAL_H
#include "../base/cui_chart_geometry_internal.h"

typedef struct {
    cui_str text;
    cui_color outline;
    bool visible;
} cui_chart_focus_readout;

bool cui_chart_tooltip_style_valid_internal(const cui_chart_tooltip_style *);

enum { CUI_CHART_TOOLTIP_MAX_ROWS_INTERNAL = 32 };
struct cui_chart_tooltip_builder {
    bool failed, has_title;
    cui_str title;
    cui_chart_tooltip_row rows[CUI_CHART_TOOLTIP_MAX_ROWS_INTERNAL];
    size_t count, used;
    char bytes[4096];
};

/* Paint a compact typed tooltip inside the visible data rectangle. */
bool cui_chart_tooltip_emit_clamped_internal(cui_prepaint_writer *,
                                             const cui_chart_tooltip_builder *,
                                             const cui_chart_tooltip_style *, cui_rect clip,
                                             float x, float y);

/* Current-frame presenter. readout and its text remain borrowed through
 * end-frame paint, so the owner can update them after input admission.
 * tooltip_failed, if supplied, is set on a tooltip prepaint failure. */
bool cui_chart_with_focus_internal(cui_context *, cui_id, cui_chart_state *,
                                   const cui_chart_options *, cui_str, uint32_t axis_fit_flags,
                                   const cui_chart_focus_readout *, bool *tooltip_failed,
                                   cui_chart_plot_insets *out_insets);
#endif
