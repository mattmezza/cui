/* SPDX-License-Identifier: MIT */
#ifndef CUI_CHART_GEOMETRY_INTERNAL_H
#define CUI_CHART_GEOMETRY_INTERNAL_H
#include "cui/cui_chart.h"

/* Point charts share a category baseline for guides and hit admission. The
 * scale of the plotted data can also have caller-defined padding. All these
 * positions, and the extra category inset, use raster pixels. */
typedef struct {
    double top, bottom, category_baseline;
} cui_chart_point_layout;

typedef struct {
    double top, bottom;
} cui_chart_band_layout;

/* Additional raster space. The near side of a vertical Bar is the
 * category side. Its far side is the opposite edge. */
typedef struct {
    float category, bar_near, bar_far;
} cui_chart_plot_insets;

/* Pie caption measurements are logical lengths. A zero line height selects the
 * public nominal layout. The raster and the caption layer share these inputs. */
typedef struct {
    float line_height, ellipsis_width;
} cui_chart_pie_typography;

enum { CUI_CHART_PIE_CAPTION_PADDING = 2, CUI_CHART_PIE_LEADER_TAIL = 4 };

typedef struct {
    cui_chart_plot_insets insets;
    cui_chart_pie_typography pie;
} cui_chart_frame_geometry;

cui_plot_result cui_chart_pie_labels_internal(const cui_chart_options *, cui_chart_pie_label *,
                                              size_t capacity, cui_chart_pie_typography);
cui_chart_point_layout cui_chart_point_layout_internal(const cui_chart_options *,
                                                       float category_inset);
cui_chart_band_layout cui_chart_band_layout_internal(const cui_chart_options *,
                                                     cui_chart_plot_insets);
cui_plot_result cui_chart_bar_bounds_internal(const cui_chart_options *, size_t index,
                                              cui_plot_rect *, cui_chart_plot_insets);
cui_plot_result cui_chart_candle_bounds_internal(const cui_chart_options *, size_t index,
                                                 cui_chart_candle_geometry *, float category_inset);
cui_plot_result cui_chart_render_internal(cui_chart_state *, const cui_chart_options *,
                                          cui_chart_frame_geometry);
uint64_t cui_chart_frame_key_internal(const cui_chart_options *, const cui_chart_state *,
                                      cui_chart_frame_geometry);
cui_plot_result cui_chart_point_coordinates_internal(const cui_chart_options *, size_t index,
                                                     size_t series, float *x, float *y,
                                                     float category_inset);
cui_chart_hit cui_chart_hit_test_internal(const cui_chart_options *, float x, float y,
                                          cui_chart_plot_insets);
cui_chart_hit cui_chart_update_hover_internal(cui_chart_state *, const cui_chart_options *, float x,
                                              float y, cui_chart_plot_insets);
cui_plot_result cui_chart_hit_series_internal(const cui_chart_options *, float x, float y,
                                              float radius, cui_chart_series_hit_v1 *,
                                              float category_inset);
#endif
