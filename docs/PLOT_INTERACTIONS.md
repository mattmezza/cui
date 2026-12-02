# Plot viewport interaction

Plot navigation is opt-in. Existing numerical scale functions and
`cui_plot_view` retain their previous behavior. Retain a `cui_plot_viewport`
beside your application model; it owns the current and initial X/Y scales.
No operating-system types, allocation, animation clock, or bitmap is needed
by the viewport model.

Initialize once, reduce input before projecting data, then bind the submitted
surface. For example, inside a frame with a stable `plot_id`:

```c
/* Retain viewport across frames, initialize once. */
cui_plot_viewport viewport;
cui_plot_viewport_init(&viewport,
    (cui_plot_scale){CUI_PLOT_LINEAR, 0, 100, 28, 628, false},
    (cui_plot_scale){CUI_PLOT_LINEAR, -1.2, 1.2, 142, 12, false});
```

```c
cui_plot_viewport_options navigation = cui_plot_viewport_defaults();
navigation.disabled = disabled;
navigation.x_limit = (cui_plot_viewport_limit){
    .bounded = true, .minimum = -100, .maximum = 200,
    .min_span = 10, .max_span = 300};
cui_plot_viewport_reduce(ui, plot_id, &viewport, navigation);
/* Project your data with viewport.x / viewport.y, build retained geometry or
 * pixels, and update axes from those same scales before submitting the view. */
cui_plot_view(ui, plot_id, &theme, &view);
cui_plot_viewport_bind(ui, plot_id, &viewport, navigation);
```

The default options returned by `cui_plot_viewport_defaults` enable both axes
for pan and zoom. Zero-initialized options disable navigation. `pan_x`, `pan_y`,
`zoom_x`, and `zoom_y` select relevant axes independently. Changing the surface
size requires updating the current scale ranges before reduction; reset restores
initial domains while preserving those current pixel ranges.

The reducer supports:

- Shift plus primary mouse drag. Core capture keeps dragging outside the
  original surface; release or cancellation stops it and suppresses activation.
- Ctrl plus scroll, anchored at the pointer. Precise deltas use logical pixels;
  legacy wheel steps use 32 pixels. Relative factor is `exp(dy * .002)`, with
  the exponent bounded to ±20. A host normally negates DOM `deltaY` so upward
  wheel movement zooms in.
- Core touch gestures: one contact pans, two contacts pan and pinch. The
  first single-contact pan includes movement from touch-down once the contact
  crosses the 8-logical-pixel tap threshold. Later events report incremental
  deltas. Pinch scale is relative to the preceding event. Pan runs before zoom
  at the new contact center, preserving the data under the old center at the
  moved center.
- Disabled or modal-blocked surfaces reject navigation. Plain mouse drag and
  plain wheel do not change the viewport.

Call reduction once per surface per frame. It registers a transient nonmodal
focus scope using the surface ID to query Core's original clipped, topmost hit
for scroll input. Do not separately register another focus scope with that same
ID. Binding preserves unrelated semantic details and enables gesture routing
and the grab/grabbing cursors only for the opted-in enabled surface. Supply the
same `disabled` state to the view and navigation options.

`cui_plot_viewport_transform` is also available for application commands. Both
axes update transactionally: invalid scales, invalid limits, nonfinite arguments,
or numeric overflow leave the viewport unchanged. Logarithmic scales transform
in log10 space; reversed pixel ranges are supported. Domain bounds and span
limits are expressed in transformed units, so logarithmic bounds are exponents.
Zero span limits are unconstrained. A bound narrower than `min_span` is invalid.
Span limits clamp zoom and domain bounds clamp translation; at a boundary the
pointer anchor may move because satisfying the configured bounds takes priority.
There is no inertia, rotation, animation, kinetic scrolling, or automatic data
clipping. Applications still clip/project and render their own data.

## Let vertical touch pan reach the page

The default reducer captures every targeted Plot gesture. In a scrollable
host, use the opt-in reducer to offer vertical drags when the Plot cannot
move vertically. For example, use horizontal-only pan while keeping pinch
zoom on both axes:

```c
cui_plot_viewport_options navigation = cui_plot_viewport_defaults();
navigation.pan_y = false;
cui_plot_viewport_reduce_with_touch_policy(
    ui, plot_id, &viewport, navigation, CUI_PLOT_TOUCH_YIELD_VERTICAL);
/* Project, submit and bind with these options as above. */
```

A one-contact pan with a greater vertical than horizontal delta can yield.
Disabling vertical pan or reaching a vertical domain boundary can both cause
it. A yield preserves both domains and leaves the gesture unconsumed at its
original target. If the Y domain moves partway to the boundary, Plot consumes
that full sample. A later unconsumed sample can start page scrolling. Mouse,
wheel, pinch, and terminal events keep their existing ownership.

The browser host reads the unconsumed event after composition and can route it
to its document. Core does not retarget the gesture to a native ancestor scroll
panel. The five retained language builders currently expose the Plot
presentation subset. See the [browser host contract](TOUCH_PAGE_NAVIGATION.md)
for cancellation and ownership rules.

## Add a viewport to a retained Plot

A retained C Plot normally draws each copied point at its logical pixel
coordinates. Include [cui_bridge_plot.h](../include/cui/cui_bridge_plot.h)
and configure a viewport to interpret those coordinates as data values.

```c
const cui_bridge_plot_viewport_v1 viewport = {
    .struct_size = sizeof viewport,
    .schema_version = 1,
    .x = {CUI_PLOT_LINEAR, 0, 60, false},
    .y = {CUI_PLOT_LINEAR, 0, 400, true},
    .navigation = {.enabled = true, .pan_x = true, .pan_y = true,
                   .zoom_x = true, .zoom_y = true},
};
cui_bridge_status status =
    cui_bridge_plot_configure_viewport_v1(app, plot, &viewport);
```

Use a linear or log10 scale on each axis. Reversed Y puts the low values at the
bottom. Plot owns the copied settings and data, and draws dots inside both
domains. Logarithmic axes require positive domains. Optional bounds and
span limits use the same transformed units as the immediate C viewport. Failed
configuration preserves the current viewport. Replacing points preserves the
domains and the point getter continues to return the original values.

Call `cui_bridge_plot_get_scales_v1` to read both domains and their current
local pixel ranges. Buttons and other app actions can call
`cui_bridge_plot_transform_viewport_v1` between steps with a logical pixel
delta, a zoom factor and an anchor expressed as fractions from the top left.
Use `cui_bridge_plot_reset_viewport_v1` to return to the initial constrained
domains. Pass NULL to the configure call to resume drawing pixel coordinates.
Plot navigation and owner commands create no queue records. Ordinary Button
events still use the bridge queue. Point activation is a separate opt-in.

The SDL_Renderer host delivers Shift-drag, Ctrl-wheel and touch pinch. An
embedded caller can drive the viewport with owner commands. Disabled or inert
Plot nodes decline user interaction. The owner can still reset the viewport.
A configured Plot draws dots or bars and can add numeric or categorical axes,
authored labels and hover feedback. Immediate C also supports arbitrary
category keys, paths and custom mark composition. Python, JavaScript,
TypeScript, Go and Rust expose their pixel-coordinate Plot.

Build and run the [request activity example](../bindings/bridge/examples/plot_viewport_workspace.c).

```sh
cmake --build build --target bridge_plot_viewport_example
./build/bridge_plot_viewport_example
./build/bridge_plot_viewport_example --native /path/to/font.ttf
```

The first run checks pan, zoom, reset and a point pick with numeric axes headlessly. The optional
native run opens a window. The focused headless test covers the legacy route,
logarithmic projection, anchored zoom, drag capture, pinch, inert and disabled
states, and retirement after a failed frame.

### Add numeric axes and a grid

After configuring the viewport, copy a versioned axes descriptor into the
same Plot. These axes show both numeric scales and horizontal grid lines.

```c
const cui_bridge_plot_axes_v1 axes = {
    .struct_size = sizeof axes,
    .schema_version = 1,
    .x_flags = CUI_BRIDGE_PLOT_AXIS_LINE_V1 | CUI_BRIDGE_PLOT_AXIS_LABELS_V1,
    .y_flags = CUI_BRIDGE_PLOT_AXIS_LINE_V1 | CUI_BRIDGE_PLOT_AXIS_LABELS_V1 |
               CUI_BRIDGE_PLOT_AXIS_GRID_V1,
};
cui_bridge_status status = cui_bridge_plot_configure_axes_v1(app, plot, &axes);
```

Use the Grid flag on X for vertical lines and on Y for horizontal lines.
Ticks come from the current linear or logarithmic domains, including reversed
scales. The default chooses a density from the available plot area. Set a tick
hint between 2 and 16, a label size, or explicit colors when needed. Numeric
labels use seven significant digits in decimal or scientific notation. The
layout skips labels that overlap or exceed their available space.

By default the X axis sits below the data and the Y axis sits on the left.
Set `x_at_top` or `y_at_right` to move them. Labels reserve a 24px X gutter
and a 48px Y gutter by default. Set `x_gutter` for its vertical space and
`y_gutter` for its horizontal space. Each gutter is capped at half the
component's cross extent so small sizes leave room for data.

`cui_bridge_set_visual_size` sets the full item size, including the gutters.
`cui_bridge_node_bounds` reports that full size after layout.
`cui_bridge_plot_get_viewport_bounds_v1` reports the last successful window-local
data rectangle. Scale readback and owner commands use the configured data
extent. While a resize or axis edit awaits a step, queued pointer input still
uses the last painted data rectangle. Gestures and picking begin in the data
area. Axis gutters are passive.

Pass NULL to clear the axes and keep the current viewport domains. Changing
axes paints the new layout without creating an interaction record. The
[request activity example](../bindings/bridge/examples/plot_viewport_workspace.c)
uses the same axes, Buttons and typed point events.

### Style retained axis labels

Set `cui_bridge_set_text_defaults_v2` on the Plot's containing Row or Column.
The configured face applies to generated numbers, authored ticks and
categories. A positive axes `label_size` overrides the shared font size.
With `custom_colors`, the axes descriptor supplies the label color. Otherwise
the box's foreground or theme muted color is used.

```c
#include "cui/cui_bridge_plot.h"

cui_bridge_status style_activity_axes(cui_bridge_app *app, cui_bridge_node pane,
                                       cui_bridge_node plot) {
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_MONOSPACE | CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                  CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .monospace = true, .font_size = 16, .line_height = 22,
    };
    cui_bridge_status status = cui_bridge_set_text_defaults_v2(app, pane, &type);
    if (status != CUI_BRIDGE_OK)
        return status;

    const cui_bridge_plot_axes_v1 axes = {
        .struct_size = sizeof axes, .schema_version = 1,
        .x_flags = CUI_BRIDGE_PLOT_AXIS_LINE_V1 | CUI_BRIDGE_PLOT_AXIS_LABELS_V1,
        .y_flags = CUI_BRIDGE_PLOT_AXIS_LINE_V1 | CUI_BRIDGE_PLOT_AXIS_LABELS_V1,
        .x_gutter = 32, .y_gutter = 64,
    };
    return cui_bridge_plot_configure_axes_v1(app, plot, &axes);
}
```

Call this after configuring the viewport. Reserve gutters for the chosen
face and line height. The same measured boxes drive both collision checks
and label painting, so fewer labels may fit when the Plot narrows.

### Label retained Plot axes

Use data-space tick positions when you already have labels for dates, units
or ordered categories. The request activity example uses minute offsets for
points and clock times for the X axis.

```c
const cui_bridge_plot_axis_tick_v1 times[] = {
    {0, "09:00"}, {15, "09:15"}, {30, "09:30"}, {45, "09:45"}, {60, "10:00"},
};
cui_bridge_status status = cui_bridge_plot_set_axis_ticks_v1(
    app, plot, CUI_BRIDGE_PLOT_X_AXIS_V1, times, sizeof times / sizeof times[0]);
```

The bridge copies up to 64 ticks per axis. Values must be finite and
strictly ascending even when the axis is reversed. Each optional UTF-8
label can contain up to 128 bytes. Pass NULL for numeric text or an empty
string for a tick whose grid line needs no label. Enable labels or grid
lines using the existing axis flags.

Labels and grid lines follow the same data rectangle through resize, pan
and zoom. Ticks outside the current domain disappear until they reenter.
Overlapping labels give way to the earlier label in physical order.
Passing NULL and a count of zero restores automatic ticks on the specified
axis. Turning axis paint off leaves the list available when you enable it
again. Clearing the viewport frees both lists. Data points and typed events
keep their original numeric coordinates.

### Use Band or Point categories in retained C

Start with a configured viewport and a linear scale on each axis you want to
categorize. The other axis can still use a linear or logarithmic numeric scale.
Each category coordinate in a dot is a zero-based index into the label array.

```c
#include <cui/cui_bridge_plot.h>

cui_bridge_status plot_requests_by_period(cui_bridge_app *app, cui_bridge_node plot) {
    const char *const labels[] = {"Warm-up", "Morning peak", "Handoff"};
    const cui_bridge_plot_categories_v1 categories = {
        .struct_size = sizeof categories,
        .schema_version = 1,
        .kind = CUI_BRIDGE_PLOT_CATEGORY_BAND_V1,
        .count = sizeof labels / sizeof labels[0],
        .labels_utf8 = labels,
    };
    cui_bridge_status status = cui_bridge_plot_set_axis_categories_v1(
        app, plot, CUI_BRIDGE_PLOT_X_AXIS_V1, &categories);
    if (status != CUI_BRIDGE_OK)
        return status;
    const cui_bridge_plot_point samples[] = {{0, 80}, {1, 120}, {2, 320}};
    return cui_bridge_plot_set_points(app, plot, samples, sizeof samples / sizeof samples[0]);
}
```

Band starts with a view from `-.5` to `count - .5` and centers dots in bands.
Set `padding_inner` from zero to one and `padding_outer` in band units to adjust
placement; outer padding must be at most half the category count. Point uses
positions from `0` to `count - 1` and puts a single category in the middle.
Both padding fields must be zero for Point. The existing per-axis reversal,
pan, zoom and numeric limits apply in these slot coordinates. The scale query
reports the continuous slot window, and Reset restores the configured start.

Enable Labels or Grid in the axes descriptor to draw at those same positions.
Categories take precedence over authored numeric ticks while active. The
bridge copies up to 64 single-line UTF-8 labels per axis, each up to 128 bytes.
Use a null label to show its index or empty text to omit the caption. The stock
hover and keyboard readout use category names where supplied. Dots with missing
or fractional indices stay in the model and are left out of the picture. Point
readback and typed activation keep the app's original coordinates.

Pass NULL to restore the prior numeric view and its reset domain on that axis.
Reconfiguring the numeric viewport clears both category axes. Either change
requires a fresh presentation before accepting pointer picks. Configuration
leaves the queue alone. The five language builders still expose pixel plots.

Run `./build/bridge_plot_viewport_example --categories` to check a Band X axis
with numeric Y values, viewport controls and typed point activation. Append
`--native /path/to/font.ttf` to open the same UI with the SDL host.

### Show retained Plot samples as bars

After configuring a viewport and copying your data, call
`cui_bridge_plot_set_bars_v1` on the owner thread between steps. This draws
columns from zero to each Y value at its X position. With a Band X axis,
the columns follow its width and padding as you resize or zoom the plot.

```c
#include <cui/cui_bridge_plot.h>

cui_bridge_status show_request_bars(cui_bridge_app *app, cui_bridge_node plot) {
    const cui_bridge_plot_bars_v1 bars = {
        .struct_size = sizeof bars,
        .schema_version = 1,
        .baseline = 0,
        .corner_radius = 3,
    };
    return cui_bridge_plot_set_bars_v1(app, plot, &bars);
}
```

Use `.horizontal = true` when X holds the value and Y holds the category or
position. The value axis uses numeric coordinates. For a log10 value axis,
supply a positive baseline. A zero `thickness` fits Band marks or uses 12
logical pixels on numeric or Point cross axes. Set a positive `thickness` for
a fixed logical width or height. An alpha-zero `fill` selects the theme's
chart color. Bars are clipped to the data area, including at the baseline and
with reversed scales. A zero-length bar is omitted.

Use the existing positive hover or activation radius to enable each behavior.
For bars, the whole visible rectangle is the target and the latest bar drawn
wins overlaps. Both the press and release must match. Typed activation and
tooltip callbacks still report the original source index and unprojected X
and Y. The tooltip's projected position follows the clipped value end.
Keyboard and accessibility browsing keep source order.

Pass NULL to restore dots. Replacing a compatible viewport keeps the copied
style. Clearing the viewport also clears the style. Style changes leave the
event queue alone. The single-list setter draws one point list. For clustered
or stacked bars on the same viewport, use [keyed series](#group-or-stack-retained-bars).

Run `./build/bridge_plot_viewport_example --categories --bars` to check
projection, pan, zoom, hover and activation on a named Band axis. Add
`--native /path/to/font.ttf` to open it using SDL.

### Connect retained Plot samples

After configuring a viewport, use a Line to connect the points in source
order. Use an Area when you want to show the distance from a numeric Y
baseline. This example fills the requests above or below zero.

```c
#include <cui/cui_bridge_plot.h>

cui_bridge_status show_request_area(cui_bridge_app *app, cui_bridge_node plot) {
    const cui_bridge_plot_connected_v1 area = {
        .struct_size = sizeof area,
        .schema_version = 1,
        .curve = CUI_PLOT_CURVE_NATURAL,
        .area = true,
        .baseline = 0,
        .stroke_width = 2,
        .show_dots = true,
    };
    return cui_bridge_plot_set_connected_v1(app, plot, &area);
}
```

Set `.area = false` for Line. Linear connects adjacent samples directly.
With Step After, the previous sample's Y extends to the next X, including
the terminal interval. Natural uses the same cubic curve as immediate Plot.
It can overshoot between samples. If it folds back in X, Area fills to the
baseline using the even-odd rule, so translucent layers blend once.
Area accepts ascending or descending X, including ties and zero-based Band
or Point coordinates. On a log10 Y scale, choose a positive baseline such
as 1. Unmappable samples split the path. Connections that enter the viewport
remain visible during pan, zoom and resize.

`stroke_width` uses logical pixels and defaults to 2. A zero-alpha `stroke`
uses the theme chart color. A zero-alpha `fill` uses one quarter of the
stroke alpha. Set `show_dots` to paint dots at the samples. Both presentations
keep source-point hover and activation available with their existing radii.
The line and fill have no separate target.

The setter copies the options between owner steps and replaces any bar
style. Pass NULL to clear the connected style. Compatible point and
viewport edits keep the style. Invalid edits leave the current data and
style intact. Natural curves are tessellated in viewport coordinates with
a one-eighth logical pixel flatness tolerance. The retained tessellator has
a budget of 8,192 path entries and at most 65,536 vertices for a folded fill.
Extreme projected geometry can exhaust the tessellation budget and return
`CUI_BRIDGE_CAPACITY` from the step. For several marks on one viewport, use
[keyed series](#combine-series-in-one-retained-plot). Use immediate Plot to
build custom marks.

Run `./build/bridge_plot_viewport_example --line` or
`./build/bridge_plot_viewport_example --categories --area --natural`. Add
`--native /path/to/font.ttf` to run the example in a native window.

### Combine series in one retained Plot

Call `cui_bridge_plot_set_series_v1` after configuring the viewport.
Give each series a nonzero key and each of its points a nonzero key unique
within that series. The same point key can appear in another series. Assign
keys once so an inspection cursor and historical activations can identify a
datum across refreshes and reorder. Keys fit in 8 bits for series and 16 bits
for points. Map larger application IDs in the owner model.

```c
#include <cui/cui_bridge_plot.h>

cui_bridge_status show_traffic_series(cui_bridge_app *app, cui_bridge_node plot) {
    const cui_bridge_plot_series_point_v1 observed[] = {
        {{0, 80}, 1}, {{1, 120}, 2}, {{2, 100}, 3},
    };
    const cui_bridge_plot_series_point_v1 forecast[] = {
        {{0, 90}, 1}, {{1, 135}, 2}, {{2, 140}, 3},
    };
    const cui_bridge_plot_connected_v1 curve = {
        .struct_size = sizeof curve,
        .schema_version = 1,
        .curve = CUI_PLOT_CURVE_NATURAL,
        .show_dots = true,
    };
    const cui_bridge_plot_series_v1 series[] = {
        {.struct_size = sizeof series[0], .schema_version = 1, .key = 1,
         .label_utf8 = "Observed", .points = observed, .count = 3},
        {.struct_size = sizeof series[0], .schema_version = 1, .key = 2,
         .label_utf8 = "Forecast", .points = forecast, .count = 3, .connected = &curve},
    };
    return cui_bridge_plot_set_series_v1(app, plot, series, 2);
}
```

Each series can supply `.bars` or `.connected`. Omit both for dots. A
connected series can paint its own dots. Later series paint above earlier
ones and win equal-distance hits. Colors default to a palette indexed by
the series key. The axis domain stays under application control.

A successful replacement copies up to eight series and 256 total points,
including hidden ones, with their styles and labels. Series with the same
key can reuse mesh storage. It replaces the single-list data and style.
To use the single-list setters again, clear the series with `NULL, 0`.
A compatible viewport reconfiguration keeps the series. Clearing the
viewport removes them.

Poll with `CUI_BRIDGE_COLLECTION_PLOT_SERIES_ACTIVATION_V2` to read
`payload.plot_series_activation`. It includes the copied keys, source
coordinates and pointer, keyboard or accessibility evidence. Pointer
activation uses the last successful paint, including after an owner edit.
Keyboard navigation follows visible series in order, then source order
within each series. On refresh the cursor keeps a surviving key or moves
to the first visible point. The stock tooltip identifies the series. Use
`cui_bridge_plot_set_series_tooltip_v1` for a custom builder with the
current point, keys and borrowed series label.

For a legend, map a Checkbox change to
`cui_bridge_plot_set_series_visible_v1(app, plot, key, checked)`. Hiding
keeps the series data and domains, and removes its marks and browsing
targets on the next paint. The runnable
[traffic workspace](../bindings/bridge/examples/plot_viewport_workspace.c)
uses an Observed series and a Forecast checkbox. Run
`./build/bridge_plot_viewport_example --categories --series` for its
headless exercise, or add `--native /path/to/font.ttf` to open the app.

### Group or stack retained bars

After you configure a viewport, use `cui_bridge_plot_set_bar_layout_v1` to
arrange its [keyed Bar series](#combine-series-in-one-retained-plot).

```c
#include <cui/cui_bridge_plot.h>

cui_bridge_status arrange_request_bars(cui_bridge_app *app, cui_bridge_node plot,
                                      bool stacked) {
    const cui_bridge_plot_bar_layout_v1 layout = {
        .struct_size = sizeof layout,
        .schema_version = 1,
        .mode = stacked ? CUI_BRIDGE_PLOT_BARS_STACKED_V1
                        : CUI_BRIDGE_PLOT_BARS_GROUPED_V1,
        .gap_fraction = .2f,
    };
    return cui_bridge_plot_set_bar_layout_v1(app, plot, &layout);
}
```

- **Grouped** divides the configured thickness into lanes in series order,
  along the increasing cross axis. Each lane leaves its configured gap before
  viewport clipping. A missing sample leaves its lane empty. Hiding a series
  gives the remaining series more room. One visible series uses the whole width.
- **Stacked** draws signed contributions from a common baseline, in series
  order at each exact cross-axis coordinate. Missing or hidden samples contribute
  zero. Each series can supply a coordinate once. Negative contributions can
  overlap earlier segments. The topmost painted segment wins the pick.

Horizontal and vertical bars are arranged independently. Bars of one
orientation share a thickness setting. Use zero to follow the Band width on a
category axis. Stacked bars of one orientation also share a baseline. Log10
scales skip segments whose cumulative endpoints cannot be projected. The app
chooses the axis domain, so allow room for the total heights or widths.

Passing NULL restores the default Overlay mode. The copied layout survives
compatible series and viewport edits. Rejected edits preserve the previous
layout and data. A tooltip or activation reports the original keyed datum
and its raw source coordinates in all three modes.

Run `./build/bridge_plot_viewport_example --categories --grouped` or
`./build/bridge_plot_viewport_example --categories --stacked`. Each example
uses the forecast Checkbox, current hover targets and typed picks.
Add `--native /path/to/font.ttf` to run a native window. Retained series and
bar arrangements are available in C.

### Show details for a point in retained C

To show a point's coordinates when the mouse or pen passes over it, set a
hover radius in logical pixels after configuring the viewport.

```c
cui_bridge_status status = cui_bridge_plot_set_hover_radius_v1(app, plot, 9);
```

The nearest visible point gets a marker and a coordinate badge if there is
room. On a tie the last painted point wins. The marker and badge stay inside
the visible data rectangle and follow the current projection through resize,
pan, zoom and data updates. Hover leaves the app's selection and input alone,
and hides during pointer capture. Touch uses the usual pan, pinch and tap
interactions. Set the radius to zero to turn hover off. The
[request activity example](../bindings/bridge/examples/plot_viewport_workspace.c)
enables hover and point picking independently.

Use `cui_bridge_plot_capture_activation_v1(app, plot, 9)` to pick the
nearest point within nine logical pixels. Pass zero to turn capture off.
Samples inside both plotted domains are eligible, including when a Line or Area
hides its dots. If two samples are equally close, the later source point wins.
With bars, the visible rectangle is the target.
Both the primary press and release must match the same mark. The viewport
first handles navigation, so a claimed drag or pinch adds no activation.

Use one collection poll for Plot and the app's other queued controls. Poll
after a step with `CUI_BRIDGE_COLLECTION_PLOT_ACTIVATION_V2`. Read
`record.notification.payload.plot_activation` for the copied X and Y values,
original point index and input evidence. The notification contains the
originating Plot handle and event frame. The point index identifies the data
array in the last successful Plot presentation. Use the copied values if that
array has changed. The poll needs a one-byte or larger text buffer under the
normal FIFO rules. Plot point records carry empty text.

A pointer activation describes what the user saw before that step's zoom,
resize or point replacement. Reset, reconfiguration, changes to the pick
radius, and re-enabling a disabled Plot require a fresh presentation.
Omitted or inert Plot instances and failed presentations cannot provide
fresh input geometry. Delayed polls retain the captured coordinates while
the origin node exists. Queue capacity and older polling behavior follow
the shared [notification contract](BRIDGE_NOTIFICATIONS.md). Picking leaves
the event unconsumed. Capture allocates one snapshot for up to 256 points
when enabled. Each activation uses an existing queue slot. The app owns any
resulting selection or details state.

### Customize the retained pointer tooltip

Keep the hover radius enabled and register a builder with
`cui_bridge_plot_set_tooltip_v1` from `cui/cui_bridge_plot.h`. Plot and Chart
share the copying title and row helpers. Here the Plot's Y axis contains
request counts.

```c
#include <cui/cui_bridge_plot.h>
#include <stdio.h>
#include <string.h>

static bool format_requests(const cui_bridge_plot_tooltip_info_v1 *hit,
                            cui_chart_tooltip_builder *builder, void *user) {
    (void)user;
    char value[32];
    snprintf(value, sizeof value, "%.0f", hit->point.y);
    const cui_chart_tooltip_row row = {
        .label = {"Requests", 8},
        .value = {value, strlen(value)},
    };
    return cui_bridge_chart_tooltip_set_title_v1(builder, (cui_str){"Traffic", 7}) &&
           cui_bridge_chart_tooltip_add_row_v1(builder, &row);
}

cui_bridge_status enable_request_tooltip(cui_bridge_app *app, cui_bridge_node plot) {
    const cui_bridge_plot_tooltip_v1 tooltip = {
        .struct_size = sizeof tooltip,
        .schema_version = 1,
        .build = format_requests,
    };
    cui_bridge_status status = cui_bridge_plot_set_hover_radius_v1(app, plot, 9);
    return status == CUI_BRIDGE_OK ? cui_bridge_plot_set_tooltip_v1(app, plot, &tooltip)
                                   : status;
}
```

The builder runs at most once per step for an unobstructed mouse or pen hit.
It receives the current source index, unprojected X and Y, the projected
point in logical window coordinates, and the pointer type. The nearest
point and ties follow the stock hover rules. The result is clipped to the
visible data rectangle. Empty or oversized content leaves only the marker.
Keyboard browsing keeps its standard point readout and semantic description.

Use the optional `style` field for a copied boxed or bare
`cui_chart_tooltip_style`. Style alone keeps the stock coordinate text. A
null or empty descriptor restores the stock badge. Numeric viewport and
point updates preserve the registration. Clearing the viewport frees it.
Keep callback and userdata valid through replacement, clear, node removal
or app destruction. The callback-local builder copies up to 32 rows,
4,096 total UTF-8 bytes, and 1,024 bytes per string. Stack text is safe.
Returning false or exceeding a builder limit fails that step. Use owner
operations between steps. The tooltip takes no focus and creates no events.

The [request activity example](../bindings/bridge/examples/plot_viewport_workspace.c)
uses the callback with point picking and keyboard browsing. Language
builders currently omit the custom tooltip registration.

### Browse points in retained C

After configuring the viewport, call
`cui_bridge_plot_set_point_navigation_v1(app, plot, 1)` to opt into one Tab
stop when the Plot has points. Arrow keys move through source order, including
points outside the visible domains. Home and End jump to the first and last
points. The Plot shows a focus outline and a point readout when space permits.
It also provides a semantic description for the inspected point.

Enter, a completed Space press and targeted Core accessibility Activate use
the same typed poll as mouse, pen and touch picks. Check `source` for the
actual input method. Keyboard and accessibility records use
`CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1` for `pointer_type`. Browsing
consumes the admitted navigation keys. It leaves the domains and app-owned
selection alone. Activation is observational and leaves consumption alone.

Identical point updates preserve the cursor. Changed point data resets the
cursor to the first point and enables its activation after a successful
presentation. Pointer picks still use the earlier presentation when their
press and release match. Pass zero to disable browsing independently of
pointer picking. The request activity example verifies a pointer pick and
Tab, Right and Enter in its headless mode. Native screen-reader traversal
and language-builder support remain open.

## Gallery interaction

The browser gallery enables navigation and uses the resulting X/Y scales for
the line, area, step, radial, natural, rounded-bar, and dot examples. Its reset
button restores both domains. The demo constrains X to −100..200 with span
10..300 and Y to −5..5 with span .1..10 to remain within the software geometry
budget. These are gallery policies, not limits imposed by the public model.

Browser hosts must preserve input modifiers, send cancellation on unexpected
pointer capture loss, and prevent browser Ctrl-wheel zoom only for a claimed
plot surface. The gallery's Plot-only wheel branch leaves ordinary page wheel
scrolling unchanged, denies modal/disabled claims, and queues a precise
Ctrl-scroll event for authoritative Core dispatch. Touch remains in the shared
Core contact/gesture path. The gallery uses the vertical touch-yield policy
and offers both-axis or horizontal-only pan. A single-finger drag over the
disabled Plot scrolls the page and preserves the Plot domains. Native callers
use the same reducer with adapter input. The SDL_Renderer host forwards the
last modifier snapshot in key-event order, so Shift-drag and Ctrl-wheel reach
the same reducer in a native window. Ctrl keeps wheel axes even when Shift is
held. Focus loss clears the snapshot. If a modifier is already held at focus
gain, the adapter waits for a key event reporting it. Physical touch-device
coverage remains open.

`tests/unit/test_plot.c` checks exact two-axis anchors, pan/pinch composition,
reset, span/domain limits, logarithmic reversed ranges, transactional overflow,
disabled and zero-option behavior, actual Core contact dispatch, mouse capture
cancellation, plain-wheel preservation, and modal rejection.
`tests/integration/test_sdl_plot_gestures.c` sends ordered SDL events through
a hidden native software window. It checks pointer modifiers, anchored
Ctrl-wheel, Shift-drag without activation, focus reset and finger pinch.
`tests/web/test_plot_interactions.py` uses real Chromium mouse input and CDP
touch contacts. It verifies exact projected mouse/touch deltas and wheel anchors,
two-contact pinch, capture loss, cancellation and next tap, disabled behavior,
slow movement through the tap threshold, and changes to painted data for all
seven gallery shapes. `tests/web/test_touch_page_navigation.py` checks that
mobile page scrolling over a disabled Plot, a horizontal-only Plot, and a Plot
at its Y boundary. It also verifies that a partially applied sample stays in
the Plot and that horizontal pan and pinch still work. Configuration inputs
and read-only domain/pixel observations are allowed; component actions do not
invoke exported model reducers. Chromium automation is not physical iOS,
Android, pen, or native touch-device coverage.

Validation of this change: warning-enabled native build; 93/94 existing CTest
checks passed, with the sole failure being the root-owned stale generated
distribution. Plot and styled Plot passed under ASAN/UBSAN (2/2). The strict
new browser suite passed 17/17, and the existing touch suite passed 42/42 while
rendering all 78 stories. The two public API examples above compile in real
C11 contexts with `-Wall -Wextra -Wpedantic -Werror`.

Run the browser regression after building the gallery:

```sh
uv run tests/web/test_plot_interactions.py --directory build/web
```
