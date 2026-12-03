# Charts

`cui_chart_render` rasterizes into caller-owned, straight-alpha RGBA8 pixels. Allocate at least `width * height * 4` bytes and keep the buffer alive through renderer completion. `cui_chart` renders the bitmap itself on each frame, including the first Candlestick frame and subsequent datum revisions. Call `cui_chart_render` directly for base-only use or explicit raster control; a matching cache key avoids duplicate raster work when both APIs are used. Set `logical_width` and `logical_height` to render at a higher pixel density than the chart's logical size; hit coordinates use logical size. A fresh styled state starts the source one-second appear animation automatically and advances it from the core frame clock. `disable_appear` (including a gallery animate toggle set to false) or reduced motion draws it complete; an explicit `cui_chart_render` before styling preserves caller-supplied reveal progress. Calling `cui_chart_render_animated` before `cui_chart` in the same frame reuses the raster when the visual input matches; changed dimensions, options, or datum values are rendered again. A nonzero `data_revision` enables a cache: increment it whenever a datum, series, link, or fill callback's user data changes in place. Zero disables caching. State, input arrays, strings, and output pixels remain caller-owned.

Styled `cui_chart` and `cui_chart_render_animated` automatically measure Sankey label margins when all four margins are zero. For base-only rendering, call `cui_chart_measure_sankey_margins(ui, &options)` and assign the result to `options.sankey_margins` before rendering; this reserves source-style left, right, top, and bottom space. Use the same options for layout, raster, and hit testing. Set `custom_sankey_margins` to retain explicit zero margins and the compact graph.

For an outside value axis, styled `cui_chart` and `cui_chart_render_animated` measure the tick-label gutter automatically when `value_axis_gutter` is zero. Pure base callers can call `cui_chart_measure_value_axis_gutter(ui, &options)` after choosing the tick formatter and assign its result to `options.value_axis_gutter` before rendering. Use the same options for raster and hit testing. The helper follows the source minimum of 32px plus a 4px label gap; zero uses the source 32px minimum for Line/Area and vertical Bar. Candlestick has no vertical value-axis gutter in the pinned source. Horizontal Bar uses a fixed 32px bottom gutter.

The adapter covers seven chart families. Line and area accept natural, linear, and step-after curves and up to seven additional series; each extra series can select its own curve, stroke, and area/radar fill. Bars support top, bottom, left, and right alignment, including negative values. Two-stop base-to-tip gradients, a per-pixel bar fill callback for chart-aware gradients or patterns, uniform or individually controlled rounded corners, and explicit reveal progress are available; set `reduced_motion` to draw a complete bar immediately. `cui_chart_render_animated(ui, state, options)` drives all seven families from the core frame clock using the source one-second ease-out-quart timing, replays when `appear_key` changes, and honors `cui_reduced_motion(ui)`. `appear_duration` overrides one second, and `disable_appear` draws immediately. Direct `cui_chart_render` remains deterministic with caller-supplied progress. Their band geometry spans the full category dimension, apart from an outside value-axis gutter. Vertical value ranges use the source 20px category-axis gap when shown and the 10px/12px far-end clearance without/with bar-value labels; horizontal outside value labels reserve 32px below the bands. Band geometry uses the source defaults for inner/outer padding (0.4/0.2) and a 30px maximum width; caller options can change padding, width cap, unfinished band count, minimum length, and value-label formatting. `cui_chart_bar_bounds` exposes the same geometry used by the raster and hover lookup. Pie supports donut radius, a default outer radius of 40% of pixel height, slice padding, and optional outside labels with leader lines. `cui_chart_pie_labels` computes caller-owned overlap-adjusted positions and omits slices below 0.5 degrees; label text fades in after 70% of the sweep. Candlesticks validate OHLC, scale the price domain to observed lows and highs, and use the source full-width band scale (0.4 inner/0.2 outer padding, 30px width cap) with 0.8 body width, a 10px price headroom and 20px x-axis gutter, four source grid guides at quarter-height intervals, no implicit vertical axis, and bullish/bearish colors. Their hover band springs between candle centers and covers the plot above that gutter. `cui_chart_candle_bounds` exposes wick/body geometry; `candle_body_ratio`, `max_bar_width`, and `pie_outer_radius` allow overrides. Sankey computes an acyclic graph's longest-path layers and proportional node/link widths, then uses six weighted bidirectional relaxation passes by default with collision resolution, source post-relaxation column centering, and 0.15-height staggering of equal-height single-node runs; `sankey_iterations` overrides the pass count; `cui_chart_sankey_layout` exposes the caller-owned node geometry and rejects cycles before changing output. `cui_chart_sankey_link_bounds` exposes per-end ribbon centers and widths after stable source/target sorting; each side fills its node height even for imbalanced flows. The raster draws source-style cubic ribbons with source-to-target color gradients, a 0.3 opacity, and a 1px minimum link width by default. Sankey node text is opt-in, matching the source builder default; rounded nodes, value labels, font size, and label gap are configurable. Radar accepts the same additional series, a pinned maximum/outer radius, translucent fill, and optional vertex dots around dimension spokes. The theme helper fills absent colors, and the styled adapter draws category/value labels, simple legends and structured hover rows as CUI text over the bitmap. Default hover rows include swatches, muted labels, and right-aligned values; Bar tooltip swatches use the first gradient stop when configured, matching the source; Candlestick rows use Open/High/Low/Close labels with the direction color on the swatch; numeric values retain foreground unless `tooltip_value_color` overrides them. Set `tooltip_content` to draw caller-defined CUI tooltip content for the hovered datum; it replaces the default title and rows and runs once while hovered. Numeric label and hover formatting callbacks write into bounded buffers. `cui_chart_hit_test` returns a point or slice, a radar dimension, or a Sankey node.

For Line and Area, grid ticks, value-axis labels, and pointer hit testing cover the full plot height while the value scale retains its top/bottom headroom; tick values extrapolate at the plot edges as in the source. A Cartesian `tick_count` of one clamps to two like the source value/y tick setters; Radar accepts one ring and defaults to four rings.

Default Cartesian tick labels follow the pinned formatter: whole numbers without decimals and other values to one decimal place. Unformatted tooltip and value-label numbers use the shortest fixed decimal that round-trips within the bounded C buffer; extreme magnitudes fall back to scientific notation. The source uses its host number formatter for those extremes.

The 38 named GPUI Kit theme presets now carry their eight pinned Chart colors: five series colors, bullish, bearish, and grid. `cui_chart_theme` uses `chart_2` for Line, Area, Bar, and Pie, cycles `chart_1` through `chart_5` for Radar and Sankey, and honors caller color overrides. The four independent CUI built-in themes provide their own chart-token defaults.

This remains partial against the pinned GPUI Kit source. The method audit below lists the remaining gaps in labels, fills, axes, Sankey options, and hover effects. Outside value-axis gutters can be measured before rasterization with the helper above. `cui_plot` remains available for independent scales, ticks, pan/zoom, and clipping.

## Build a retained chart with copied data

The [C dashboard example](../bindings/bridge/examples/chart_workspace.c) puts a
weekly sales Area chart with a target series above a delivery Sankey. Create a
`CUI_BRIDGE_CHART` node and call `cui_bridge_chart_set_model_v1` on the owner
thread between steps. Set `struct_size` to `sizeof model`, set
`schema_version` to 1, and choose a `CUI_BRIDGE_CHART_*_V1` kind.

- Line, Area and Radar accept a primary dataset and up to seven additional
  series. Each series supplies one value per primary datum.
- Bar and Pie use a single dataset. Candlestick reads the open, high, low
  and close fields. Sankey uses the datum array as its nodes and accepts up
  to 256 acyclic links with zero-based source and target indices.
- Retained charts accept up to 64 datums. Labels and names can use up to
  128 bytes of UTF-8 each. Optional colors use `0xRRGGBBAA` with zero alpha
  selecting the theme default. The primary name labels the chart and its
  primary tooltip row where applicable. The node key supplies a fallback.

The setter copies arrays and strings, so stack-local data is valid. An
invalid replacement leaves the previous chart and hover intact. A successful
replacement resets hover and queues no component event. A model with zero
datums, series and links clears the chart. The stock current-frame pointer
tooltip uses the copied data and supports typed custom content. Direct C
also exposes raster controls and hit-test readback. The retained bitmap is
capped at 512×512 pixels.

`cui_bridge_chart_get_datum` still reads the scalar label and value.
`cui_bridge_chart_set_kind` selects one of the four legacy kinds and keeps
those scalar values while dropping additional series, links and presentation
options. `cui_bridge_chart_set_data` also returns to the scalar route on these
four kinds. Existing Python, JavaScript, TypeScript, Go and Rust builders
continue to use that route.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_chart_workspace_example
python scripts/test_local.py --build-dir build -- -R '^bridge_chart_workspace_example$'
```

With the SDL host configured, pass `--native /path/to/font.ttf` to
`./build/bridge_chart_workspace_example` to open the dashboard.
The [native starter guide](NATIVE_APP_STARTER.md) lists host dependencies.

## Fit a retained chart to its pane

Set the Chart width to `-1` and choose a height in logical pixels. A
definite Column, such as the report pane in a [responsive workspace](RESPONSIVE_LAYOUT.md),
passes its inner width to the Chart. A definite Row with known sibling
widths can allocate space to the Chart directly. The raster, captions and
hover use the new layout on the first frame. Queued pointer activation uses
the most recently presented geometry. In a definite Row, a fixed Chart reserves
the width of its raster and an empty Chart reserves the width of its placeholder.
A growing document beside it reflows in the frame that the dataset arrives.

```c
#include <cui/cui_bridge_chart.h>

cui_bridge_status fit_sales_to_pane(cui_bridge_app *app, cui_bridge_node sales) {
    return cui_bridge_set_visual_size(app, sales, -1, 170);
}
```

The width is capped at 512 logical pixels. The raster rounds a fractional
width up to a whole pixel. When the layout has no definite width, the Chart
uses 320 pixels. At a definite width of zero it leaves the frame, including
its focus and pointer targets. The data and keyboard browse position can
still be used when it returns. A fill-width Sankey drops built-in node labels
below 44 raster pixels and leaves the frame below 27. Use the axis-fit options
below to reduce caption density as a Cartesian Chart shrinks.

Each retained Chart reuses its bitmap allocation as it shrinks, up to 1 MiB
of RGBA8 storage. The [runnable C dashboard](../bindings/bridge/examples/chart_workspace.c)
uses this sizing for both its Area chart and its Sankey. Resize its window
to see both change width. The language builders keep their scalar Chart APIs.

## Configure axes on a retained Chart

After setting a versioned model, call `cui_bridge_chart_set_axes_v1` to choose
category label density, grid guides and value-axis placement. The operations
dashboard shows three category labels and four value ticks on its sales chart.

```c
#include <cui/cui_bridge_chart.h>

cui_bridge_status set_sales_axes(cui_bridge_app *app, cui_bridge_node chart) {
    const cui_bridge_chart_axes_v1 axes = {
        .struct_size = sizeof axes,
        .schema_version = 1,
        .flags = CUI_BRIDGE_CHART_AXES_EXPLICIT_CATEGORY_COUNT_V1 |
                 CUI_BRIDGE_CHART_AXES_SHOW_VALUE_V1 | CUI_BRIDGE_CHART_AXES_SOLID_GRID_V1,
        .category_count = 3,
        .value_tick_count = 4,
    };
    return cui_bridge_chart_set_axes_v1(app, chart, &axes);
}
```

A positive explicit count selects evenly spaced category indices. An
explicit zero omits the labels and keeps the category axis. Use
`CUI_BRIDGE_CHART_AXES_HIDE_CATEGORY_V1` to omit the whole category axis and
release its gutter. Without explicit count, set `category_stride` to show
every *n*th label. A zero stride shows every label.

Value labels default to outside placement when enabled. Set
`CUI_BRIDGE_CHART_AXES_VALUE_INSIDE_V1` for labels inside the plot. Line, Area
and Bar support both placements. Candlestick supports category labels,
grids and grid tick counts. Pie, Radar and Sankey leave this configuration
dormant. All counts are bounded by `CUI_BRIDGE_CHART_AXES_TICK_LIMIT_V1`.

For a versioned Bar, add `CUI_BRIDGE_CHART_AXES_BAR_VALUES_V1` to the flags
to show the number beside each bar tip. This works independently of value-axis
ticks and remains active when the axes are hidden. Older C providers reject
the new flag. The language builders currently expose the scalar Chart subset.


The descriptor is copied and persists across model edits. Pass NULL to
restore the default axes. The legacy scalar model uses its existing
appearance. Pointer activation uses the last painted chart geometry, even
when a queued click and an axis change are handled in the same step.
The five language builders continue to expose the scalar Chart API.

### Fit category labels as a chart resizes

Use `cui_chart_with_category_fit_v1` for immediate C. Use
`CUI_BRIDGE_CHART_AXES_AUTO_CATEGORY_V1` with `cui_bridge_chart_set_axes_v1`
for a versioned retained Chart. Either route works with Line, Area,
Bar and Candlestick. The gallery's **Long category labels** option shows
the same fitting policy on Line and Area.

```c
#include <cui/cui_bridge_chart.h>

bool draw_activity(cui_context *ui, cui_id id, cui_chart_state *state,
                   const cui_chart_options *options) {
    return cui_chart_with_category_fit_v1(ui, id, state, options, cui_string("Activity"));
}

cui_bridge_status fit_activity(cui_bridge_app *app, cui_bridge_node chart) {
    const cui_bridge_chart_axes_v1 axes = {
        .struct_size = sizeof axes,
        .schema_version = 1,
        .flags = CUI_BRIDGE_CHART_AXES_AUTO_CATEGORY_V1,
    };
    return cui_bridge_chart_set_axes_v1(app, chart, &axes);
}
```

The presenter measures labels with the host font metrics. It keeps at least
four logical pixels between labels along the category axis and leaves out
labels that exceed that span. It reserves both endpoint labels when they fit
together, gives the first priority when they collide, and fills the space
between them in source order. Horizontal Bar fits along its vertical
category axis. Labels can return as the chart grows. Data, hit targets and
tooltip content stay available.

Explicit counts and strides take precedence in immediate C. In retained C,
leave both fields zero and omit the explicit-count flag when enabling
automatic fitting. The legacy `cui_chart` and scalar bridge routes keep
their existing label policy.

### Fit value labels along an axis

Use `CUI_CHART_FIT_VALUE_V1` with `cui_chart_with_axis_fit_v1` on immediate
Line, Area, Bar and Candlestick charts with `show_y_axis` enabled. Combine
it with `CUI_CHART_FIT_CATEGORY_V1` to fit both axes. Retained Line, Area
and Bar use `CUI_BRIDGE_CHART_AXES_AUTO_VALUE_V1` together with
`CUI_BRIDGE_CHART_AXES_SHOW_VALUE_V1`. Enable **Value axis** in the Chart
preview to try the policy on a dense axis.

```c
#include <cui/cui_bridge_chart.h>

bool draw_dense_activity(cui_context *ui, cui_id id, cui_chart_state *state,
                         const cui_chart_options *options) {
    cui_chart_options chart = *options;
    chart.show_y_axis = true;
    chart.tick_count = 12;
    return cui_chart_with_axis_fit_v1(ui, id, state, &chart, cui_string("Activity"),
                                     CUI_CHART_FIT_CATEGORY_V1 | CUI_CHART_FIT_VALUE_V1);
}

cui_bridge_status fit_activity_values(cui_bridge_app *app, cui_bridge_node chart) {
    const cui_bridge_chart_axes_v1 axes = {
        .struct_size = sizeof axes,
        .schema_version = 1,
        .flags = CUI_BRIDGE_CHART_AXES_SHOW_VALUE_V1 | CUI_BRIDGE_CHART_AXES_AUTO_VALUE_V1,
        .value_tick_count = 12,
    };
    return cui_bridge_chart_set_axes_v1(app, chart, &axes);
}
```

The presenter clamps caption positions to the axis span and leaves four
logical pixels between retained captions. When space permits, the final tick
can replace an interior label. The first fitting caption keeps priority.
Vertical charts use measured label height and horizontal Bars use measured text
width. Tick values, grid guides, formatter call order and hit testing keep their
existing behavior. Outside value axes still reserve the same gutter width.
The flag is optional, and the five language builders keep their scalar Chart API.

### Share typography with Chart captions

Set text defaults on the box that contains the chart. Category captions,
value-axis labels and Bar value-end labels share its font family, weight,
size, and line height. Italic, monospace and supported tracking also apply.
Existing chart colors and Bar label color callbacks still control the ink.

```c
#include <cui/cui_bridge_chart.h>

bool draw_report_chart(cui_context *ui, cui_id scope, cui_id chart_id,
                       cui_chart_state *state, const cui_chart_options *options) {
    cui_begin_box(ui, scope, (cui_box){0});
    (void)cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
        .fields = CUI_TEXT_DEFAULT_MONOSPACE | CUI_TEXT_DEFAULT_FONT_SIZE |
                  CUI_TEXT_DEFAULT_LINE_HEIGHT,
        .style = {.monospace = true}, .font_size = 14, .line_height = 18,
    });
    bool ok = cui_chart_with_axis_fit_v1(ui, chart_id, state, options,
        cui_string("Activity"), CUI_CHART_FIT_CATEGORY_V1 | CUI_CHART_FIT_VALUE_V1);
    cui_end_box(ui);
    return ok;
}

cui_bridge_status style_report_chart(cui_bridge_app *app, cui_bridge_node pane) {
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type, .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_MONOSPACE | CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                  CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .monospace = true, .font_size = 14, .line_height = 18,
    };
    return cui_bridge_set_text_defaults_v2(app, pane, &type);
}
```

Pass the containing Row or Column to the retained helper. If you also call
`cui_chart_render_animated` or a gutter measurement helper in immediate C,
call it under the same typography scope. For a scaled bitmap, automatic
gutter measurement translates logical label widths into raster pixels.
A measured outside value-axis gutter uses at most half the raster width.
Measured Horizontal Bar side gutters can use up to three quarters combined.
Explicit side gutters keep their configured sizes. With scoped typography,
Line, Area, vertical Bar and Candlestick reserve a category lane based on the
line height, scaled into raster pixels. A top-aligned Bar puts its lane above
the plot. Other vertical charts place it below. On signed Bars, the zero guide
stays at the data baseline and category captions stay together at the edge.
Data, guides and hover share the resized plot. Retained pointer activation
uses the geometry from the last presented frame.

Hiding the category captions restores the nominal geometry. If the chart is
too short to fit the larger lane while leaving at least a quarter of its
height for data, the chart retains its nominal plot and omits oversized
captions. Standalone Base render and geometry functions use the unscoped
dimensions in the caller's options. Try **Larger labels** with **Bar** or
**Candlestick** in the gallery to see the category lane on a scaled bitmap.

For vertical Bars with `show_bar_values` enabled, scoped typography also
reserves room for the values at the positive and negative tips. The category
captions keep their own space even on a signed chart. Value captions that
would overlap are omitted. On a short chart, the plot keeps at least one
quarter of its height before it allocates extra value space, and omits value
captions that do not fit. The raster, guides, hover and retained activation
use the same plot limits. The raw `cui_chart_bar_bounds` and
`cui_chart_hit_test` functions use the nominal layout. In the gallery,
select **Bar** and enable **Bar values** and **Larger labels**.


Radar's built-in dimension labels also use the scoped style. They follow the
spokes and use the space available inside the chart at its current size.
Long labels use an ellipsis and stay centered in their line height. Labels
that would overlap a preceding label or have too little room are omitted.
The style leaves the raster and hit geometry
as configured. A custom `radar_label_measure` / `radar_label_paint` pair
continues to control its own labels. Try **Larger labels** with **Radar** in the
gallery.

On Pie, enable `pie_show_labels` for outside captions. Scoped typography fits
one line per slice and keeps the raster's leader endpoints aligned with the
text, including on scaled bitmaps. Labels use the first line of the datum
label. Long captions use an ellipsis. In a crowded side, the renderer keeps
labels spread across the available rows and omits the corresponding leaders
with the hidden labels. This changes caption and leader placement while
keeping the slice geometry and hit areas. Keep the datum labels alive until
the frame ends, as with current-frame Chart data. Raw `cui_chart_pie_labels`
and `cui_chart_render` use the nominal raster layout. In the gallery, select
**Pie**, switch on **Labels** and **Larger labels**, then narrow the viewport.

On Line and Area, the built-in passive legend uses the scoped typography for
extra series names. Its rows occupy up to half of the plot's width in the
upper-right corner. Long names use an ellipsis, and rows that do not fit above
the category lane are omitted. The unscoped chart uses the original 10px
legend. To offer visibility controls or customize placement, compose a
[series legend](#compose-an-interactive-series-legend) from checkboxes.

### Size Sankey labels and their margins together

Enable `sankey_show_labels` or `sankey_show_values` and set text defaults
around the chart, as in the example above. Built-in labels use the scope's
font and line height. Automatic margins reserve room to the left of input
nodes, to the right of output nodes and above intermediate nodes. They
convert logical label sizes and spacing to raster pixels for default,
scoped and custom measured labels. At narrow widths, built-in labels can end
in an ellipsis. A built-in block is omitted when its margin cannot hold it
vertically.

Set `sankey_font_size` for explicit built-in label metrics. The
`sankey_labels` and paired custom content callbacks continue to supply
their own metrics. For fixed graph geometry, set `custom_sankey_margins` and
provide margins in raster pixels. Call `cui_chart_measure_sankey_margins`
under the label's scope and use the result in the options when using raw
rendering and hit testing.

The C dashboard uses a 13-pixel font and a 19-pixel line height on its
retained Sankey pane and keeps pointer activation on the displayed graph
during resize. In the WASM gallery, choose **Sankey**, enable **Labels**,
then toggle **Larger labels** to see the margin change.
[Runnable dashboard](../bindings/bridge/examples/chart_workspace.c)

## Compose an interactive series legend

Use a Checkbox per series on a Line, Area or Radar Chart. The Checkbox owns
the input interaction, and your application keeps a mask indexed by the
original series order. Bit zero hides the primary series. The next bit hides
the first extra series. The projection preserves colors and datum order and
uses the visible values for auto scaling and tooltip rows.

This immediate C example expects an initialized Chart with primary Activity
data and one extra Plan series. Keep the view and scratch next to the Chart
state so the current-frame renderer can read them through paint.

<!-- chart-legend-example-begin -->
```c
#include <cui/cui_chart.h>
#include <cui/cui_components.h>

typedef struct {
    uint32_t hidden;
    cui_chart_series_view_v1 view;
    cui_chart_datum scratch[24];
} activity_legend;

bool draw_activity(cui_context *ui, cui_id id, const cui_theme *theme,
                   cui_chart_state *chart, cui_chart_options source,
                   activity_legend *legend) {
    if (source.count > sizeof legend->scratch / sizeof legend->scratch[0] ||
        source.extra_series_count != 1)
        return false;
    bool activity = (legend->hidden & 1u) == 0;
    bool plan = (legend->hidden & 2u) == 0;
    cui_begin_box(ui, id ^ 1, (cui_box){.row = true, .gap = 12});
    cui_checkbox(ui, id ^ 2, theme, cui_string("Activity"), &activity, false);
    cui_checkbox(ui, id ^ 3, theme, cui_string("Plan"), &plan, false);
    cui_end_box(ui);
    legend->hidden = (activity ? 0u : 1u) | (plan ? 0u : 2u);

    source = cui_chart_theme(source, theme);
    source.hide_legend = true;
    cui_plot_result result = cui_chart_project_series_v1(
        &source, cui_string("Activity"), legend->hidden, legend->scratch,
        sizeof legend->scratch / sizeof legend->scratch[0], &legend->view);
    if (result == CUI_PLOT_EMPTY) {
        cui_label(ui, theme, cui_string("No visible series"));
        return true;
    }
    return result == CUI_PLOT_OK &&
           cui_chart(ui, id, chart, &legend->view.options, legend->view.primary_name);
}
```
<!-- chart-legend-example-end -->

Zero-initialize `activity_legend` to show both series. A filtered view clears
`data_revision` so Chart reads fresh values when the mask changes. If you opt
back into caching, bump the revision on data and mask updates. The projected
tooltip rows are compact, and `view.source_series` maps them back to the
original slots. Keep the view at its original address through paint.

In retained C, call `cui_bridge_chart_set_series_visibility_v1` on the owner
thread between steps, after installing a versioned Line, Area or Radar model.
Read a Checkbox's typed Boolean change after step and apply the updated mask
with the following helper. The setter is silent and a model replacement resets
the mask. Activation still reports the original datum index, label and primary
value when a series remains visible. Hiding every series removes the Chart's
interaction target while keeping its rectangle and the app's controls usable.

```c
#include <cui/cui_bridge_chart.h>

cui_bridge_status set_activity_visibility(cui_bridge_app *app, cui_bridge_node chart,
                                           uint32_t hidden) {
    const cui_bridge_chart_series_visibility_v1 legend = {
        .struct_size = sizeof legend,
        .schema_version = 1,
        .hidden_series = hidden,
        .hide_text_legend = true,
    };
    return cui_bridge_chart_set_series_visibility_v1(app, chart, &legend);
}
```

The [retained dashboard example](../bindings/bridge/examples/chart_workspace.c)
creates both Checkboxes and applies their copied Boolean notifications. In the
web gallery, enable **Series legend** on Line, Area or Radar to try the same
interaction. The richer model and visibility controls are available through C.

## Pick a series point in immediate C

Use `cui_chart_hit_series_v1` for a point-level drill-down on Line, Area or
Radar. Pass the rendered options and chart-local logical coordinates. The
radius is also in logical units, even if the chart bitmap is larger than
its displayed rectangle. A miss leaves the output untouched. The query
chooses the nearer datum and series, with exact ties going to the later
painted series and then to the earlier datum. The standalone hit and
coordinate helpers use the nominal Base geometry. Scoped Line and Area
presentations can reserve additional caption space. Use the Styled chart's
hover state for datum inspection or the retained activation API for
point-level events on those charts.

Use the view you actually display when a legend hides series. The example
maps the selected visible series back to its original slot.

```c
#include <cui/cui_chart.h>

bool find_series_point(const cui_chart_series_view_v1 *view, float x, float y,
                       size_t *original_series, cui_chart_series_hit_v1 *hit) {
    if (cui_chart_hit_series_v1(&view->options, x, y, 12, hit) != CUI_PLOT_OK)
        return false;
    *original_series = view->source_series[hit->series_index];
    return true;
}
```

The hit carries the raw value and a borrowed label. Copy the label before
the source model goes away if the drill-down needs to keep it. Only
in-bounds point centers participate. For animated charts, supply the
applied reveal progress with the same layout and scales used for paint.
You can keep the existing category tooltip and add the series query
to your accepted click or tap path.
[Headless example](../tests/unit/test_chart.c)

## Activate a retained series point

Install a Line, Area or Radar Model V1, then enable the routes you need
between steps. Use the wide collection poll after each step.

```c
#include <cui/cui_bridge_chart.h>

cui_bridge_status enable_chart_drilldown(cui_bridge_app *app, cui_bridge_node chart) {
    cui_bridge_status status = cui_bridge_chart_set_series_activation_v1(app, chart, 1);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_chart_capture_activation_v1(app, chart, 1);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_chart_set_datum_navigation_v1(app, chart, 1);
    return status;
}

cui_bridge_status poll_chart_drilldown(cui_bridge_app *app,
                                      cui_bridge_collection_notification_v1 *event,
                                      char *text, uint32_t capacity, uint32_t *required) {
    uint32_t selected_count;
    return cui_bridge_poll_collection_notification_v2(
        app, sizeof *event, CUI_BRIDGE_COLLECTION_CHART_SERIES_ACTIVATION_V2,
        event, text, capacity, required, NULL, 0, &selected_count, NULL);
}
```

Check `event->notification.payload_kind == CUI_BRIDGE_PAYLOAD_CHART_SERIES_ACTIVATION`
before reading `event->notification.payload.chart_series_activation`. The
record contains the datum index, original series slot and raw value. Slot
zero is the authored primary series, even when the legend hides it. The
separate text buffer receives the copied datum label. Copy or store the
returned record and text if you need them after polling again. Drain all
relevant payloads through one poll loop and use the originating node to
route each event. The bridge leaves selection and drill-down state to the
app.

On mouse, pen or touch, the primary press and release must resolve to the
same point within 12 logical pixels. Each uses the last successfully
presented geometry. A visibility edit retires an in-progress press. Keyboard
focus uses Left/Right and Home/End for datums and Up/Down for visible series.
Enter, Space and targeted accessibility Activate report the inspected point.
When the inspected series is hidden, browsing resumes at the first visible
series. A fully hidden Chart has no activation target.

The existing datum mode is the default. Installing a replacement model
restores it, so re-enable series activation after installing a new model.
Already queued records retain their old label and value. The five language
builders use the scalar subset. [Runnable C dashboard](../bindings/bridge/examples/chart_workspace.c)

## Open details from a retained chart datum

Call `cui_bridge_chart_capture_activation_v1(app, chart, 1)` to enable
primary click and tap activation on a model V1 Chart. Once it has painted,
drain `cui_bridge_poll_collection_notification_v2` with
`CUI_BRIDGE_COLLECTION_CHART_ACTIVATION_V2`. The dashboard example handles
the typed record after each step and writes the chosen day or delivery
stage to an ordinary Label. The Chart leaves selection state to the app.

Each admitted press and release must hit the same datum in the Chart's
previous successful geometry. Each record carries a release's actual
pointer type and frame-local index, the chart kind, the datum index and
the hit value. A Candlestick reports its close price. A Sankey reports
node throughput. The FIFO owns a copy of the UTF-8 label until polling
copies it to your buffer, even if the application has replaced the model.
After replacement, treat the queued index as historical.

Mouse, pen and touch use the same hit rules. Drag cancellation, a miss
or a disabled Chart leaves the queue untouched. Data updates are silent.
The initial and narrow polls skip this opt-in record. Direct C keeps
`cui_chart_hit_test` for host-managed pointer interaction. The current
language builders keep the scalar Chart subset.

### Browse a retained chart with the keyboard

Call `cui_bridge_chart_set_datum_navigation_v1(app, chart, 1)` to add a
Tab stop independently of click and tap capture. The chart keeps its
image role. A focus outline and readout show the current datum without
resizing the chart. The semantic description includes the datum label,
value and position.

- Left and Up go to the previous datum. Right and Down go to the next.
  Home and End go to the first and last. Navigation follows the input
  array, clamps at the ends and emits no event.
- Enter activates on key down. Space activates on release after a focused
  press. A targeted Core accessibility Activate uses the same datum. In a
  batch of input, each activation reports the datum reached at that point.
- Poll the same wide collection category used for click and tap. Check
  `source` for keyboard or accessibility. Those records carry an event
  index and an unknown pointer type. They share the pointer value policy
  and carry their own label copies.

The cursor survives Tab departure and starts from the first datum when the
model is replaced. Every datum is browsable, including one with no painted
area. The applied state of the app still belongs to the app. Input requires
a successfully presented, previously visible chart. Disabling navigation
removes the Tab stop. The public model setter and ordinary polls keep their
existing contracts. Native screen-reader traversal and a semantic data
table remain separate acceptance work.
[Keyboard and click C dashboard](../bindings/bridge/examples/chart_workspace.c)

## Customize a retained Chart tooltip

Include `cui/cui_bridge_chart.h` and register a
`cui_bridge_chart_tooltip_v1` between steps. The runnable dashboard builds
a Sales row with the series swatch and a From target row using the current
datum and its benchmark series.

```c
const cui_bridge_chart_tooltip_v1 tooltip = {
    .struct_size = sizeof tooltip,
    .schema_version = 1,
    .build = build_sales_tooltip,
    .user = &view,
};
cui_bridge_status status = cui_bridge_chart_set_tooltip_v1(app, chart, &tooltip);
```

The callback reads `cui_chart_tooltip_info` and uses
`cui_bridge_chart_tooltip_set_title_v1` and
`cui_bridge_chart_tooltip_add_row_v1`. Both helpers copy UTF-8 before
returning. Local formatting buffers can go out of scope immediately.
The builder supports 32 rows and 4,096 aggregate copied bytes, with at
most 1,024 bytes per string. The info, its string views and the builder
are valid only during the callback.

Set `style` to copy a `cui_chart_tooltip_style` for a boxed or bare
tooltip. Style alone uses stock rows. An invalid descriptor or style
leaves the prior configuration in place. Passing NULL clears the
registration and restores stock content and appearance. Replacing a V1
model keeps the registration, and switching to a legacy scalar model
suspends it. Keep the callback and userdata alive until replacement,
clear, Chart removal or app destruction.

The callback builds the visible pointer tooltip during the step's
current-frame paint. It can run again on the next paint even when the
pointer stays on the same data point. Disabled, omitted and inert Charts
skip it. Keep it synchronous and limit it to building presentation. App
operations guarded by the step check return `CUI_BRIDGE_INVALID_STATE`.
If a builder attempts to destroy its app, the app remains alive. The app
can change UI state or destroy the app after step returns. Datum activations
and the keyboard readout keep their existing paths.

Returning false or failing a helper makes the step report
`CUI_BRIDGE_CORE_ERROR` and discard the Chart's pending paint. Input
already processed and effects outside the builder are outside that
rollback. Fix or clear the registration between steps to recover. This
C API is available with a matching bridge library. The five language
builders keep the stock scalar tooltip.

[Runnable dashboard](../bindings/bridge/examples/chart_workspace.c) ·
[Typed tooltip behavior](CHART_TYPED_TOOLTIP.md) ·
[Appearance options](CHART_TOOLTIP_APPEARANCE.md)

## Frozen source method audit

This maps the public builders in the pinned GPUI Kit seven-chart sources to this C adapter. A C datum array replaces source `new`, `x`, `y`, `value`, and OHLC accessor closures. `cui_id` replaces `id`. Every family uses `noninteractive`, `cui_chart_render_animated`/`appear_key`/`disable_appear`, and `tooltip_content` for custom content; `tooltip_format` formats numeric rows. `tooltip_title`, `tooltip_label`, `tooltip_value`, and `tooltip_value_color` customize default hover content independently; `tooltip_content` takes precedence when set. Default tooltip content appears in a measured, at-least-150px portal beside the pointer, flipping horizontally and vertically at the plot midpoint; the portal can extend beyond the chart clip like the source's deferred tooltip. Custom `tooltip_content` can pair with `tooltip_measure` to size the portal from intrinsic content dimensions plus 8px padding on each side, with the source 150px default minimum width. Measurements must be finite and between 0 and 16368 per dimension; invalid or larger results, or no measure callback, use the legacy 150×64 size. The portal uses the source 120ms cubic-bezier enter/exit opacity, retaining the last datum as it fades out, and reduced motion snaps its opacity. Line/Area hover draws a point-aligned crosshair from the chart top to the x-axis gutter (or full height when the axis is hidden), plus per-series halo dots using the same pure point geometry as the raster. Their pointer positions follow a 120ms critically damped spring and their mark opacity enters/exits over the source fast tier; reduced motion snaps immediately. Bar draws an 8%-foreground translucent band across the source value extent (starting at the top for bottom bars or below the axis gutter for top bars) and fades other bars by up to 45% according to distance from its springing center; Pie springs the hovered slice's outer radius outward by 6px and fades other slices by up to 35%; Sankey fades unrelated links by up to 70%, retaining the last node during exit fade. Reduced motion snaps all three to their targets. All hover marks share the source tooltip's cubic fade; custom content must supply its natural size through `tooltip_measure` for a content-sized portal.

| Source family | Covered builder methods | Implementation detail or remaining gap |
| --- | --- | --- |
| Line | `stroke` → `series[0]`; `natural`/`linear`/`step_after` → `curve`; `dot` → `show_dots`; `grid`/`grid_dashed` → `hide_grid`/`grid_solid`; `grid_columns`, `reference_line(s)`, `tick_margin`, `x_tick_count`, `point_count`, `x_axis`, `y_axis`, `y_axis_label_placement`, `y_domain`, `y_tick_count`, `y_tick_format` → corresponding options; `name` → semantic name. | `custom_y_padding`/`y_padding_top`/`y_padding_bottom` map source headroom; hiding the x-axis returns its 20px gutter to the plot for marks, ticks, and hit-testing. The point scale starts after the measured left value-axis gutter and ends at the chart right edge; an unfinished `point_count` keeps leading data at the same slots, and `x_tick_count` selects labels across all reserved slots rather than just populated data. Pure base callers can measure the outside value-axis gutter with `cui_chart_measure_value_axis_gutter(ui, &options)` and assign it to `value_axis_gutter` before rasterization; zero uses source 32px for Line/Area and vertical Bar. The crosshair and per-series halo dots glide at the source 120ms fast tier; their opacity uses the shared source cubic-bezier hover fade. The source 4px/2px dashed guide uses a bounded 1×4096 RGBA context resource by default; charts taller than 4096 logical pixels use a solid 1px fallback. Set `state.hover_guide_pixels` and `hover_guide_capacity` to caller-owned RGBA scratch of at least `ceil(logical plot height) * 4` bytes to avoid context allocation or support taller guides (up to 16384 logical pixels); that scratch must remain alive through draw-list consumption. |
| Area | Line's axes, curves, point count, grid, reference, names, and tooltip controls; up to seven extra `y` series in `extra_series`. | `primary_fill` and each extra series `fill` override the derived solid fill; `area_radar_fill_pixel` provides caller-defined chart-space gradients or patterns; source Background objects are represented as pixels. Per-series stroke/curve are available in `cui_chart_series`. `custom_y_padding` controls top/bottom headroom; measured outside gutter uses the shared pre-render helper. |
| Bar | `alignment`, `band_count`, `band_tick_count`, `corner_radii`, `fill`, `fill_gradient`, `grid`, `grid_dashed`, `max_band_width`, `min_length`, `padding_inner`, `padding_outer`, `tick_margin`, `value_axis`, `value_tick_count`, and `value_tick_format` map to bar geometry, fill callback/two-stop gradient, and shared options. `label`/`label_color` map to `show_bar_values`/`bar_label_format`/`bar_label_color`; `label_axis` maps to `hide_x_axis`, and `value_axis`/`value_axis_label_placement` map to `show_y_axis`/`y_axis_inside`. | Source's arbitrary Background object is represented as pixels. `bar_label_color_fn` supplies per-datum label colors; the pre-render gutter helper sets a measured outside gutter; horizontal outside value-axis labels use the source 32px bottom gutter and follow the value scale along x. Grid ticks run from each alignment's far value edge toward its baseline, omitting that baseline; the category-axis stroke follows zero rather than a fixed chart edge. Styled `cui_chart` and `cui_chart_render_animated` measure horizontal gutters automatically unless `custom_horizontal_bar_gutters` is set. Base-only callers can call `cui_chart_measure_horizontal_bar_gutters(ui, &options, &category, &value_end)`, then set `custom_horizontal_bar_gutters`, `bar_category_gutter`, and `bar_value_end_gutter` on the options used for rasterization, hit-testing, and painting. It measures the widest visible category plus 4px and the widest formatted bar value plus 4px, or reserves the source 8px end gap without values; a hidden category axis uses zero category gutter. The helper leaves outputs untouched on invalid or empty geometry. Category and bar-value labels use measured text bounds; categorical labels sit beside the horizontal zero line or on the empty side of each vertical zero line by sign and alignment; `cui_chart_bar_band_center` keeps zero-length category labels on the same source band scale. |
| Pie | `color`/`value` map to datum color/value; `inner_radius`, `outer_radius`, `pad_angle` map directly. | `pie_inner_arc_radius_fn`/`pie_outer_arc_radius_fn` expose the source arc value, start/end angles, and pad angle to per-slice radius callbacks, including leader-line edge geometry; legacy `pie_inner_radius_fn`/`pie_outer_radius_fn` remain available with datum/index/default-radius inputs and yield to arc callbacks when both are set; zero-value arcs do not invoke arc callbacks; `pie_label_line_color_fn` sets per-slice leader colors; outside `label` text uses datum labels measured and placed on the matching side of the leader anchor, and global `pie_label_color`/`pie_label_line_color`/`pie_label_gap` cover the related styling methods. Pie `name` uses the chart name and per-datum `tooltip_name` maps to `tooltip_label`; the default value includes percentage share. `pie_tooltip_value` receives the source value and percentage share and overrides the row text; shared `tooltip_value` remains available as a lower-precedence fallback. |
| Radar | `dot`, `grid`, `grid_levels`, `max_value`, `outer_radius`, and `stroke` map to shared/radar options; text `label` uses datum labels; extra value series are supported. | Solid `primary_fill`/extra-series `fill` are available; `area_radar_fill_pixel` supplies gradients or patterns; hovered dimensions draw source-sized vertex marks for each series, with coordinates available from `cui_chart_radar_vertex`; `radar_label_color` and `radar_label_gap` style dimension labels. Set both `radar_label_measure` and `radar_label_paint` to replace text with caller-owned CUI content at each measured label anchor; invalid measured sizes skip that label. |
| Candlestick | `open`, `high`, `low`, `close`, `bullish`, `bearish`, `body_width_ratio`, `grid`, `tick_margin`, `x_axis` map to datum/options; default tooltip has OHLC rows. | `max_bar_width` overrides the source 30px default; `tooltip_value_color` can style each OHLC row; more complex row layouts use `tooltip_content`. |
| Sankey | `iterations`, `node_align`, `node_padding`, `node_width`, `min_link_width`, `node_color`, `node_label`, and `tooltip_value` map to graph/options, datum colors/labels and formatter. Sorted link endpoints and cubic ribbons use source geometry. `sankey_value_scale` offers linear/square-root layout while node throughput stays raw; `sankey_link_opacity` overrides the source 0.3 default. | `sankey_node_corner_radius`, `sankey_font_size`, `sankey_label_gap`, `sankey_show_labels`, `sankey_show_values`, and `sankey_value_format` cover simple label/node methods; `sankey_labels` overrides simple lines with up to 16 styled text lines per node, taking raw throughput; `sankey_label_measure` and `sankey_label_paint` instead render arbitrary caller-owned CUI content without a line-count cap; measured labels follow source first-column-left, terminal-right, and middle-above placement without the former 64-node cutoff; source-style measured graph margin reservation is available through `cui_chart_measure_sankey_margins`, which leaves all margins zero when every custom label measures empty; the bounded text-line callback caps at 16, while measured/painted content supports arbitrary nested lines; D3 middle-out collision, per-pass alpha/beta weights, targetTop/sourceTop slot relaxation, and neighbor link reordering are implemented with bounded adjacency arrays; the graph now uses the source extent directly at measured margins, with no implicit 8px inset; `tooltip_name` and `tooltip_value` map to `tooltip_label` and `tooltip_value` callbacks; when `tooltip_value` is absent, the default row inherits `sankey_value_format` as the source inherits `value_label`. Link color defaults to a source-to-target gradient; an explicit link color overrides it. |

All seven source families expose `appear`, `appear_key`, `id`, and `interactive`; the shared mapping above applies to each. Source builder methods for category/value accessors map to caller-supplied `cui_chart_datum` fields rather than callback registration. Line, Area, and Radar hovered marks use the source 8px filled dot, 1px background stroke, and 20px fill-color halo whose diameter and opacity follow hover progress; Radar retains its last marks during the exit fade. Horizontal Bar releases its category-label gutter when `hide_x_axis` is set and reserves it on the appropriate side for Left or Right alignment. Styled rendering measures horizontal label widths per frame like the source; pure base rendering uses explicit preflight or the fixed 24px and 12px fallback. The explicit representation and paint differences above remain partial despite the available chart type names; this audit does not claim verified full source parity.

Cartesian line and area outlines use a 2px stroke by default, with round segment ends and coverage-based edge smoothing. Set `cui_chart_options.line_width` in bitmap pixels to customize it; positive values are capped at 16px, while zero, negative or nonfinite values select the default. The width participates in the render cache key. Grid/axis strokes keep their previous dimensions. Natural, linear and step-after curves share the same stroke painter.

When the bitmap and display dimensions differ, multiply the desired logical
stroke width by `options.height / options.logical_height` for a uniformly
scaled bitmap. The gallery uses four bitmap pixels to paint a two-logical-pixel
outline at 2× raster density. The browser regression samples actual canvas
pixels for all three curves at desktop and narrow widths, 1× and 2× display
scales, and the default light and dark themes.

Set `show_dots = true` on a Line Chart to draw an eight-logical-pixel
circular marker at each datum in every series. Markers use their series'
stroke colors, scale with the presented bitmap up to 16× per axis, and
follow the chart's reveal. In the [source point layout](CHART_SOURCE_POINT_AXIS.md),
Line Charts start with markers off. Legacy Line Charts keep their small
point marks when this option is false. Radar uses the same option for its
vertex marks, and Area keeps its existing point treatment.

## Shared Sankey solver

Chart Sankey topology/relaxation and end-width calculation now delegate to the
pure Base model in [PLOT_MODEL.md](PLOT_MODEL.md#shared-base-sankey-graph-model).
The Chart API keeps its existing policies: zero node width selects 10px, zero
padding selects 16px, zero iterations selects six, and margins define the usable
extent. This differs deliberately from standalone Plot's 24px/8px defaults and
explicit-zero behavior. Node `throughput` still reports raw max(incoming,outgoing)
flow, including when heights use sqrt-scaled values. Zero-flow alignment also keeps Chart's older summed-flow policy: zero-valued
edges do not anchor Justify/Center alignment, while source-default Plot treats
all edges structurally. The adapter selects the explicit Base compatibility
option. Chart's existing input,
label, margin and capacity validation remains in the adapter.

`cui_chart_sankey_link_bounds` uses caller-supplied node positions directly; it
does not run topology or move nodes. Unranked/cyclic projected geometry remains
usable for this width-only operation. It retains independent end widths and
neighbor-y ordering with input-index ties. The shared Base helper validates
finite ordered y coordinates and endpoint/value data without requiring graph
ranks. No second Chart solver remains. Builds compiling Chart Base directly
must also link `src/base/cui_plot.c`; public Chart types and defaults are unchanged.

Exceptionally large linear Sankey link values are uniformly normalized only for
shared-solver geometry, including endpoint breadths. This preserves finite raw
node throughput and layout ratios without requiring `long double` to have a
wider exponent range than `double`. Raw node sums beyond `DBL_MAX` still fail;
the pure Plot solver retains its strict overflow policy. Ratios too small to
represent after normalization may vanish in geometry.

## Frozen source axis audit (87d10ae5)

The styled Chart reference lives in `crates/component/src/chart`; its shared
axis implementation lives in `crates/base/src/plot/axis.rs` (there is no
`crates/base/src/chart` directory in the frozen checkout). Line/Area category
labels now match `build_point_x_labels`: the first label aligns left, the last
aligns right, and intermediate/single labels center on their ticks. These
alignments also follow the logical bounds of a scaled bitmap.

Value-axis text uses host measurement rather than a fixed 48px box. Outside
vertical labels align their right edge four pixels before the measured gutter;
Line/Area labels clamp within the plot vertically. Inside labels start two
pixels from the plot's left edge and sit above their grid line, except the top
label sits below it. Horizontal Bar labels center at their value tick and sit
six pixels below the reserved 32px outside axis gutter, or 12px above the bottom
edge inside. Value labels and category labels both honor `hide_axes`.

Every configured value tick is measured and painted up to the existing 1000
tick validation limit; the former silent 32-label subsampling is removed.
`custom_x_tick_count = true` distinguishes an explicit `x_tick_count = 0`
(no category labels) from the legacy zero/default stride behavior. This field
is appended to the options structure: earlier field offsets and zero-initialized
source behavior remain unchanged, but binary consumers must rebuild for the
larger options structure. Mixed-sign domains spanning `-DBL_MAX` to `DBL_MAX`
use the shared scale's overflow-safe inverse/map for horizontal tick values and
category zero-line placement.

The frozen seven Chart families expose no legend builder or composition.
CUI offers a passive extra-series text legend and an option to replace it with
[ordinary controls](#compose-an-interactive-series-legend). Both are CUI
extensions. This audit verifies the axis behavior with headless
geometry and formatter assertions, including 65 ticks, explicit-zero selection,
inside/outside bounds, scaled category endpoints, and extreme finite domains.
It does not certify full Chart-family parity: tooltip portal layout, animation
trajectories, shape rasterization, and arbitrary source Background paint remain
separate validation gaps. Generated `dist/cui_chart.h` must be regenerated by
the integrator after merging these public-header changes.

## Frozen source tooltip and hit audit

`cui_chart_update_hover(state, options, x, y)` exposes the existing retained
selection model to headless and external hosts. Coordinates are chart-local
logical pixels, just like `cui_chart_hit_test`; the function returns that hit
and updates `hovered`, `hovered_value`, and the cursor anchor. An outside or
nonfinite point clears active selection while retaining the last visual/cursor
for the styled exit fade. Noninteractive options also clear the anchor so
re-enabling interaction cannot revive a stale tooltip. Styled Chart calls the
same helper for pointer movement and refreshes a stationary active hit each
frame; Sankey tooltip values therefore follow changed raw throughput without
requiring another pointer event.

Pie hit selection now follows the pinned `Arc::contains`: select the original
start-inclusive/end-exclusive angular interval and then test the slice radii.
The original interval includes a painted `pad_angle` gap, which does not carve
out a separate hover hole in the source. A donut's center and points beyond its
outer radius remain unselected. Angle/radius calculations avoid intermediate
`2*pi*value` overflow and squared-radius overflow for extreme finite values.

The source tooltip has 8px content padding, including custom content: both the
measured and legacy custom-content paths now paint callbacks inside that inset.
An empty custom value string retains its source row, label and swatch and still
invokes the value-color callback; a custom content renderer bypasses default
rows and formatters. Pie default values use the shared raw round-trip formatter
plus one decimal percentage, instead of rounding the value to three significant
digits. Pie/Sankey swatches match the raster's datum-index palette when datum
color is unset. The per-datum Pie palette is an existing CUI representation
choice: the frozen Pie source defaults all slices to `chart_2` without a color
accessor, so palette agreement does not imply that default-color parity.

A source-shaped formatter callback receives datum, index, series and raw value:

```c
static size_t tooltip_value_with_unit(const cui_chart_datum *datum, size_t index,
                                     size_t series, double value, char *buffer,
                                     size_t capacity, void *user) {
    (void)datum;
    (void)index;
    (void)series;
    const char *unit = user; /* e.g. " USD" */
    int written = snprintf(buffer, capacity, "%.2f%s", value, unit);
    return written > 0 ? (size_t)written : 0;
}
```

Set `options.tooltip_value = tooltip_value_with_unit` and
`options.tooltip_user = " USD"` (include `<stdio.h>` for `snprintf`). This exact
callback is compiled and exercised by `tests/unit/test_chart.c`; a separate
capture callback verifies stationary Sankey revisions. It returns the number of bytes written; the chart
bounds accepted text to its fixed formatter buffer. The same tests exercise
empty value/label/color callbacks, measured custom-content padding, source Pie
pad/donut boundaries, extreme equal-half Pie values, logical-scale selection,
leave/disabled/re-enable behavior, precise default values and matching swatches.
Remaining limits include bounded 48-byte value formatter storage, legacy custom
content's fixed 150x64 fallback when no valid measure callback is supplied,
source Background paint represented as pixels, and animation trajectory/portal
z-order validation beyond these headless assertions. This is a focused tooltip
and hit audit, not full Chart-family parity certification.
