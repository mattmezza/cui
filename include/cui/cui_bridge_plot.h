/* SPDX-License-Identifier: MIT */
#ifndef CUI_BRIDGE_PLOT_H
#define CUI_BRIDGE_PLOT_H
#include "cui_bridge.h"
#include "cui_plot.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    cui_plot_scale_kind kind;
    double minimum, maximum;
    bool reversed;
} cui_bridge_plot_axis_v1;

typedef struct {
    uint32_t struct_size, schema_version;
    cui_bridge_plot_axis_v1 x, y;
    cui_plot_viewport_options navigation;
    cui_plot_touch_policy touch_policy;
} cui_bridge_plot_viewport_v1;

typedef struct {
    cui_plot_scale x, y;
} cui_bridge_plot_scales_v1;

/* Owner thread, between steps. Supply sizeof the descriptor and version 1.
 * Copies domains, limits and gesture policy. Limits normalize the starting
 * domains, also used by reset. NULL restores legacy pixel coordinates.
 * With a viewport, set_points copies data values and get_point reads those
 * unprojected values. Updating points preserves the viewport. Reversed Y
 * maps its minimum to the bottom. Out-of-domain points are clipped away.
 * Errors preserve the configuration. These operations produce no queue records. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_plot_configure_viewport_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_plot_viewport_v1 *);

/* Current domains and local pixel ranges for the configured extent. The
 * result is copied by value and reading it has no interaction side effects. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_plot_get_scales_v1(cui_bridge_app *, cui_bridge_node,
                                                               cui_bridge_plot_scales_v1 *);

/* Apply an app action through the configured pan/zoom and axis limit policy.
 * dx/dy are logical pixels. Factor >1 zooms in. Anchor is a local fraction
 * from top left in [0,1] on each axis. Reset restores the configured domains. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_plot_transform_viewport_v1(cui_bridge_app *,
                                                                       cui_bridge_node, double dx,
                                                                       double dy, double factor,
                                                                       cui_plot_point anchor);
CUI_BRIDGE_API cui_bridge_status cui_bridge_plot_reset_viewport_v1(cui_bridge_app *,
                                                                   cui_bridge_node);

/* Opt into point ACTIVATE records for a configured viewport. A positive
 * radius up to 32 logical pixels enables capture. Zero disables it. The
 * last successfully presented data and scale define the nearest visible
 * point at each endpoint. Pick only when both endpoints match. Exact ties
 * favor the last painted point. Poll after step with
 * CUI_BRIDGE_COLLECTION_PLOT_ACTIVATION_V2 and at least one byte of text space.
 * Does not consume the event or change selection. No callback is retained. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_plot_capture_activation_v1(cui_bridge_app *,
                                                                       cui_bridge_node,
                                                                       float radius);

#ifdef __cplusplus
}
#endif
#endif
