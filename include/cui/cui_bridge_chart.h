/* SPDX-License-Identifier: MIT */
#ifndef CUI_BRIDGE_CHART_H
#define CUI_BRIDGE_CHART_H
#include "cui_bridge.h"
#include "cui_chart.h"
#ifdef __cplusplus
extern "C" {
#endif

enum {
    CUI_BRIDGE_CHART_AXES_HIDE_GRID_V1 = 1u << 0,
    CUI_BRIDGE_CHART_AXES_HIDE_AXES_V1 = 1u << 1,
    CUI_BRIDGE_CHART_AXES_HIDE_CATEGORY_V1 = 1u << 2,
    CUI_BRIDGE_CHART_AXES_SHOW_VALUE_V1 = 1u << 3,
    CUI_BRIDGE_CHART_AXES_VALUE_INSIDE_V1 = 1u << 4,
    CUI_BRIDGE_CHART_AXES_SOLID_GRID_V1 = 1u << 5,
    CUI_BRIDGE_CHART_AXES_EXPLICIT_CATEGORY_COUNT_V1 = 1u << 6,
    CUI_BRIDGE_CHART_AXES_AUTO_CATEGORY_V1 = 1u << 7,
    CUI_BRIDGE_CHART_AXES_AUTO_VALUE_V1 = 1u << 8,
    CUI_BRIDGE_CHART_AXES_BAR_VALUES_V1 = 1u << 9,
    CUI_BRIDGE_CHART_AXES_TICK_LIMIT_V1 = 64
};

typedef struct {
    uint32_t struct_size, schema_version, flags;
    uint32_t category_count;   /* Explicit mode: zero shows no category labels. */
    uint32_t category_stride;  /* With no explicit count, zero means every label. */
    uint32_t value_tick_count; /* Zero uses the family default. */
    uint32_t grid_columns;     /* Zero leaves vertical grid guides off. */
} cui_bridge_chart_axes_v1;

/* Copy axis presentation for a versioned Chart model on the owner thread
 * between steps. Set struct_size to sizeof and schema_version to 1. NULL
 * resets presentation. A configuration survives model replacement and is
 * dormant while using a legacy scalar model. Set it after installing a
 * versioned model. Invalid arguments leave the previous presentation intact.
 *
 * Line, Area, Bar and Candlestick use category, grid and tick settings.
 * Line, Area and Bar offer value labels inside or outside the plot.
 * AUTO_VALUE fits shown value-axis captions independently of tick count.
 * BAR_VALUES shows values beside Bar tips, independently of the axes.
 * The category count, stride and automatic fitting are mutually exclusive.
 * Hiding the category or both axes releases the corresponding plot gutter. The setting changes
 * presentation only. It neither changes datum indices nor emits events. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_chart_set_axes_v1(cui_bridge_app *, cui_bridge_node,
                                                              const cui_bridge_chart_axes_v1 *);

typedef struct {
    uint32_t struct_size, schema_version, hidden_series;
    bool hide_text_legend;
} cui_bridge_chart_series_visibility_v1;

/* Owner thread, between steps. Requires a nonempty versioned Line, Area or
 * Radar model. Set struct_size to sizeof and schema_version to 1. Bit zero
 * hides the primary series; subsequent bits hide extras in model order.
 * Unknown slots are rejected. A NULL descriptor or model replacement
 * restores the default. All series hidden presents an empty Chart without
 * an activation target.
 *
 * Changes only presentation. Auto scales and hover use visible series.
 * Datum activation keeps the original model label, index and primary value.
 * Compose the legend with ordinary controls and apply their events here.
 * Emits no new records. Errors preserve the previous setting. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_chart_set_series_visibility_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_chart_series_visibility_v1 *);

typedef struct {
    uint32_t struct_size, schema_version;
    cui_chart_tooltip_build_fn build;
    void *user;
    const cui_chart_tooltip_style *style;
} cui_bridge_chart_tooltip_v1;

/* Configure a Chart's pointer tooltip on the app owner thread between steps.
 * Set struct_size to sizeof the descriptor and schema_version to 1. Style is
 * copied. NULL or an empty descriptor clears the configuration. Style alone
 * uses stock content and requires NULL user. Errors preserve the previous
 * configuration.
 *
 * Applies to a versioned Chart model. A legacy scalar model leaves the
 * registration dormant. The callback and user remain borrowed until
 * replacement, clearing, node removal or app destruction.
 *
 * The callback runs during current-frame paint when the tooltip is visible.
 * Its info and builder are callback-local. Use the copying helpers below.
 * Do not call app operations or compose CUI from the callback. Destroying
 * this app during the callback has no effect. False or a failed builder
 * operation fails the step. This callback emits no interaction record. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_chart_set_tooltip_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_chart_tooltip_v1 *);

/* The same copying operations as the immediate Chart builder, exported by the
 * bridge library. Limits are 32 rows, 4096 bytes total and 1024 per string. */
CUI_BRIDGE_API bool cui_bridge_chart_tooltip_set_title_v1(cui_chart_tooltip_builder *, cui_str);
CUI_BRIDGE_API bool cui_bridge_chart_tooltip_add_row_v1(cui_chart_tooltip_builder *,
                                                        const cui_chart_tooltip_row *);

#ifdef __cplusplus
}
#endif
#endif
