# Dialog, AlertDialog, Sheet and composed Popover surfaces

`cui_surface.h` adds application-owned surface state, drawing-free reducers and paired styled composition. A surface ID and its derived close, confirm, cancel and title IDs must be unique within the UI. Applications call `cui_surface_open` with a valid trigger, submit open surfaces every frame, and consume explicit outcomes with `cui_surface_take_result`. `cui_surface_request_close` queues a programmatic close safely between frames and applies the decision policy once on the next submission. `on_close` runs after state changes and focus handling, including direct child-action closure. Call `cui_surface_close` during an active frame; if begin succeeded, its matching end remains required even after closing from a child action.

Dialogs, alerts and default Sheets trap focus. Sheets can also be mounted as nonmodal inspectors. Popovers are nonmodal by default, with an explicit modal option. Already-consumed events cannot dismiss or resize a surface. Escape and outside primary pointer presses can dismiss a modal surface, and the options disable either policy independently. Alerts suppress outside dismissal and their header close button by default. A decision callback can reject confirm, cancel or close before state changes. Closing withdraws current scoped semantics and restores an enabled trigger where applicable, including when a nested dialog closes back into its parent.

`cui_popover_begin_with_outside_focus` and `cui_base_surface_begin_with_outside_focus`
accept `CUI_POPOVER_OUTSIDE_FOCUS_KEEP_POINTER` for nonmodal Popovers. When
an unconsumed outside primary press is accepted for dismissal, the Popover
closes and `on_close` observes the focus Core already resolved from input.
A clicked control can keep both its focus and activation. This also preserves
cleared focus when the press lands in blank space. The policy leaves input
consumption, veto, result and callback timing alone. Escape, modal dismissal,
child actions and programmatic close use ordinary trigger restoration.
See [Popover anchors](POPOVER_ANCHORS.md#keyboard-focus-and-the-trigger).

Use `cui_popover_begin_controlled_v1` when an application model owns the open
state and needs to approve typed dismissal requests. [Controlled Popover guide](POPOVER_ANCHORS.md#control-open-state-in-c)

Custom triggers can use `cui_popover_take_secondary_press` after they submit
an enabled interactive ID. Apply your chosen open or request-close action
before composing the Popover. [Right-click trigger](POPOVER_ANCHORS.md#right-click-trigger)

The styled begin/end accepts arbitrary CUI children. `cui_surface_footer_begin` ends the body and opens a fixed footer row, keeping its controls visible even when the body contains oversized content; the regular surface end closes that footer. The body measures its own content through completed-layout bounds tracking, routes wheel events to its clipped viewport and clamps retained scroll when content shrinks. Changed geometry schedules correction frames and unchanged surfaces return to idle. Custom base layouts use parts 6/7 for the viewport/content and submit body semantics with `cui_base_surface_submit_body`. It draws a backdrop, title, optional description, close button and clipped body as viewport portals. `cui_alert_dialog` composes destructive confirm and outline cancel buttons. Alert title, description and actions share one vertically centered content block when it fits the panel. Overflowing alert content switches to a clipped, scrollable layout starting at the top, so the full content remains reachable. Each alert has an alertdialog semantic role; other surfaces use dialog, with a copied description and stable title relationship. A caller can compose its own alert actions using the documented derived IDs. Results persist until consumed or the surface is opened again.

Dialog dimensions clamp within an explicit viewport and optional uniform margin. Sheets support left, right, top and bottom placement with explicit width/height. Their inner edge has a captured pointer resize control, directional arrow sizing, Home/End limits and semantic size/range. Resize is enabled by default; options disable it or configure minimum/maximum extents. The application-owned `sheet_size` retains user sizing; set it to zero to return to option sizing. `cui_surface_current_geometry` includes that retained size. Custom base-only layouts submit the resize semantic inside its own box using `cui_base_surface_submit_resize`; the helper draws nothing. Popovers use the existing side-based flip/clamp popup geometry. For manually submitted nested surfaces, use distinct IDs and increasing layers. Styled Root manages layers for its dialog stack.

A consumed pointer release ends the Sheet drag without applying its final
coordinates. If a submitted Sheet no longer owns pointer capture, it clears its
drag state and preserves the last applied size. This also applies to a Sheet
that was omitted and then submitted again. A fixed effective resize range,
including one caused by a smaller viewport, ends any drag and disables pointer
and keyboard resizing. The panel can clamp to the available size while retaining
the saved user size. It uses that size again once the range allows it. A new
press begins a fresh resize.

### Resize a Sheet with assistive technology

Styled C, including Root-managed and retained C Sheets, exposes its resize
handle as a Slider. On Linux with the [numeric accessibility adapter](NATIVE_ACCESSIBILITY.md#numeric-slider-actions),
Set Current Value changes the Sheet's width or height in logical pixels. It
applies at the request's position in the frame's input order. Values clamp to
the current range and preserve focus. A live pointer drag owns sizing until it
ends. A fixed range, hidden handle or blocked scope leaves the saved size in
place. Close decisions see any earlier applied size. The existing close
result and completion callback keep their behavior.

The browser gallery exposes the managed handle as an HTML range control in
its accessibility tree. Its input events queue a Set Value request for the
same CUI handle and the control reflects the next applied frame. The canvas
keeps the normal keyboard order and resize keys. Headless Chromium checks
the accessible ranges for both axes and exercises the DOM input boundary.
Custom Base layouts using `cui_base_surface_submit_resize` support keyboard
resize. Physical screen-reader acceptance remains open.

`test_surface` exercises actual styled confirmation buttons, rejected acceptance, pointer cancellation, all four themes, all four sheet edges, header close, Escape, outside dismissal, nested focus isolation/restoration and portal escape from an ancestor clip. The same behavior fixtures also run as `surface_base_only`, linking only core, models, overlay and surface base sources. Those fixtures emit only their own clipping commands, demonstrating no theme or component dependency in surface behavior.

This is partial GPUI Kit 0.7.1 parity. Composed Dialog and AlertDialog accept a custom or clear modal backdrop. Remaining scope includes animated transitions and host lifecycle coverage. Composed Dialog and AlertDialog scroll the Body to reveal a newly focused child while keeping the Footer fixed. Popover supports both legacy flip placement and explicit anchor/offset/arrow placement. Native platform accessibility and IME behavior remain separate unfinished requirements.

For a child such as a command palette that handles Escape first, set `no_escape_dismiss` on its surface. Let the child consume Escape while clearing its query; on its empty-query cancel callback, call `cui_surface_request_close`. The next submission applies the decision callback and restores focus before registering modal content. Begin-phase dismissal cannot inspect event consumption that occurs later in child rendering.

An embedded TextView keeps Escape while the focused document has a selection.
After it clears the selection, a fresh Escape reaches the surface through the
usual dismissal policy. [TextView focus and shared selection](TEXT_VIEW.md#escape-inside-a-surface)

## Sheet motion

Set `options.sheet_animation_seconds = 0.22f` to slide a sheet in and out from its configured edge. The default zero keeps immediate behavior. Motion reads `cui_frame_time(ui)`, which advances from the delta passed to `cui_begin_frame`; continue scheduling invalidated frames. `cui_surface_current_geometry` reports the moving bounds. Resize controls appear once entry completes.

With animation enabled, closing keeps the Sheet mounted during exit. A modal
Sheet consumes frame input. A nonmodal inspector limits this to input owned by
its panel. Focus handling, `on_close` and result delivery happen at completion.
`state.sheet_closing` exposes this phase to application composition. Calling
open during exit reverses toward the open position. Pass
`options.reduced_motion = true` to snap directly to the destination. Changing
it during exit completes the close in the next submitted frame. Duration is
finite, positive and capped at ten seconds. Invalid values disable animation.
Dialog, AlertDialog and Popover keep their immediate close behavior.

### Style a Sheet panel and backdrop

Use `cui_sheet_begin_v1` with the same Sheet state and Surface options.
Choose fields to refine and pair a successful call with `cui_surface_end`.

```c
cui_sheet_style_v1 style = {
    .fields = CUI_SHEET_STYLE_BACKGROUND_V1 | CUI_SHEET_STYLE_FOREGROUND_V1 |
              CUI_SHEET_STYLE_PADDING_V1 | CUI_SHEET_STYLE_BACKDROP_V1,
    .background = theme.accent,
    .foreground = theme.accent_foreground,
    .padding = 24,
    .backdrop = {16, 27, 46, 120},
};
if (cui_sheet_begin_v1(ui, &theme, &sheet, cui_string("View preferences"),
                       cui_string(""), options, style)) {
    cui_label(ui, &theme, cui_string("Workspace appearance"));
    cui_surface_end(ui);
}
```

Inactive fields inherit Surface defaults. The foreground sets the heading
color and the scoped default for controls such as Label. The description
uses the theme's muted color, and explicitly styled child controls keep their
colors. Padding changes the body's available width in the current frame.
Gap applies to the panel, header and body layout. Use `cui_surface_footer_begin`
to compose a fixed footer with the theme's footer gap.

With the backdrop field selected, set its alpha to zero for a clear backdrop.
The modal Sheet owns focus and honors `no_outside_dismiss`. To add drop
or inset shadows, target `sheet.overlay.id` with the ordinary
`cui_element_set_box_shadows` API after a successful begin. Match the caster's
corner radii to the panel radius. [Shadow guide](DROP_SHADOW.md)

### Reflow a Sheet heading with scoped typography

Set box typography around Sheet submission. The built-in title and description
wrap at the panel's current inner width. Close keeps a separate lane even as the
title wraps. The body lays out below the text in the same frame, and a fixed
footer stays at the trailing edge.

```c
/* options contains the current viewport and the retained Sheet state is open. */
cui_begin_box(ui, 0, (cui_box){0});
cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
    .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_FAMILY |
              CUI_TEXT_DEFAULT_LINE_HEIGHT,
    .font_size = 20,
    .style = {.family = serif_family}, /* Register the family with your host. */
    .line_height = 29,
});
if (cui_sheet_present_v1(ui, &theme, &sheet, cui_string("Workspace settings"),
                         cui_string("Review notification channels."), options,
                         (cui_sheet_presentation_v1){0})) {
    draw_preferences(ui, &theme, draft);
    cui_surface_end(ui);
}
cui_end_box(ui);
```

The built-in title uses 110% of the scoped size and the panel foreground.
The description uses the scoped size and the theme's muted color. A custom
header callback supplies its own title and layout. Retained C can set the
same typography on the parent Row or Column with `cui_bridge_set_text_defaults_v2`.
The simpler Styled Dialog, AlertDialog and Popover entry points share this
presentation. The intrinsic Dialog composition API has its own slot sizing.
The Sheet gallery demonstrates the wrapped heading under **Larger type**.

### Reserve space for window chrome

Use logical insets when the panel needs to fit below a title bar or inside a
padded workspace. Pass the full viewport as usual. The panel, resize handle and
resize range use the inset area. Backdrop paint and modal dismissal continue
to cover the original viewport.

```c
cui_sheet_presentation_v1 presentation = {
    .insets = {.top = 48, .right = 12},
};
if (cui_sheet_present_v1(ui, &theme, &sheet, cui_string("Inspector"),
                          (cui_str){0}, options, presentation)) {
    cui_label(ui, &theme, cui_string("Workspace preferences"));
    cui_surface_end(ui);
}
```

The four distances default to zero. The existing uniform `options.margin`
applies inside the inset area. If an opposing pair is too large for a resized
viewport, both distances shrink proportionally to leave one logical pixel
of space, or the entire extent for a subpixel viewport. Motion still enters
and exits through the selected edge and can pass through the reserved space.
When composing a Base-only Sheet, use `cui_sheet_inset_viewport_v1` to resolve
the viewport before geometry, reduction and resize submission.

### Keep the workspace active behind an inspector

Use `cui_sheet_present_nonmodal_v1` in the usual begin/end pair. The inspector
stays open on outside presses, leaves the workspace interactive and paints
without a backdrop. Its panel covers underlying pointer targets. Tab follows
the surrounding scope. Escape uses the existing Surface routing and respects
`no_escape_dismiss`. Use the same entry point throughout an open lifetime.
Base-only apps use `cui_base_sheet_begin_nonmodal_v1` and compose the panel
under its named overlay ID.

On close, focus returns to the trigger if it was within the inspector.
An already focused workspace control keeps focus. During exit motion, held
input and activations owned by the panel are discarded. Workspace controls
can still receive their events, and the Sheet reports completion after exit.

In retained C, set `CUI_BRIDGE_SHEET_NONMODAL_V1` in the existing configuration
while closed. Use ordinary child Clicks and the completed Sheet Close.

```c
const cui_bridge_sheet_config_v1 inspector = {
    .edge = CUI_BRIDGE_SHEET_RIGHT_V1,
    .flags = CUI_BRIDGE_SHEET_NONMODAL_V1,
    .thickness = 300,
    .animation_seconds = .2f,
};
cui_bridge_status status =
    cui_bridge_sheet_configure_v1(app, sheet, sizeof inspector, &inspector);
```

### Keep keyboard focus in an inspector

Use `CUI_SHEET_INPUT_TRAPPED_FOCUS_V1` when a Sheet should keep keyboard
input inside while leaving workspace pointer actions available. Tab and
Shift+Tab wrap inside the Sheet. Escape can dismiss it, and an eligible
opener regains focus after close. Keep the same policy for its entire open
lifetime. Provide a usable close control if you disable Escape.

An outside button can still activate without taking focus from a Sheet
field. Outside presses leave the Sheet open. Wheel and touch panning reach
uncovered workspace viewports and respect the Sheet panel where it overlaps
them. The mixed policy omits the backdrop. During exit, the Sheet discards its
own pending interactions and the workspace continues to receive outside
actions. Accessibility Focus stays within the trap. Targeted outside
activation and value actions can still reach eligible controls.

```c
#include "cui/cui_components.h"

void draw_inspector(cui_context *ui, const cui_theme *theme,
                    cui_surface_state *sheet, cui_surface_options options,
                    bool *show_details) {
    const cui_sheet_composition_v2 composition = {
        .input = CUI_SHEET_INPUT_TRAPPED_FOCUS_V1,
    };
    if (cui_sheet_begin_composed_v2(ui, theme, sheet, cui_string("Inspector"),
                                   (cui_str){0}, options, composition)) {
        cui_checkbox(ui, cui_id_from(ui, "show-details"), theme,
                     cui_string("Show details"), show_details, false);
        cui_surface_end(ui);
    }
}
```

Base-only code calls `cui_base_sheet_begin_with_input_v1` with that policy
and places the panel at its named overlay ID. In retained C, pass
`CUI_BRIDGE_SHEET_TRAP_FOCUS_V1` to `cui_bridge_sheet_configure_v1` while the
Sheet is closed. Choose at most one of the two nonmodal flags. Child events
and the completed Close use their ordinary typed paths.

The retained example offers a Refresh activity button behind its preferences
drawer. Run the keyboard-trapping version with a compatible native C build.
[Example source](../bindings/bridge/examples/sheet_drawer.c)

```sh
cmake --build build --target bridge_sheet_drawer_example
python scripts/test_local.py --build-dir build -R '^bridge_sheet_trapped_focus_example$'
./build/bridge_sheet_drawer_example --trap-focus --native /path/to/font.ttf
```

Styled Root can mount the same policy with `cui_root_sheet_open_composed_v2`.
In the Sheet gallery, select **Inspector with trapped focus**, open the
settings Sheet and try **Show project IDs** outside it. Tab keeps cycling in
the Sheet and Escape restores the opener. The browser exposes the Sheet as a
dialog and keeps outside accessibility actions available. Dedicated
foreign-language authoring and physical assistive-technology checks remain open.
[Root guide](ROOT.md#mount-a-composed-sheet)

### Reveal focus in a scrolling Sheet

Tab, Shift+Tab, accessibility Focus and `cui_focus` bring a newly focused
body control into view, using the last completed body geometry. The heading
and footer stay fixed. A nested scroller owns its own offset. The Sheet moves
only its body to reach the nested viewport. Wheel and scrollbar scrolling
continue to work while the same control keeps focus.

This applies with all three Sheet input modes in immediate and retained C,
Styled Root and the gallery. The Base route uses
`cui_base_surface_submit_body` inside the clipped part 6 viewport, with
scrolling children under part 7. The first opening can take an additional
frame to measure the body. A programmatic focus change submitted after the
Body begins is revealed on the following frame. The geometry follows the
last completed layout when content moves in the same frame.

### Scroll to a Sheet control without focusing it

In Styled C, queue `CUI_ACCESSIBILITY_SCROLL_INTO_VIEW` on a mounted body
control after the Sheet has measured its scrolling content. The same action
works in Root-managed and retained C Sheets. It keeps the fixed header and
footer in place and works with hidden scrollbars. Manually painted Base Sheets
support keyboard focus reveal through `cui_base_surface_submit_body`.

```c
/* After end_frame, use the ID of a mounted control in the Sheet's body. */
bool queued = cui_queue_accessibility_scroll_into_view_v1(
    ui, delivery_preferences, CUI_ACCESSIBILITY_SCROLL_TOP_EDGE);
```

The request resolves against the completed action frame and applies on the
next submission. From the optional Linux provider, AT-SPI Component ScrollTo
uses the same path. [Action contract](ACCESSIBILITY_ACTIONS.md#scroll-into-view)

### Compose a fixed Sheet header

Use `cui_sheet_begin_composed_v1` to supply a renderer for the visible
title lane. The callback runs once within a successful begin, before the
scrolling body. The callback and userdata are borrowed through that call.
Submit ordinary layout and controls in it. The title argument names the
dialog for assistive technology and defaults to `"Sheet"` when empty.
The built-in Close and optional description stay in their usual positions.
Pair a successful begin with `cui_surface_end`.

```c
typedef struct {
    bool saved, draft;
} workspace_preferences;

static void settings_header(cui_context *ui, const cui_theme *theme, void *user) {
    workspace_preferences *preferences = user;
    cui_begin_box(ui, 0, (cui_box){.row = true, .align_y = CUI_ALIGN_CENTER, .gap = 8});
    cui_label(ui, theme, cui_string("Preferences"));
    if (cui_button(ui, cui_id_from(ui, "reset"), theme, cui_string("Reset"), false))
        preferences->draft = preferences->saved;
    cui_end_box(ui);
}

void draw_sheet(cui_context *ui, const cui_theme *theme, cui_surface_state *sheet,
                cui_surface_options options, workspace_preferences *preferences) {
    cui_sheet_composition_v1 composition = {
        .header = settings_header,
        .header_user = preferences,
    };
    if (cui_sheet_begin_composed_v1(ui, theme, sheet, cui_string("Workspace settings"),
                                    (cui_str){0}, options, composition)) {
        cui_checkbox(ui, cui_id_from(ui, "updates"), theme, cui_string("Automatic updates"),
                     &preferences->draft, false);
        cui_surface_end(ui);
    }
}
```

Set `composition.presentation` for panel style and viewport insets and
`composition.nonmodal` for a persistent inspector. Keep the modality
consistent through an open lifetime. Leave the renderer empty to draw the
ordinary title. For automatic mounting and a fixed footer callback in styled
Root, use [Root's composed Sheet](ROOT.md#mount-a-composed-sheet).

### Configure a retained Sheet in C

Create a `CUI_BRIDGE_SHEET` with normal child controls. Configure it while
closed, then call `cui_bridge_set_open(app, sheet, 1)` from the owner's action.

```c
const cui_bridge_sheet_config_v1 drawer = {
    .edge = CUI_BRIDGE_SHEET_RIGHT_V1,
    .thickness = 300,
    .animation_seconds = .2f,
};
cui_bridge_status status =
    cui_bridge_sheet_configure_v1(app, sheet, sizeof drawer, &drawer);
```

Thickness is width on the left and right edges and height on the top and
bottom edges. The viewport limits the actual thickness. Zero uses the default
350-pixel width or 260-pixel height. Use the flags for a fixed-size drawer, a
custom close control, separate Escape and outside-dismiss policies, or
app-selected reduced motion. The bridge copies the options. Passing zero
and `NULL` restores the default immediate left-edge Sheet. Successful
configuration or reset discards the previous drag size.

Use `cui_bridge_sheet_set_style_v1` to copy a `cui_bridge_sheet_style_v1`
with RGBA colors in `0xRRGGBBAA` order. It can change between steps while the
Sheet is open. `(0, NULL)` restores the theme defaults. Use the conditional
`CUI_BRIDGE_SHADOW_POPUP` target to style the panel's shadow separately.
Use `cui_bridge_sheet_set_insets_v1` to copy logical per-edge distances and
`(0, NULL)` to reset them. Change them between steps, including while open.
The previous drag size is preserved and clamped to the current resize range.

Use `cui_bridge_set_open(app, sheet, 0)` to request close. `get_open` remains
true through any exit animation. Poll `CUI_BRIDGE_EVENT_CLOSE` with
`cui_bridge_poll_event_ex` after a step to observe the completed close. The
queued result has the usual `CUI_BRIDGE_SURFACE_*` value. The extended options
are available in retained C. The five language builders support their
existing default Sheet and queued Close result.

#### Add a title and controls to the fixed header

Create one optional Header Row with `cui_bridge_sheet_header_create_v1`.
Its children replace the visual title and appear before the built-in Close
and the scrolling body. Set the Sheet text independently for the dialog's
accessible name. An empty Header Row falls back to the text title. Header
Buttons queue their own Click. Removing the Row removes its children with
ordinary handle invalidation.

```c
cui_bridge_node header, label;
cui_bridge_status status =
    cui_bridge_sheet_header_create_v1(app, sheet, "heading", &header);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_node_create(app, header, CUI_BRIDGE_LABEL, "title", &label);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_text(app, label, "Appearance");
```

#### Keep Sheet actions visible while the body scrolls

Create one optional Footer Row and parent the action controls to it. Keep
form fields and other scrolling content as direct Sheet children. The Footer
is submitted after the body and sits at the bottom of the panel regardless of
creation order. An empty Footer takes no layout space.

```c
cui_bridge_node footer, apply;
cui_bridge_status status =
    cui_bridge_sheet_footer_create_v1(app, sheet, "actions", &footer);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_node_create(app, footer, CUI_BRIDGE_BUTTON, "apply", &apply);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_text(app, apply, "Apply changes");
```

The Button queues its ordinary Click under its own handle. Handle it after
`cui_bridge_step`, validate or save the draft, and request close if appropriate.
With motion enabled, the Sheet queues its own Close when the exit completes.
Remove the Footer with `cui_bridge_node_remove` to remove its descendants.
The Footer uses ordinary retained node limits and is currently exposed in C.
Select, Combobox, Menu and DropdownButton can also live in the Header or
Footer and keep their ordinary events. Their popups and the DatePicker,
DateTimePicker and palette ColorPicker popups close when the Sheet starts
exiting. The popups stay closed throughout the exit, including when the
application requests that a nested picker open during the animation.
Reopening the Sheet preserves the controls' values.
Closing a retained Sheet also retires nested Dialog, AlertDialog and Sheet
surfaces from the beginning of exit. Reversing the animation keeps those
children closed until the application opens them again. A retired child
Sheet keeps its last user-resized thickness.
Removing the Sheet node returns focus to its eligible opener when the Sheet
owned focus, including in trapped-keyboard mode.
[Nested retained surfaces](DIALOG_COMPOSITION.md#close-a-hierarchy-of-retained-surfaces) ·
[Focus after removal](DIALOG_COMPOSITION.md#restore-focus-after-removing-a-retained-surface)
In immediate C, call `cui_surface_footer_begin` once after submitting the body,
then submit actions and end the Surface.

The [workspace drawer](../bindings/bridge/examples/sheet_drawer.c) opens from
a Button, leaves room for window chrome, and places Reset and Apply in
fixed rows around a checkbox preference. Build and run its headless interaction check
from the repository root.

```sh
cmake --build build --target bridge_sheet_drawer_example
python scripts/test_local.py --build-dir build -R '^bridge_sheet_drawer_example$'
```

To use the interactive app, build with SDL bridge support and run
`./build/bridge_sheet_drawer_example --native /path/to/font.ttf`.

#### Disable a fixed Sheet row

Use `cui_bridge_set_disabled` on the Header or Footer handle between steps.
The row keeps its layout and values while its descendants become inert. Its
open popups and nested surfaces retire silently on the next step. The other
row and the scrolling body stay available, and the Sheet keeps its normal
close policy. Re-enabling the row restores its controls with their values.
The app can reopen a nested surface explicitly if needed.

The workspace drawer disables Apply and Discard until the draft differs
from the saved setting. Use the same rule after each edit or reset.

```c
uint32_t draft;
cui_bridge_status status = cui_bridge_get_checked(app, compact_checkbox, &draft);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_disabled(app, footer, draft == saved_compact);
```

This works in retained C through the existing setter. The language builders
use their existing Sheet and do not author the named Header or Footer.

#### Keep a draft open on a dismissal request

Set `CUI_BRIDGE_SHEET_DISMISS_REQUESTS_V1` in the Sheet config before
opening. Close, Escape and a modal backdrop press can now queue a request
while the Sheet stays open. A nonmodal inspector still lets the workspace
receive pointer input outside the panel.

```c
const cui_bridge_sheet_config_v1 config = {
    .edge = CUI_BRIDGE_SHEET_RIGHT_V1,
    .flags = CUI_BRIDGE_SHEET_DISMISS_REQUESTS_V1,
    .thickness = 320,
    .animation_seconds = 0.2f,
};
cui_bridge_status status = cui_bridge_sheet_configure_v1(app, sheet, sizeof config, &config);
```

Drain `cui_bridge_poll_collection_notification_v2` after each step and
include the `CUI_BRIDGE_COLLECTION_SHEET_DISMISS_V2` capability. Find
`CUI_BRIDGE_PAYLOAD_SHEET_DISMISS` in the notification and read
`payload.sheet_dismiss` for the proposed result and cause. A request can
include the input source and frame-local index. The app can leave an
unsaved draft open, or use `cui_bridge_sheet_close_v1` to schedule its
chosen result.

Footer Buttons still send ordinary Click. When Apply saves a valid draft,
call `cui_bridge_sheet_close_v1(app, sheet, CUI_BRIDGE_SURFACE_ACCEPTED)`.
For Discard, restore the draft and schedule `CUI_BRIDGE_SURFACE_CANCELLED`.
Read the completed Close separately, once motion finishes. Reopening
during exit cancels that completion.

The workspace drawer above exercises Escape with an unsaved draft,
Discard, and Apply. This C API can be combined with the existing Header,
Footer, insets and style. Python, JavaScript, TypeScript, Go and Rust keep
their existing Sheet helpers and completed Close.
[Wire contract](BRIDGE_VALUE_NOTIFICATIONS.md#retained-sheet-dismissal-proposals)

AlertDialog with unspecified/nonpositive finite height fits its measured title,
wrapped description and action row plus theme padding. The first frame measures
content; the next invalidated frame settles its height. Viewport margins still
cap the dialog, and overflowing content remains scrollable. Explicit positive
heights retain the fixed viewport contract. Resize, font or content changes can
require another measured frame.

## Independent Popover geometry

`cui_popover_position_resolve` calculates an anchor-mode rectangle without opening
a surface or modifying state. It supports eight anchors named for the popup's
own edge, signed explicit offsets, nonzero viewport origins and no-flip/no-shrink
clamping. Set `reference_rem` from application root sizing; zero selects 16 logical
pixels. The default gap is one quarter rem; enabling the arrow adds three eighths
rem. `cui_popover_arrow_resolve` calculates the triangle and border join patch for
the final clamped rectangle. Read `cui_surface.h` for finite-input, overflow and
output-preservation rules. Geometry remains fractional; host pixel snapping is
separate.

Use `cui_popover_begin` to apply this positioning and paint an optional arrow,
then balance a successful begin with `cui_surface_end`. Existing
`cui_surface_begin` retains legacy placement. See [Popover anchors](POPOVER_ANCHORS.md)
for ownership, failure, rendering and adapter limits. SDL3 and browser mesh adapters have bounded analytic coverage; exact
reference raster antialiasing remains unfinished. This is scoped C support, not
complete family or language-builder parity.

## Additive intrinsic Dialog composition

The separate C Base/Styled six-slot route is documented in
[DIALOG_COMPOSITION.md](DIALOG_COMPOSITION.md). It resolves current-frame
intrinsic sizing, independent Header/Title/Description, Content/Body allocation
and Footer ownership using Core layout V2. The legacy helpers documented above
keep their fixed or previous-measurement behavior. Retain the new layout storage
through end_frame and use its open helper for each new lifetime. The first
composed frame drops previous scoped activations and captures, including held
mouse, touch and Space. [Styled Root](ROOT.md#mount-a-composed-dialog-or-alertdialog)
can mount the six-slot surface automatically. The [retained C bridge](DIALOG_COMPOSITION.md#compose-a-retained-c-dialog)
and all five language builders expose named child containers and queued typed
close results. Native window-service integration remains open.
