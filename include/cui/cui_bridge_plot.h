/* SPDX-License-Identifier: MIT */
#ifndef CUI_BRIDGE_PLOT_H
#define CUI_BRIDGE_PLOT_H
#include "cui.h"
#include "cui_bridge_chart.h"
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

enum {
    CUI_BRIDGE_PLOT_AXIS_LINE_V1 = 1u << 0,
    CUI_BRIDGE_PLOT_AXIS_LABELS_V1 = 1u << 1,
    CUI_BRIDGE_PLOT_AXIS_GRID_V1 = 1u << 2
};
typedef struct {
    uint32_t struct_size, schema_version;
    uint32_t x_flags, y_flags;
    uint32_t x_ticks, y_ticks;            /* 0 selects automatic density, or 2..16 */
    float x_gutter, y_gutter;             /* 0 selects 24px and 48px */
    float label_size;                     /* 0 uses scoped size or 12px */
    bool x_at_top, y_at_right, custom_colors;
    cui_color line, label, grid;
} cui_bridge_plot_axes_v1;

enum {
    CUI_BRIDGE_PLOT_X_AXIS_V1 = 0,
    CUI_BRIDGE_PLOT_Y_AXIS_V1 = 1,
    CUI_BRIDGE_PLOT_MAX_AXIS_TICKS_V1 = 64,
    CUI_BRIDGE_PLOT_MAX_AXIS_LABEL_BYTES_V1 = 128
};
typedef struct {
    double value;
    const char *label_utf8; /* NULL formats the value. Empty text hides the label. */
} cui_bridge_plot_axis_tick_v1;

/* Owner thread, between steps. Supply sizeof the descriptor and version 1.
 * Copies domains, limits and gesture policy. Limits normalize the starting
 * domains, also used by reset. NULL restores legacy pixel coordinates.
 * With a viewport, set_points copies data values and get_point reads those
 * unprojected values. Updating points preserves the viewport. Reversed Y
 * maps its minimum to the bottom. Out-of-domain points are clipped away.
 * Errors preserve the configuration. These operations produce no queue records. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_plot_configure_viewport_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_plot_viewport_v1 *);

/* Requires a configured viewport. Copies the version-1 descriptor.
 * NULL clears axes. Only labels reserve a gutter (at most half of the full
 * cross extent). Use x_flags/y_flags to opt into line, labels and grid.
 * Labels inherit box typography. custom_colors overrides scoped or theme
 * label color and theme line/grid colors. The visual size and ordinary node
 * bounds include the gutters. Invalid settings leave
 * the active axes intact. Produces no queue records. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_plot_configure_axes_v1(cui_bridge_app *,
                                                                   cui_bridge_node,
                                                                   const cui_bridge_plot_axes_v1 *);

/* Copies explicit data-space ticks and single-line UTF-8 labels for X or Y.
 * Requires a configured viewport. Values must be finite and strictly
 * ascending, including on reversed axes. Labels and grid lines use the
 * current projection and skip values outside the domain. Axis flags still
 * control paint. Count zero restores automatic ticks for this axis.
 * Errors preserve the old list. Viewport edits retain the list, and clearing
 * the viewport frees it. While categories are active, their ticks take
 * precedence. No events are produced. */
CUI_BRIDGE_API cui_bridge_status
cui_bridge_plot_set_axis_ticks_v1(cui_bridge_app *, cui_bridge_node, uint32_t axis,
                                  const cui_bridge_plot_axis_tick_v1 *, uint32_t count);

typedef enum {
    CUI_BRIDGE_PLOT_CATEGORY_BAND_V1 = 1,
    CUI_BRIDGE_PLOT_CATEGORY_POINT_V1 = 2
} cui_bridge_plot_category_kind_v1;

typedef struct {
    uint32_t struct_size, schema_version;
    cui_bridge_plot_category_kind_v1 kind;
    uint32_t count;                 /* 1..CUI_BRIDGE_PLOT_MAX_AXIS_TICKS_V1 */
    const char *const *labels_utf8; /* NULL entries use the index. Empty strings hide labels. */
    double padding_inner, padding_outer; /* Base Band units. Both zero for Point. */
} cui_bridge_plot_categories_v1;

/* Configures one linear axis of a retained viewport between owner steps.
 * Copies the labels. Points use zero-based whole-number indices on this
 * axis. Draws only points with a matching category. Getters and activation
 * keep their original coordinates. Category ticks take precedence over
 * numeric ticks and use the same positions as the points.
 *
 * Band uses centers, with an initial domain of [-.5, count-.5]. Point uses
 * endpoints, with [0, count-1] or [-.5, .5] for one category. Viewport limits
 * and pan/zoom operate in those units. NULL restores the prior numeric
 * domains and ticks. A new V1 viewport clears both category axes. Errors
 * leave the active configuration intact. Produces no queue records. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_plot_set_axis_categories_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t axis, const cui_bridge_plot_categories_v1 *);

typedef struct {
    uint32_t struct_size, schema_version;
    double baseline;
    float thickness;     /* 0 follows a Band or uses 12 logical pixels otherwise. */
    float corner_radius; /* Logical pixels. */
    cui_color fill;      /* Alpha zero selects the theme's chart color. */
    bool horizontal;
} cui_bridge_plot_bars_v1;

/* Copy bar presentation for the existing point list and viewport between
 * steps. Supply sizeof the descriptor and version 1. Non-NULL replaces a
 * connected style. NULL clears bars if active.
 * Vertical bars use X as the cross axis and Y as the value; horizontal bars
 * reverse these roles. The value axis must be numeric, with a positive
 * baseline on a log10 scale. The cross axis can use Band or Point categories.
 * A viewport replacement preserves the style and rejects an incompatible
 * value scale. Clearing the viewport also removes its bar presentation.
 * Positive pointer activation or hover radii enable their respective paths.
 * Bars use the visible rectangle for hit testing, with later marks winning
 * overlap. The original source index and unprojected values stay in the
 * existing notification. Settings produce no events; errors are atomic. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_plot_set_bars_v1(cui_bridge_app *, cui_bridge_node,
                                                             const cui_bridge_plot_bars_v1 *);

typedef struct {
    uint32_t struct_size, schema_version;
    cui_plot_curve curve; /* Linear, Natural or Step After. */
    bool area, show_dots;
    double baseline;        /* Numeric Y for Area. Ignored for Line. */
    float stroke_width;     /* Logical pixels, 0 selects 2; maximum 64. */
    cui_color stroke, fill; /* Alpha zero uses the theme stroke or a quarter-alpha stroke fill. */
} cui_bridge_plot_connected_v1;

/* Copy connected presentation between owner steps. Requires a viewport.
 * Non-NULL replaces bars. NULL clears the connected style if active.
 * Line connects in source order. Area fills to its baseline and requires
 * monotonically increasing or decreasing X (ties allowed) and numeric Y.
 * A log10 Y scale requires a positive Area baseline. Unmappable points
 * split a run. Edges are clipped after projection, including edges between
 * offscreen points. Natural Area uses even-odd fill where the curve folds.
 * Extreme projected paths can exceed the bounded mesh budget and return
 * CUI_BRIDGE_CAPACITY from the step. Valid edits preserve the style.
 * Sources remain pickable by radius even when dots are hidden. The stroke
 * and fill themselves add no input targets. Edits are atomic and silent. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_plot_set_connected_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_plot_connected_v1 *);

#define CUI_BRIDGE_PLOT_MAX_SERIES_V1 8u
#define CUI_BRIDGE_PLOT_MAX_SERIES_POINTS_V1 256u
#define CUI_BRIDGE_PLOT_MAX_SERIES_LABEL_BYTES_V1 63u

typedef struct {
    cui_bridge_plot_point point;
    uint16_t key; /* Nonzero, unique within this series. */
} cui_bridge_plot_series_point_v1;

typedef struct {
    uint32_t struct_size, schema_version;
    uint8_t key; /* Nonzero, unique within the Plot. */
    bool hidden;
    const char *label_utf8; /* Optional single-line label. */
    const cui_bridge_plot_series_point_v1 *points;
    uint32_t count;
    const cui_bridge_plot_bars_v1 *bars;
    const cui_bridge_plot_connected_v1 *connected;
    cui_color dot_fill; /* Alpha zero selects the series theme color. */
} cui_bridge_plot_series_v1;

/* Atomically copy ordered series on a configured viewport between owner steps.
 * Each series can set bars OR connected with its ordinary versioned record.
 * Both NULL selects dots. Mark geometry and input use one viewport. Later
 * series paint above earlier ones and win equal-distance hits. Labels, points
 * and presentation are copied. At most 256 points total, including hidden ones.
 *
 * A nonempty set replaces the single-list data and its mark configuration.
 * The single-list point and mark setters and getter require clearing the set
 * first. A NULL, zero-count set restores empty single-list mode. Compatible
 * viewport edits keep series. Clearing the viewport also frees the set.
 * Use PLOT_SERIES_ACTIVATION for keyed pointer, keyboard and accessibility
 * ACTIVATE records. Owner writes never enqueue events. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_plot_set_series_v1(cui_bridge_app *, cui_bridge_node,
                                                               const cui_bridge_plot_series_v1 *,
                                                               uint32_t count);

/* Show or hide a configured series without replacing its data and domains.
 * visible is 0 or 1. A surviving visible inspection point keeps its key.
 * Prior pointer picks still refer to the last successful presentation. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_plot_set_series_visible_v1(cui_bridge_app *,
                                                                       cui_bridge_node,
                                                                       uint8_t series_key,
                                                                       uint32_t visible);

typedef enum {
    CUI_BRIDGE_PLOT_BARS_OVERLAY_V1,
    CUI_BRIDGE_PLOT_BARS_GROUPED_V1,
    CUI_BRIDGE_PLOT_BARS_STACKED_V1
} cui_bridge_plot_bar_mode_v1;
typedef struct {
    uint32_t struct_size, schema_version;
    cui_bridge_plot_bar_mode_v1 mode;
    float gap_fraction; /* Grouped gap as a fraction of each slot, from 0 to less than 1. */
} cui_bridge_plot_bar_layout_v1;

/* Copy a layout for keyed Bar series. NULL restores Overlay. Grouped divides
 * the ordinary bar thickness into slots in visible series order, along the
 * cross-axis direction. Hidden and empty series take no slots. Missing
 * points leave the series slot empty. Stacked uses signed, ordered sums
 * from a shared baseline. Source values are contributions. A missing cross
 * coordinate contributes zero. Each series can supply it only once.
 *
 * Non-overlay bars of each orientation must share a thickness setting.
 * Stacked bars of that orientation must also share a baseline. Unmappable
 * stacked segments are skipped. The setting is silent and atomic and
 * stays active across compatible series and viewport edits. It applies
 * only to keyed Bar series and never changes the axis domains or source
 * values. Paint, hover, focus and pointer picks share the arranged bodies.
 * Activation retains both source keys and original source coordinates. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_plot_set_bar_layout_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_plot_bar_layout_v1 *);

/* Window-local data rectangle from the latest successful step. The gutters
 * are outside this rectangle. Returns INVALID_STATE before a matching paint
 * or if omitted, and preserves the caller's output on error. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_plot_get_viewport_bounds_v1(cui_bridge_app *,
                                                                        cui_bridge_node,
                                                                        cui_bridge_rect *);

/* Current domains and local pixel ranges for the configured data extent. The
 * result is copied by value. For a category axis, its domain is the continuous
 * pan/zoom window over the categorical geometry. Reading it has no side effects. */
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

/* Opt into a Tab stop and an inspection cursor on a configured viewport.
 * Unmodified arrows, Home and End browse the copied points in source order.
 * For series the order is visible series, then source order within each.
 * Enter, Space and targeted accessibility Activate queue the same copied
 * datum record as pointer capture, with the actual source. Browsing
 * includes offscreen data and does not change the viewport or app selection.
 * Enable with 1 or disable with 0. Independent of the pointer pick radius. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_plot_set_point_navigation_v1(cui_bridge_app *,
                                                                         cui_bridge_node,
                                                                         uint32_t enabled);

/* Show a coordinate badge for a visible mark under the mouse or pen in
 * the current presentation. Requires a configured viewport. Radius is 0
 * (off) or up to 32 logical pixels. Dots use distance and bars use their
 * rectangles. Ties favor the last painted mark.
 * Hover never consumes input, takes focus or creates a queue record. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_plot_set_hover_radius_v1(cui_bridge_app *,
                                                                     cui_bridge_node, float radius);

typedef struct {
    cui_bridge_plot_point point;   /* Unprojected data values. */
    uint32_t point_index;          /* Zero-based index in the current copied point array. */
    cui_pointer_type pointer_type; /* Mouse or pen. */
    cui_plot_point position;       /* Dot center or visible bar tip, in window-local pixels. */
} cui_bridge_plot_tooltip_info_v1;

typedef bool (*cui_bridge_plot_tooltip_build_v1)(const cui_bridge_plot_tooltip_info_v1 *,
                                                 cui_chart_tooltip_builder *, void *user);
typedef struct {
    uint32_t struct_size, schema_version;
    cui_bridge_plot_tooltip_build_v1 build;
    void *user;
    const cui_chart_tooltip_style *style;
} cui_bridge_plot_tooltip_v1;

/* Configure on the owner thread between steps with sizeof and version 1.
 * Requires a viewport and a positive hover radius to present. The
 * descriptor and optional style are copied. Style alone uses the stock
 * coordinates and category labels. NULL or an empty descriptor restores the stock badge.
 * Errors preserve the registration. It survives numeric viewport and data
 * edits. Callback and user are borrowed until replacement, clear, viewport
 * clear, node removal or app destruction.
 *
 * Builds at most once per step for a visible pointer hit during paint.
 * Info and builder are callback-local. Use the copying Chart tooltip helpers.
 * Empty content or a panel larger than the visible data area draws only the
 * point marker. False or failed builder operation fails the step.
 * Do not call app operations or compose CUI in the callback. Destroying the
 * app inside it has no effect. Hover never takes focus or queues an event.
 * Keyboard point navigation keeps its standard readout and announcements. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_plot_set_tooltip_v1(cui_bridge_app *, cui_bridge_node,
                                                                const cui_bridge_plot_tooltip_v1 *);

typedef struct {
    cui_bridge_plot_tooltip_info_v1 datum; /* Index is local to the series. */
    uint16_t point_key;
    uint8_t series_key;
    const char *series_label_utf8; /* Callback-local; empty when omitted. */
} cui_bridge_plot_series_tooltip_info_v1;
typedef bool (*cui_bridge_plot_series_tooltip_build_v1)(
    const cui_bridge_plot_series_tooltip_info_v1 *, cui_chart_tooltip_builder *, void *user);
typedef struct {
    uint32_t struct_size, schema_version;
    cui_bridge_plot_series_tooltip_build_v1 build;
    void *user;
    const cui_chart_tooltip_style *style;
} cui_bridge_plot_series_tooltip_v1;

/* Same borrowing, clearing and paint-time rules as set_tooltip_v1. Either
 * setter replaces the registration. The series builder is called only for
 * keyed data. A missing builder, or single-list data with a series builder
 * registered, uses the standard title. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_plot_set_series_tooltip_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_plot_series_tooltip_v1 *);

/* Opt into pointer ACTIVATE records for a configured viewport. A positive
 * radius up to 32 logical pixels enables capture. Zero disables it. The
 * last successfully presented data and scale define the pick at each
 * endpoint. Dots use distance and bars use their rectangles. Pick only
 * when both endpoints match. Ties favor the last painted mark. Poll after step with
 * CUI_BRIDGE_COLLECTION_PLOT_ACTIVATION_V2 or CUI_BRIDGE_COLLECTION_PLOT_SERIES_ACTIVATION_V2
 * and at least one byte of text space.
 * Does not consume the event or change selection. No callback is retained. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_plot_capture_activation_v1(cui_bridge_app *,
                                                                       cui_bridge_node,
                                                                       float radius);

#ifdef __cplusplus
}
#endif
#endif
