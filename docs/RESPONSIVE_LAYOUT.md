# Responsive containers

Use `cui/cui_responsive.h` to make layout decisions from a container's current
logical width. Named mobile-first breakpoints resemble familiar utility-class
systems: BASE, SM (640), MD (768), LG (1024), XL (1280), and 2XL (1536).
This header-only utility needs no backend, allocation, or additional library.
Like Tailwind's `md:` and `lg:` variants, `at_least(query, MD/LG)` applies a
policy at that width and above. BASE is the unprefixed/mobile policy. Unlike a
global browser viewport query, each query uses the logical width you pass: the
window, a sidebar, or the remaining main-content area. C layout properties remain
normal designated initializers; no class strings or generated styles are needed.

```c
#include "cui/cui_responsive.h"

/* Product-specific tokens. Keep them ordered; units are logical pixels. */
const cui_breakpoints app_breakpoints = {
    .sm = 560, .md = 720, .lg = 1000, .xl = 1280, .xxl = 1536
};
cui_responsive container = cui_responsive_query(available_width, &app_breakpoints);
bool persistent_nav = cui_responsive_at_least(container, CUI_BREAKPOINT_LG);
/* Selector order: query, breakpoint, base value, expanded value. */
float padding = cui_responsive_value(container, CUI_BREAKPOINT_MD, 12, 24);

cui_begin_box(ui, 100, (cui_box){.width = -1, .row = persistent_nav, .gap = 12});
if (persistent_nav || app.drawer_open)
    submit_navigation(ui, &app);
submit_main(ui, &app, padding);
cui_end_box(ui);
```

Pass NULL for standard thresholds. `at_least` includes the threshold itself.
Thresholds must be finite, nonnegative, and nondecreasing; equal thresholds skip
intermediate classes. Widths must be finite and nonnegative. Invalid input
returns `valid=false`, width zero, and BASE; **every** `at_least` predicate then
returns false, including BASE. Check `valid` before submitting a container.
`value` chooses its base argument for invalid queries. It does not validate the
two caller-provided values or change their units.

For content constraints, `cui_responsive_fits(query, first_min, second_min, gap)`
answers whether two panes can sit side by side. Query the main area's width after
subtracting sidebar and spacing, rather than reusing the window breakpoint:

```c
cui_responsive main = cui_responsive_query(main_inner_width, NULL);
bool row = cui_responsive_fits(main, 260, 260, 12);
cui_begin_box(ui, 200, (cui_box){.width = -1, .row = row, .gap = 12});
submit_summary(ui);
submit_activity(ui);
cui_end_box(ui);
```

`fits` rejects negative/nonfinite minima and gaps. Its comparisons avoid overflow
when adding large finite dimensions. Breakpoints select policy; normal CUI GROW
(`-1`), explicit dimensions, padding, rows and columns perform layout. Recompute
queries each frame, including when only a nested container changes width. Width
queries do not read a window, multiply by display density, or schedule work.

A pane can use `.width_percent = true` with a fraction of its parent's inner
width. When the chain of percentages leads to an explicit width or the
viewport, [Textarea wrapping](TEXTAREA.md#resize-with-the-container),
[TextView wrapping](TEXT_VIEW.md) and [custom Command row heights](COMMAND.md)
can update in the same frame. For positive widths, keep horizontal row gaps
at zero along that chain and use padding inside panes to space their contents.
If a parent's padding already uses its entire width, percentage children
resolve to zero even in a row with gaps. A growing TextView omits its visible
content at a definite zero width and keeps its document and selected range
for reopening.

For a pane that fills its column up to a maximum, use `.width = -1` and set
`.max_width`. Textarea and Command can measure against that cap as soon as the
parent column's inner width is known and can accommodate it. A grow box with
`.clip = true` also has a resolvable width inside a known, unclipped column
when the box's horizontal padding fits. Put a percentage-width column inside
that clipped box to pass a known width to its contents. When sizing still
depends on later siblings, declare the widths using the helper below if you
need the reflow on the first frame.

The `examples/responsive_dashboard` fixture keeps one `dashboard_app` state while
resizing: navigation stays beside content at LG, becomes a Menu disclosure below
LG, and the cards stack when their minimum widths no longer fit. The disclosure
occupies layout space above the main content, so it cannot overlap active content
beneath it. Hidden navigation is omitted from submission, including its input and
semantics. Closing it keeps page/account state.

The [native starter](NATIVE_APP_STARTER.md#where-to-change-the-app) shows an
overlay variant. At MD and above it uses a persistent Sidebar with a fixed
account footer. Below MD the Menu button opens a modal Sheet with the same
navigation and account actions. Page and edit state stay application-owned
and survive breakpoint changes.

This helper supplies width policies, not CSS media-query or browser-layout parity.
The example and tests cover live container resizing, boundary crossings,
navigation/account callbacks, state preservation, and clicks at removed targets.

## Fixed and flexible columns

Use `cui_responsive_columns` for a row whose children need their widths before
they submit. Declare each column's minimum width and grow weight. The function
reserves the gaps and minima, then distributes extra space in proportion to
the weights. A zero weight makes a column fixed. When every column is fixed,
any extra space stays available.

```c
/* row_width is the current inner width, after any outer padding.
   Keep your text editor and Textarea state across frames. */
const float gap = 12;
const cui_responsive_column columns[] = {
    {.minimum = 240, .grow = 1},
    {.minimum = 180, .grow = 0},
};
float widths[2];
bool beside = cui_responsive_columns(cui_responsive_query(row_width, NULL),
                                     columns, 2, gap, widths);
cui_begin_box(ui, row_id, (cui_box){.width = row_width, .fixed_width = true,
                                     .row = beside, .gap = gap});
cui_textarea(ui, notes_id, &theme, cui_string("Notes"), edit, &notes,
    (cui_textarea_options){.width = beside ? widths[0] : row_width, .auto_grow = true});
cui_begin_box(ui, details_id, (cui_box){.width = beside ? widths[1] : row_width,
                                         .fixed_width = true, .padding = 12});
cui_label(ui, &theme, cui_string("Details"));
cui_end_box(ui);
cui_end_box(ui);
```

This header-only C function writes one width per column into caller-owned
storage. Invalid inputs or a row narrower than its combined gaps and minima
leave the output untouched, so the app can stack the panes or open a drawer.
Use the same gap for the calculation and the row. `cui_box.gap` uses whole
logical units. The widths are available during submission, so Textarea can
wrap and choose its height before the details pane is submitted. When the
field can wait for the final allocation, use
[`cui_textarea_reflow_v1`](TEXTAREA.md#wrap-at-the-width-allocated-by-a-sibling)
with a growing width. The frame keeps folds and inline tokens and places
overlays at the allocated viewport. The Textarea gallery's **With details
panel** example uses this layout beside its fixed-width pane.

## Compose fixed and flexible panes

Include `cui/cui_responsive_panes.h` to submit panes without writing the row and
each column wrapper yourself. Supply the available outer width in logical units,
the gap as whole logical units, and one declaration for each pane. Set a minimum
and a grow weight on each. `cui_responsive_panes` picks a row when the gaps and
minima fit. Otherwise it stacks the panes, allocating the same full width to each.
Keep the pane IDs stable across reflow. Inside a pane you can use `width = -1`
for components that fill their parent, or use the allocated width passed to your
callback. Author padding and background inside the pane.

The presenter accepts one to 32 panes and a positive finite width. Pane IDs and
the group ID must be unique and nonzero. An invalid declaration returns false
before it submits any pane. Call it during normal frame composition. Callbacks
run synchronously in declaration order, with the original input routing. Each
callback balances its own scopes. Descriptors and userdata are borrowed for the
call. The presenter reports declaration and Core errors. Component return values
inside a void pane callback remain the application's responsibility.

The [Command workspace](COMMAND.md#put-a-palette-beside-a-flexible-panel) shows
results and a details pane using the same model at both sizes. For general rows
whose sibling widths depend on intrinsic content submitted later, use the
ordinary box layout and follow the component's width-settling contract.

## Stack retained panes when they no longer fit

Create a Row or Column and put each pane's contents inside a direct Row or
Column child. Once the children exist, give the container its policy.

```c
const cui_bridge_responsive_pane_v1 panes[] = {
    {.pane = navigation, .minimum = 174},
    {.pane = page, .minimum = 340, .grow = 1},
};
cui_bridge_set_gap(app, workspace, 16);
cui_bridge_status status = cui_bridge_set_responsive_panes_v1(app, workspace, panes, 2);
```

At an inner width of 530 logical units or more, navigation stays 174 units
wide and the page receives the remaining width after the gap. Below 530, both
panes fill the available width and stack in child order. Use a growing width
such as `width = -1` on the Textarea inside the page so it can wrap at the
current allocation. Use `cui_bridge_set_visual_size(app, guide, -1, 160)`
for a scrollable TextView that wraps to the page width. Pane handles, control
values and queued event contracts stay the same across the breakpoint. A pane
allocated zero width is omitted from that frame.

The bridge can resolve the current width at the root, in a direct child of
the root Column, in a pane with an explicit allocation, or in another column
whose inner width is already definite. When the surrounding layout still needs
intrinsic measurement, the group stacks at its intrinsic width. Use ordinary
Rows and Columns for the group and its direct panes. Component-managed slots
govern their own layout. The named Body of a retained Dialog or AlertDialog
can use this policy at the dialog's current inner width.
[Responsive dialog Body](DIALOG_COMPOSITION.md#stack-body-panes-when-the-dialog-narrows)
Command Header, Footer and Empty also accept the policy. They size their
panes to the palette's current inner width.
[Responsive palette controls](COMMAND.md#stack-palette-controls-at-narrow-widths)

The setter copies the hints for up to 32 panes. Unlisted panes and new children
start at zero minimum with grow weight one. Clear the policy with
`cui_bridge_set_responsive_panes_v1(app, workspace, NULL, 0)` to restore the
container's original axis.

A fixed minimum works for a tool rail with a predictable width. When the
navigation depends on current content, [let the rail set its own
breakpoint](#fit-retained-panes-to-their-content).

A Tooltip, HoverCard, Dialog, AlertDialog, Sheet or Popover can also be a
direct child. These surfaces float over the layout. They use no pane slot or
gap, so opening a surface leaves the stacking breakpoint unchanged. Give hints
only to the Row and Column panes.

### Set padding and alignment in retained C

Use `cui_bridge_set_container_layout_v1` on an ordinary Row or Column, including
the root. Padding reserves space inside the container. The responsive breakpoint
uses the resulting inner width. Alignment positions children inside that space
when there is room on the chosen physical axis.

```c
const cui_bridge_container_layout_v1 gutters = {
    .struct_size = sizeof gutters,
    .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
    .padding_left = 24, .padding_right = 24,
    .padding_top = 16, .padding_bottom = 16,
};
cui_bridge_status status = cui_bridge_set_container_layout_v1(app, workspace, &gutters);
```

With these root gutters, the numeric example above needs a window width of
578 logical units for the side-by-side layout. Change `align_x` or `align_y`
to `CUI_BRIDGE_CONTAINER_ALIGN_CENTER_V1` or `CUI_BRIDGE_CONTAINER_ALIGN_END_V1`
to align content. Both axes start at the leading edge by default. Padding is
expressed in logical units and truncated to whole units, just like the gap.
If you link the theme library, you can pass a spacing scale value such as
`cui_space(6)` for 24 logical units.

The bridge copies the record. A record with four zero edges removes padding.
Pass NULL to restore start alignment and 16 units on each root edge or zero
padding on an ordinary child. Component-managed slot roots use their own layout.

### Fit retained panes to their content

Use `cui_bridge_set_responsive_panes_v2` with
`CUI_BRIDGE_RESPONSIVE_FIT_CONTENT_V2` on panes that must show their current
contents at natural width while side by side. Unmarked panes use the numeric
minimum and grow weight. For example, give navigation a floor of 174 logical
units and let a 340-unit content pane take the remaining width.

```c
/* navigation and page are existing direct Row or Column children of workspace. */
const cui_bridge_responsive_pane_v2 panes[] = {
    {.pane = navigation, .minimum = 174, .flags = CUI_BRIDGE_RESPONSIVE_FIT_CONTENT_V2},
    {.pane = page, .minimum = 340, .grow = 1},
};
cui_bridge_set_gap(app, workspace, 16);
cui_bridge_status status = cui_bridge_set_responsive_panes_v2(app, workspace, panes, 2);
```

CUI measures a flagged pane using its current padding, fixed widths, supported
children and inherited typography. Changing a Button label or its measured
font changes the breakpoint during the same step. Set a Button's design size
to `CUI_BRIDGE_SIZE_INHERIT` to make its font size follow the surrounding scope.
With `.grow = 0`, the navigation stays
at the greater of its measured width and its numeric floor. If both minima and
the gap exceed the inner width, the panes stack and each takes the full inner
width.

Automatic sizing uses the same measurements as [definite retained
Rows](#fill-the-remaining-width-beside-a-fixed-pane). A fitting Column of
Buttons, Labels and standard choice triggers is a good fit for the policy.
If CUI cannot resolve a flagged pane's preferred width during submission,
the panes stack. Use a numeric minimum for intentionally flexible panes,
custom content or a predictable breakpoint.
CUI measures without submitting the controls. Existing focus, component
values and event queues carry across the layout change.

The setter copies its array. Zero flags select the V1 policy for that pane.
The V1 and V2 setters both replace the entire policy and accept `NULL, 0`
to clear it. This policy is exposed through the retained C interface.

### Size a nested retained container

Set the width of an ordinary child Row or Column to `-1` to grow. For
example, a reading column inside the page can fill its width and give a
TextView a separate typography scope.

```c
cui_bridge_set_visual_size(app, reading, -1, 0);
cui_bridge_set_visual_size(app, guide, -1, 160);
```

Each axis accepts a positive size in logical units, `0` to fit content,
or `-1` to grow. A responsive parent assigns the width of each direct
pane. A responsive group with an explicit width uses that width for its
own breakpoint when its parent leaves the width up to the group. When
a column's width is definite, a growing child container can pass the
width through to descendants in the same frame. The viewport controls
the retained root's size, and components control their own slot roots.

### Fill the remaining width beside a fixed pane

An ordinary definite Row subtracts its horizontal padding, gaps and sibling
widths before submitting its children. Floating surfaces contribute no width or
gap here either, including inside a fitting Row or Column. For example, the
[responsive workspace](../bindings/bridge/examples/responsive_workspace.c)
anchors a Tooltip to the checklist in its fitting quick-tips pane. The guide
beside it reflows to the current width with the Tooltip open or closed.

Growing Rows, Columns, Labels,
TextViews, Settings, Charts, Commands, Empty, Forms, Input, Textarea, InputGroup,
Slider, NumberInput, Progress, Trees, DescriptionLists, Tables, DataTables
and VirtualLists share the remaining width equally. Give each growing component width `-1` to
opt in, using its own layout setter when applicable. A horizontal SliderModel
joins the same split with `CUI_BRIDGE_SLIDER_PARENT` in its configuration.
[SliderModel layout](BRIDGE_SLIDER_MODEL.md#share-width-with-another-pane)
A Stepper in Fill, Wrapped Fill or Centered Fill shares space at width zero.
A positive width reserves space for its lanes.
[Stepper layout](STEPPER_NAVIGATION.md#share-a-retained-row-with-a-stepper)
Fixed-width Rows, Columns, Labels, Commands, Input, Textarea, InputGroup,
Slider, NumberInput and Progress contribute their declared widths. Command and
Progress bars contribute their default width at zero. Input, Textarea and
InputGroup contribute 280 logical pixels at zero. An auto-width NumberInput
contributes 200 logical pixels or the larger width required by its named size.
The Row accounts for a change to the NumberInput's size on the same frame.
OtpInput contributes its current cells and group gaps. Its width follows
the code length and named size on the same frame, including inside a
fitting Column. [OtpInput layout](OTP.md#place-a-verification-code-beside-a-document)
Rating contributes its whole row, including the optional Clear button. The
mark strip uses its configured width or current design size.
[Rating sizes](NUMERIC.md#rating)
An ordinary Slider contributes 260 logical pixels when its width is zero.
A horizontal SliderModel with fixed length contributes that length. A vertical
SliderModel contributes its cross-axis size at the current design size or `rem`.
Form, Tree, Chart, Table and DataTable contribute their default or fixed widths.
TextView also contributes its explicit width or its 360-pixel default, including
inside a fitting Column. [Compare documents](TEXT_VIEW.md#compare-a-draft-with-a-fixed-reference)
Standalone Message and MessageScroller contribute their fixed widths or their
300- and 320-pixel defaults. At width `-1` they share the Row's available
width and reflow built-in text on the resize frame.
[Conversation layout](MESSAGE.md#fit-a-conversation-beside-a-reading-pane)
Resizable accepts width `-1` to share the Row or fill a definite Column, and zero
uses its 420-pixel default. A growing Textarea inside a pane receives the pane's
new width during submission. [Fit a split](RESIZABLE.md#fit-a-split-to-the-current-container)
Dock accepts `-1` on either axis. A growing Dock shares a definite Row with
other growing panes, including a TextView.
[Dock sizing](DOCK.md#fill-the-available-space-in-a-retained-workspace)
VirtualList contributes its fixed width or 300 logical pixels at zero.
[VirtualList layout](VIRTUAL_LIST.md#fit-the-viewport-to-a-retained-pane)
A fixed DescriptionList contributes its declared width. A Chart or DataTable
without a model contributes the width of its placeholder text until data arrives.
A Table using Proportional Overflow contributes the resolved grid width, which
can exceed its declared width.
Avatar contributes its current diameter. Image contributes its explicit width,
its decoded frame width if supplied, or its 64-pixel placeholder width.
Plain Empty contributes its explicit width or fits its title, description
and padding with the current typography. An editor beside it reflows as
soon as the Empty changes width. [Empty typography](EMPTY.md#share-typography-with-an-empty-state)
A catalog Icon follows the current font size unless it has an explicit size.
A configured Icon contributes its resolved layout width, including padding,
borders and constraints. These widths also contribute inside a fitting Column.
Calendar contributes its month grid and theme padding. Ordinary DatePicker
and DateTimePicker contribute their declared trigger width, or 240 logical
pixels at zero. This includes DatePicker with its optional numeric date entry.
A cleanable DatePicker or DateTimePicker reserves a stable width in ordinary
Rows and fitting Columns. Clear is only visible while a date is selected.
[Calendar and picker layout](CALENDAR_PRESENTATION.md#reserve-room-beside-a-reading-pane)
In a definite Column with a filling viewport, Calendar reserves its active
day, month or year grid height. DatePicker and DateTimePicker reserve their
trigger and visible Clear height. Optional numeric date entry also reserves
its field and wrapped validation text.
[Vertical Calendar and picker layout](CALENDAR_PRESENTATION.md#place-date-controls-beside-a-filling-viewport)
Default and localized TimeField fit their segments beside a filling
TextView. Inherited typography participates in both width and height.
[TimeField layout](TIME_FIELD_LOCALIZED.md#place-a-timefield-beside-a-growing-document)
An ordinary ColorPicker contributes its inline control width with theme
padding, or just its trigger width in palette mode. The floating palette
leaves room for the neighboring document at the same width while open.
Both modes also reserve their in-flow height above or below a filling
viewport in a definite Column, including inside an ordinary definite-width Row.
[ColorPicker layout](COLOR_PICKER_POPUP.md#place-a-colorpicker-beside-a-document)
A retained Sidebar contributes its configured width in the expanded state,
or 255 logical pixels at zero. Its collapsed icon rail contributes 48 pixels.
A neighboring growing pane receives the new width when the rail changes.
[Sidebar rail layout](SIDEBAR.md#lay-out-an-account-rail-beside-the-main-pane)
A retained Settings pane with a positive width contributes that width.
Settings with width `-1` uses its share of a definite Row or the inner width
of the root Column to lay out its navigation and fields on the current frame.
[Settings panel layout](SETTINGS.md#fit-settings-to-a-parent-layout)
A fitting Label
contributes its natural width at the current typography. With a configured
paragraph or gradient, this is the width of its widest hard line before
automatic wrapping. This also applies to letter spacing on a provider that
supports it. A standard retained Button contributes the current label width
and its horizontal padding. A named Button size controls those metrics.
A nonwrapping ButtonGroup contributes the widths of its joined segments and
its shell. Vertical groups use the widest segment. Compact groups include
the minimum width set by each segment's current height.
[Joined action example](BUTTON_GROUP.md#fit-joined-actions-beside-a-document)
A retained Toolbar contributes the current width of its passive captions,
standard Buttons, Clipboard triggers and definite-width Inputs, including
the toolbar's padding and gaps.
[Editing tools](TOOLBAR.md#fit-a-toolbar-beside-a-growing-pane)
Clipboard reserves the width of its square trigger at the selected size,
including inside a fitting Column. A document beside it wraps at the current
width during the same step.
[Clipboard in retained C](CLIPBOARD.md#copy-a-workspace-link-in-retained-c)
A GroupBox contributes a fixed width or the current width of its heading
and measurable children, including padding. At width `-1`, it fills a
definite Column or its share of a definite Row. A growing TextView in the
card sees the width after theme padding on the same frame. The title
inherits the enclosing Row or Column typography.
[GroupBox example](CONTENT.md#give-a-groupbox-the-remaining-width)
Accordion and Collapsible use their configured width. A positive width
reserves that space. Set `width = -1` in their disclosure configuration
to share a definite Row or fill a definite Column. The open panels pass
their current width to growing children during resize.
[Disclosure panel layout](BRIDGE_COMPONENTS.md#fit-open-disclosure-panels-to-the-current-width)
Standalone Badge and Tag labels also contribute their current text and insets.
Use them beside a growing document to keep the resize and text wrapping in
the same frame, even when a status label changes.
Checkbox, Switch, Toggle and standalone Radio contribute their label and
control widths. A standalone Radio also contributes its copied Base paint
geometry, including inside a fitting Column. This accounts for style changes
before the growing sibling wraps whenever the controls fit.
Ordinary Select, Menu and DropdownButton contribute their trigger widths.
Select measures its displayed choice or placeholder. Combobox contributes its
explicit query width or the default 280 logical units.
[Choice guide](CHOICE.md#place-a-choice-beside-a-growing-document)
Content-sized Kbd hints and Spinners also reserve their current width.
A keycap contributes its label and padding, subject to any width cap. A
plain typed hint measures the enclosing text style. Spinner contributes
its configured or named indicator size without advancing its animation
during measurement. The runnable workspace places a Tab hint in its Quick
tips column. Keep the hint content-sized when the document takes the
remaining width. A keycap with `CUI_BRIDGE_KBD_STYLE_FILL` needs its own
definite parent width.
[Kbd sizing](KBD.md#fit-the-retained-keycap-to-its-container) ·
[Spinner sizing](SPINNER.md#place-a-spinner-beside-a-growing-pane)

A fitting Row or Column can combine these children, including nested boxes
with their own padding and typography. A growing Command passes
its current content width to the direct growing children of its named slots.
[Command slot layout](COMMAND.md#fit-a-document-inside-a-slot) ·
[InputGroup sizing](FORMS.md#fit-a-retained-inputgroup-to-a-pane) ·
[Progress sizing](PROGRESS.md#fit-a-retained-progress-bar-to-its-pane)

```c
/* guide (TextView) and tips (Column) are direct children of guide_row. */
cui_bridge_set_visual_size(app, guide_row, -1, 0);
cui_bridge_set_gap(app, guide_row, 12);
cui_bridge_set_visual_size(app, tips, 112, 0);
cui_bridge_set_visual_size(app, guide, -1, 160);
```

To compare a draft and a published document, create two TextViews with the
same parent Row. A fixed-width toolbar can sit between them as a Column.

```c
cui_bridge_set_visual_size(app, comparison, -1, 0);
cui_bridge_set_gap(app, comparison, 12);
cui_bridge_set_visual_size(app, draft, -1, 180);
cui_bridge_set_visual_size(app, toolbar, 84, 40);
cui_bridge_set_visual_size(app, published, -1, 180);
```

For a wrapping summary beside a document, make the Label and TextView direct
children of the same growing Row. Both use their new width on the frame that
resizes the Row, and the row height accounts for the summary's new line count.

```c
cui_bridge_set_visual_size(app, overview, -1, 0);
cui_bridge_set_gap(app, overview, 12);
const cui_bridge_label_layout_v1 wrapping_summary = {
    .struct_size = sizeof wrapping_summary,
    .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
    .width = -1,
};
cui_bridge_label_configure_layout_v1(app, summary, &wrapping_summary);
cui_bridge_set_visual_size(app, document, -1, 160);
```

The Row can get a definite width from the viewport, a fixed size or a
definite parent column. A growing pane with zero allocated width is omitted
for the frame and keeps its state. Use the responsive pane policy above for
uneven weights, per-pane minima or stacking. Other content-sized components
and rows that run out of room for intrinsic widths use ordinary layout and
each component's measurement fallback.

### Fill the height between a toolbar and a status bar

Use a root Column with three children in order. The toolbar and status bar are
fixed-height Rows. The workspace between them is a growing Row containing an
actions Column and a Dock. The Dock and the actions Column take the workspace
Row's inner height as it changes.

```c
cui_bridge_set_gap(app, root, 10);
cui_bridge_set_visual_size(app, toolbar, -1, 44);
cui_bridge_set_visual_size(app, status_bar, -1, 34);
cui_bridge_set_visual_size(app, workspace, -1, -1);
cui_bridge_set_gap(app, workspace, 12);
cui_bridge_set_visual_size(app, actions, 138, -1);
cui_bridge_set_visual_size(app, dock, -1, -1);
```

`-1` on the height axis lets ordinary retained Rows, Columns, Docks, Sidebars,
Scrollables, VirtualLists, DataTables, TextViews, Settings and Resizable splits
fill the available height.
In a Column with a definite height, growing children share the space left
after padding, gaps and fixed-height siblings. Fixed Rows, Columns and Docks
contribute their declared height. A fixed Sidebar, Scrollable, VirtualList,
TextView, Settings pane or Resizable contributes its configured or default
height. A fixed DataTable with a bound model contributes its body, headings and
summary. Inside each Resizable Item, filling children share the height
left after the pane title and known fixed siblings. Floating components
use their own placement. [Resizable workspace](RESIZABLE.md#fill-a-retained-workspace)

With one filling Resizable before an auto-growing Textarea, the split and
divider use the edit frame's remaining height. Each pane can fit a document
and pinned status row within its new height.
[Split above an editor](RESIZABLE.md#resize-a-split-above-a-growing-editor)
You can also use a retained Toolbar in place of the fixed toolbar Row.
Its preset and, under a typography scope, the heights of supported hosted
controls contribute on the current step.
[Toolbar and a growing viewport](TOOLBAR.md#fit-a-toolbar-above-a-growing-viewport)
A retained TitleBar reserves its 34-pixel height above a filling viewport.
Inside a definite-width header Column, any wrapping subtitle contributes its
current height on the same frame.
[TitleBar and a filling document](CHROME.md#place-a-titlebar-above-a-filling-document)
A retained StatusBar can replace the fixed footer Row. With definite width,
the Column uses the tallest wrapped status label and the bar spacing to size
the footer and viewport on the same frame.
[StatusBar and a growing viewport](CHROME.md#use-a-statusbar-below-a-growing-viewport)
A retained Avatar, Icon or Image contributes its resolved outer height
before or after a filling viewport. The same reservation applies in a
content-sized Row with a definite width.
[Media header example](#fit-a-media-header-beside-a-filling-viewport)
A Select, Combobox, Menu or DropdownButton uses the height of its trigger.
Its popup can open without moving the viewport.
[Popup controls](#fit-popup-controls-beside-a-filling-viewport)
A retained Alert also contributes its current wrapped height. Place it before
or after the growing viewport, either directly or inside a content-sized
Column. The Alert measures its severity, title and message with the inherited
typography and the current width on the same frame.
[Alert beside a growing viewport](ALERT_BUBBLE_GUIDE.md#keep-a-document-filling-the-space-beside-an-alert)
A retained Empty measures its title and description before a filling viewport
is sized. The same layout works after the viewport or inside a definite Row
beside a Retry button.
[Empty beside workspace content](EMPTY.md#fit-a-retained-empty-state-beside-workspace-content)
A retained GroupBox with measurable children also contributes its current
height. The Column counts the wrapped heading, the child heights and the
theme spacing. Give the GroupBox a definite width for a growing editing Row.
[GroupBox above or below a growing pane](CONTENT.md#reserve-groupbox-height-above-or-below-a-growing-pane)
A retained Form with measurable controls contributes the field heights,
wrapped labels and help text, and gaps at its current width. The same
allocation works above or below the viewport as labels switch between
inline and stacked. [Form and a growing viewport](FORMS.md#reserve-form-height-beside-a-growing-viewport)
A retained DescriptionList reserves its wrapped rows at the current width.
It can sit before or after the viewport, directly in the Column or inside
a definite Row. [DescriptionList and a filling viewport](DESCRIPTION_LIST.md#reserve-details-height-beside-a-filling-viewport)
An ordinary retained Label also contributes its current wrapped height. To
choose alignment, clipping or a wrap policy, configure the Label with
`cui_bridge_label_configure_layout_v1`. Use a fixed width, or give a fitting
or growing Label a definite positive inner Column width. Hard breaks and the
scoped line height contribute to the reservation. The viewport and footer
move on that same resize frame. [Label layout](LABEL.md#align-a-retained-label-at-its-allocated-width)
A single-line Input such as a search field can also sit directly above a
filling viewport. The Column reserves its final height after applying
the named size, typography or explicit height. [Retained Input](INPUT.md#configure-retained-input-in-c)
A Textarea can reserve the height of its current wrapped rows and edit
before a filling viewport in a definite Column. Set its width to `-1` to use
the Column's inner width. To group it with a caption or a fixed-width Input,
use a content-sized Column or Row with a definite width before the viewport.
The Row reserves the height of its tallest child after the Textarea wraps.
For a reply composer below a filling pane, mount the pane first. The Column
measures the Textarea's committed rows at the current width on resize. That
also works inside a measurable group with a definite width. If typing changes
the trailing Textarea's height, a single filling TextView, Scrollable,
VirtualList, DataTable, Tree, MessageScroller or Sidebar can resize in the same
frame. Use a [filling Row](#fit-side-by-side-panes-above-a-growing-editor) to
pass the height to multiple side-by-side panes, or an [ordinary
Column](#fit-stacked-panes-above-a-growing-editor) to share it vertically.
A single TextView, Scrollable or VirtualList that was already collapsed
can reopen on the frame the editor frees space. Other filling layouts can
take a follow-up frame.
[Retained Textarea](TEXTAREA.md#reflow-a-retained-textarea) · [Filling VirtualList](VIRTUAL_LIST.md#fit-the-viewport-to-a-retained-pane) · [Filling DataTable](TABLE.md#fit-a-retained-datatable-to-a-responsive-pane) · [Filling Tree](TREE.md#fit-the-file-tree-to-its-pane) · [Filling conversation](MESSAGE.md#fit-a-conversation-beside-a-reading-pane) · [Filling Sidebar](SIDEBAR.md#fit-a-rail-above-a-growing-editor)
An InputGroup or NumberInput can also share a definite Column with a
growing viewport. For example, mount these nodes in order as direct
children of one Column.

```c
cui_bridge_set_visual_size(app, filters, -1, 0);  /* InputGroup */
cui_bridge_set_visual_size(app, preview, -1, -1); /* TextView */
cui_bridge_set_visual_size(app, quantity, -1, 0); /* NumberInput */
cui_bridge_set_visual_size(app, footer, -1, 32);  /* Row */
```

The Column reserves the height of both editor frames before laying out
the TextView. The InputGroup includes one row per occupied block addon
alignment. When a named size or scoped line height changes, the TextView
and footer move on that step.
[InputGroup layout](FORMS.md#fit-a-retained-inputgroup-to-a-pane)
[NumberInput layout](NUMERIC.md#fit-numberinput-to-a-form-or-row)

Nested growing containers pass their assigned height down during the same
frame. A Sidebar in place of the actions Column can host a pinned account
menu while its list scrolls. Mount a Scrollable, VirtualList, DataTable or
TextView in the workspace Row to keep it between the toolbar and status bar.
[Fit a scrolling workspace](SCROLL.md#fill-the-height-of-a-retained-workspace)
[Sidebar account rail](SIDEBAR.md#lay-out-an-account-rail-beside-the-main-pane)
[DataTable sizing](TABLE.md#fit-a-retained-datatable-to-a-responsive-pane)
[TextView sizing](TEXT_VIEW.md#fill-the-viewport-below-a-page-header)
A single filling Settings pane before an auto-growing Textarea in an
ordinary definite Column resizes its navigation, page and scrollbars on the
edit frame. [Preferences and notes example](SETTINGS.md#keep-preferences-aligned-with-a-growing-notes-field)

If fixed content takes all the available height, a growing container keeps
its zero-height position and omits its contents until space returns. If a
flow sibling needs an unresolved intrinsic measurement, the Column uses ordinary layout
and the Dock or Sidebar may need a follow-up frame to settle that axis.
Scrollable, VirtualList, DataTable and TextView use their default viewport heights
for an unresolved allocation.
[Dock sizing](DOCK.md#fill-the-available-space-in-a-retained-workspace)

### Fit a preview row beside a filling document

Put a Row of previews and a filling TextView in a definite Column. In this
reports workspace, a draft TextView shares the preview Row with a VirtualList
of revisions. The main report uses the height left by the previews and footer.

```c
/* previews, report, and footer are siblings. draft and history belong to previews. */
cui_bridge_set_gap(app, page, 8);
cui_bridge_set_visual_size(app, previews, -1, 0);
cui_bridge_set_gap(app, previews, 10);
cui_bridge_set_visual_size(app, draft, -1, 125);
cui_bridge_set_visual_size(app, history, 160, 0);
cui_bridge_set_visual_size(app, report, -1, -1);
cui_bridge_set_visual_size(app, footer, -1, 32);
```

The Row reserves its tallest visible preview plus vertical padding. Height `0`
on the VirtualList uses its default viewport height. Changing a preview's
height or resizing the window updates the surrounding layout on that step.
A growing preview with zero allocated width contributes zero height. The
preview Row can sit before or after the report. Scrollable, Tree, MessageScroller
and a bound DataTable also contribute their fixed or default heights. DataTable
includes its headings and summary in the reservation.

### Fit side-by-side panes above a growing editor

Create `review` as an ordinary Row followed by an auto-growing Textarea
in a definite Column. Place a TextView and a `reference` Column in the
Row. Place `history` and `actions` inside `reference` in that order.

```c
cui_bridge_set_visual_size(app, review, -1, -1);     /* Row */
cui_bridge_set_gap(app, review, 12);
cui_bridge_set_visual_size(app, report, -1, -1);     /* TextView */
cui_bridge_set_visual_size(app, reference, 240, -1); /* Column */
cui_bridge_set_visual_size(app, history, -1, -1);    /* TextView */
cui_bridge_set_visual_size(app, actions, -1, 36);    /* Row */
```

Changing the editor height resizes both documents and moves the actions
on the edit frame. Change the reference width from `240` to `-1` to
share the available width equally. Row padding and gaps count toward each
allocation. When the Row has no height, its children and their targets
are omitted, and document selection and scroll are preserved.

This layout needs a single filling Row in the parent Column. Its filling
children need widths the Row can resolve before submission. Set a width to
`-1` to share the space left after the Row reserves fixed and preferred
widths. For an inbox, put a DataTable at width `0` and height `-1` beside
the growing TextView. The table keeps its 480-pixel default width and its
scrollbar follows the editor on the edit frame. A Tree can keep its
240-pixel default width the same way. These defaults need room beside the
growing pane. Use explicit widths or a stacking group when space is tight.
A nested ordinary Column can pass the height to supported stacked viewports.
A Dock with definite width can resize its tabs and nested splits on the edit
frame. An unresolved width can require a follow-up frame.
[Dock and editor layout](DOCK.md#keep-a-dock-above-a-growing-editor) ·
[Configure the editor](TEXTAREA.md#reflow-a-retained-textarea)

### Fit stacked panes above a growing editor

In a definite Column, place the TextView and vertical VirtualList before the
auto-growing Textarea. Use height `-1` for both viewports. You can also group
the two viewports in a filling Column to use a different gap or padding.

```c
/* details (Column), reply (Textarea), and footer (Row) are children of page.
 * guide (TextView) and inbox (vertical VirtualList) are children of details. */
cui_bridge_set_gap(app, page, 8);
cui_bridge_set_visual_size(app, details, -1, -1);
cui_bridge_set_gap(app, details, 12);
cui_bridge_set_visual_size(app, guide, -1, -1);
cui_bridge_set_visual_size(app, inbox, -1, -1);
cui_bridge_set_visual_size(app, footer, -1, 26);
```

The editor's new height and the fixed footer are reserved before the viewports
share the remaining height. The list updates its scrollbar and visible window
on the edit frame. When there is no height left, the panes leave the layout's
visible and interactive regions. Deleting lines can bring them back on the
same frame with the document selection intact. Each filling sibling in the
Column must support final-height layout. Scrollable supports horizontal and
two-axis sizing. A horizontal VirtualList uses the current width to choose
its mounted Items and the final height to size their cards and scrollbar.
An adjustable vertical SliderModel in parent layout shares that height too.
Its track, thumbs and input targets follow the same edit frame.
[Fit a Scrollable](SCROLL.md#resize-a-reading-pane-when-an-editor-grows) ·
[Fit a VirtualList](VIRTUAL_LIST.md#fit-the-viewport-to-a-retained-pane) ·
[Fit a vertical SliderModel](BRIDGE_SLIDER_MODEL.md#fit-a-fader-above-a-growing-editor)
[Configure the editor](TEXTAREA.md#reflow-a-retained-textarea)

### Stack a filling workspace above a growing editor

In a definite Column, put a responsive Row before an auto-growing Textarea.
Give the Row and both of its pane Columns height `-1`. A filling TextView
inside each pane can sit above a fixed action row.

```c
const cui_bridge_responsive_pane_v1 panes[] = {
    {.pane = report, .minimum = 240, .grow = 1},
    {.pane = history, .minimum = 260, .grow = 2},
};
cui_bridge_set_gap(app, workspace, 12);
cui_bridge_set_responsive_panes_v1(app, workspace, panes, 2);
cui_bridge_set_visual_size(app, workspace, -1, -1);
cui_bridge_set_visual_size(app, report, -1, -1);
cui_bridge_set_visual_size(app, history, -1, -1);
cui_bridge_set_visual_size(app, report_document, -1, -1);
cui_bridge_set_visual_size(app, history_document, -1, -1);
cui_bridge_set_visual_size(app, history_actions, -1, 40);
```

Wide panes each take the workspace's available height. When the panes
stack, they divide the height left after padding, gaps and measurable
fixed siblings equally. The grow weights apply to width. Crossing the
breakpoint during an edit uses both the new width and the final editor
height in that frame. A pane that loses its space drops its interaction
targets and closes its popup while retaining document and control state.
[Configure the editor](TEXTAREA.md#reflow-a-retained-textarea)

### Fit an action row above a growing workspace

Create an ordinary Row and a TextView as direct children of a definite
Column. Add a Label and one or more Button, ButtonGroup, Clipboard, Input,
InputGroup or NumberInput controls to the Row. Give the Row the Column's
width and let the tallest child determine its height.

```c
cui_bridge_set_visual_size(app, actions, -1, 0);
cui_bridge_set_gap(app, actions, 12);
cui_bridge_set_visual_size(app, document, -1, -1);

const cui_bridge_label_layout_v1 heading = {
    .struct_size = sizeof heading,
    .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
    .alignment = CUI_BRIDGE_LABEL_ALIGN_START_V1,
    .width = -1,
};
cui_bridge_label_configure_layout_v1(app, title, &heading);
```

The title wraps in the space left by the controls. The Row reserves its
current height, including padding, before the Column distributes the
remaining height. Resizing or changing the row's typography adjusts the
viewport and footer in the same step. Child focus and events follow the
ordinary control paths. For a one-line title, set
`heading.flags = CUI_BRIDGE_LABEL_ELLIPSIS_V1` before configuring it.

Plain Labels, or wrapping Labels configured with `.width = 0`, keep their
natural width when everything fits. After reserving room for controls and
gaps, the Row gives longer captions a common width. A plain Label can take
more space if it has a long word that needs to stay intact. This leaves less
space for other captions that can wrap. Shorter Labels keep their natural
width. The Column uses the tallest wrapped result to size the viewport on
the same frame.

Known widths include Buttons, Clipboard triggers, nonwrapping ButtonGroups,
Inputs, InputGroups, NumberInputs, Selects, Comboboxes, Menus and DropdownButtons.
Badges, Tags, Kbd hints, Markers, Shimmer and Spinners can reserve space too.
For example, give an InputGroup a positive width with
`cui_bridge_set_visual_size(app, filter, 184, 0)`. A NumberInput can use its
normal size-based width. A popup control contributes its trigger's width,
and opening it leaves the reserved space unchanged. If the controls, minimum
text widths and gaps exhaust the space, use a narrow layout that stacks the
header. The Row uses ordinary layout when it cannot resolve the allocation.
[Private-display regression](../tests/unit/test_bridge_responsive_panes.c)

### Fit a media header beside a filling viewport

Place a content-sized Row and a filling TextView in a definite-height
Column. In the Row, the profile Avatar reserves its diameter. The Label
wraps in the remaining width, and the Row uses its tallest child on the
same resize frame.

```c
/* avatar and title are children of header. header and preview share a Column. */
cui_bridge_set_visual_size(app, header, -1, 0);
cui_bridge_set_gap(app, header, 12);
cui_bridge_set_design_size(app, avatar, CUI_BRIDGE_SIZE_BASE);
cui_bridge_label_layout_v1 title_layout = {
    .struct_size = sizeof title_layout,
    .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
    .width = -1,
};
cui_bridge_label_configure_layout_v1(app, title, &title_layout);
cui_bridge_set_visual_size(app, preview, -1, -1);
```

You can add an Icon or Image to the same Row. An Icon reserves its resolved
layout box, including explicit constraints. An Image uses an explicit size
first, then its decoded size or the default 64-pixel box. Give the Image an
explicit height if loading should leave the header height steady. An
explicitly configured wrapping Label with width zero can also fit beside
the media. Keep the combined media widths and gaps within the available
width, or stack the header at your narrow breakpoint.

[Runnable notification preferences](../bindings/bridge/examples/form_sizes.c)

### Fit popup controls beside a filling viewport

Put the controls and a filling viewport in a definite Column. An optional
content-sized Row keeps the controls side by side and reserves the tallest
one. For example, put a format Select and split export action in `actions`,
then put `actions` and a TextView called `preview` in the page Column.

```c
cui_bridge_set_visual_size(app, actions, -1, 0);
cui_bridge_set_gap(app, actions, 8);
cui_bridge_set_design_size(app, format, CUI_BRIDGE_SIZE_SM);
cui_bridge_set_design_size(app, export_button, CUI_BRIDGE_SIZE_SM);
cui_bridge_set_visual_size(app, preview, -1, -1);
```

Add a configured Label with width `0` as a direct child of `actions` to give
the export preview a wrapping title. Place the title before the controls to
show it on the left. As the Row narrows, the title takes the space left by the
triggers. The title's wrapped height changes the preview's height in the same
step. [Configure the title](#fit-an-action-row-above-a-growing-workspace)

For a labeled control, place the Select in a Form field. The Form reserves
the field, including its label, whether the labels are inline or stacked.
The [notification preferences example](../bindings/bridge/examples/form_sizes.c)
uses this layout and updates the preview when the selected digest format changes.

### Use standalone actions beside a filling viewport

Place a retained Button, Clipboard or linear Progress directly above or
below a filling viewport in a definite Column. The Column reserves the
Button's current height, the Clipboard trigger's square size and the Progress
track's height. Scope the Button's typography on its parent and choose a
named size for the Clipboard or an explicit height for the Progress track.

```c
/* preview (Scrollable or TextView), save (Button) and activity (Progress)
 * are children of export_column. Create them in the order they should appear. */
cui_bridge_set_gap(app, export_column, 8);
cui_bridge_set_visual_size(app, preview, -1, -1);
cui_bridge_set_text(app, save, "Save export");
cui_bridge_set_visual_size(app, activity, -1, 8);
```

The remaining height updates as the window or a control's size changes.
A Progress track can also share a definite Row with an action. For a copy
button below a filling document, see the
[workspace share example](CLIPBOARD.md#copy-a-workspace-link-in-retained-c).

### Fit sliders and ratings beside a filling viewport

In a definite Column, an ordinary Slider reserves its caption, track and
padding. The caption follows the current text scope and wraps at the default
Slider width. An explicit width or a named size skips soft wrapping.
Rating reserves the mark height and padding even when its Clear action is
enabled. Both controls can sit directly in the Column or inside a
definite-width Row with automatic height.

```c
/* volume (Slider), rating (Rating), and notes (TextView) are siblings. */
cui_bridge_set_gap(app, column, 8);
cui_bridge_set_visual_size(app, volume, -1, 0);
cui_bridge_set_visual_size(app, notes, -1, -1);
```

A typed SliderModel in the same Column reserves its fixed height, or can
share the available height as a vertical parent-fill fader.
[Controlled slider layout](BRIDGE_SLIDER_MODEL.md#share-height-in-a-retained-column)

### Fit verification steps and a code field beside a viewport

A definite retained Column can reserve room for an OtpInput and a Stepper
above or below a filling document. Wrapped Fill and Centered Fill measure
their captions at the current width, in either orientation. Any Fill mode
can also reserve a positive height explicitly. A definite-width Row can
hold either control and contribute its height to the surrounding Column.

```c
/* stages (Stepper), code (OtpInput), and notes (TextView) belong to column. */
cui_bridge_set_gap(app, column, 8);
cui_bridge_set_stepper_wrapped_fill_v1(app, stages, 0, 0, 0, 0);
cui_bridge_set_design_size(app, code, CUI_BRIDGE_SIZE_LG);
cui_bridge_set_visual_size(app, notes, -1, -1);
```

[Stepper caption and lane sizing](STEPPER_NAVIGATION.md#reserve-stepper-height-in-a-retained-column) ·
[Verification code sizing](OTP.md#place-a-verification-code-beside-a-document)

### Fit choice controls above or below a viewport

Add a retained Checkbox, Switch, Toggle or standalone Radio to a definite
Column with a filling Scrollable or TextView. The Column reserves each
control's height at the current width, including its label, indicator and
padding. To put several short controls on one line, use a definite Row with
height `0` and enough width for the controls' preferred sizes. The tallest
control determines the Row height. Use a Column or a stacked Form to let
long labels wrap independently when the available width shrinks.

```c
/* digest (Switch) and preview (TextView) are children of preferences.
 * Mount them in the order they should appear. */
cui_bridge_set_gap(app, preferences, 8);
cui_bridge_set_text(app, digest, "Send a summary of new activity every Friday");
cui_bridge_set_design_size(app, digest, CUI_BRIDGE_SIZE_LG);
cui_bridge_set_visual_size(app, preview, -1, -1);
```

[Shared choice typography](CONTROLS.md#share-typography-across-choice-controls) ·
[Responsive Form fields](FORMS.md#reserve-form-height-beside-a-growing-viewport)

### Keep status items beside a filling viewport

A standalone retained Badge or Tag reserves its current label height and
insets in a definite Column. A literal, styled or plain Kbd hint contributes
its own text height and insets, and a Spinner contributes its current square
size. The Column can put these items above or below a filling viewport.
Group short items in a definite Row with height `0` and enough width for
their preferred sizes. The tallest item determines the Row height.

The [notification preferences example](FORMS.md#reserve-form-height-beside-a-growing-viewport)
uses this layout to keep a save-status Tag and Progress track below a
filling delivery preview. Set the preview width and height to `-1`. Keep
the status Row at height `0`, so its height follows its contents.

### Fit a stacked header or footer to its content

Put a Label and an action Row inside an ordinary Column for a stacked page
summary. Mount the summary and document as direct children of a definite
page Column. Leave the summary and action Row at their default visual size
to fit their contents.

```c
cui_bridge_set_visual_size(app, page, -1, -1);
cui_bridge_set_gap(app, summary, 6);
cui_bridge_set_visual_size(app, document, -1, -1);

const cui_bridge_label_layout_v1 summary_title = {
    .struct_size = sizeof summary_title,
    .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
    .width = 0,
};
cui_bridge_label_configure_layout_v1(app, title, &summary_title);
```

With measurable children, the summary takes its natural width up to the
page's available inner width. When the page narrows, the title wraps and the
document receives the remaining height on the same step. For a full-width
summary, set the summary and action Row to width `-1`, height `0`, and give
the title Label width `-1`. The summary can also follow the document. For a
review note or a title and subtitle beside an approval button, mount a
Column inside a definite action Row. Leave the text Column at width and
height `0`. Use plain Labels or configure wrapping Labels with width `0`.

```c
/* heading and summary are Labels in copy. copy and approve share header.
 * header and document are children of a definite-height page Column. */
cui_bridge_set_visual_size(app, header, -1, 0);
cui_bridge_set_gap(app, header, 12);
cui_bridge_set_visual_size(app, copy, 0, 0);
cui_bridge_set_gap(app, copy, 4);
cui_bridge_set_visual_size(app, document, -1, -1);
```

The text Column stays as wide as its widest Label while there is room.
When the Row narrows, the action keeps its measured width and the Labels
wrap in the space left for their Column. The Row accounts for the Column's
padding and line heights before allocating the viewport. It can also share
this space with other fitting text blocks. For a Column with other kinds
of children, give it a positive width or use width `-1` to grow into the
remaining width. If the controls, gaps and text insets leave no usable
width, stack the header at your narrow breakpoint.
[Supported action controls](#fit-an-action-row-above-a-growing-workspace)

The same layout can put a caption and a StatusBar in a footer Column. Give
the footer a definite width and height `0`. Its padding, gap and wrapped
status labels contribute to the space reserved below the document.
[StatusBar footer](CHROME.md#use-a-statusbar-below-a-growing-viewport)

### Stack a header above a filling document

Place a header Row or Column and a filling TextView in a definite Column.
Give the header two direct panes. Put the title in a Column and the buttons
in a Row. Configure the title Label to grow at width `-1`, as above.

```c
cui_bridge_set_visual_size(app, header, -1, 0);
cui_bridge_set_gap(app, header, 12);
cui_bridge_set_visual_size(app, document, -1, -1);

const cui_bridge_responsive_pane_v2 header_panes[] = {
    {.pane = title_pane, .minimum = 260, .grow = 1},
    {.pane = action_pane, .minimum = 142,
     .flags = CUI_BRIDGE_RESPONSIVE_FIT_CONTENT_V2},
};
cui_bridge_status status = cui_bridge_set_responsive_panes_v2(
    app, header, header_panes, sizeof header_panes / sizeof header_panes[0]);
```

The header uses its own width inside the page. A sidebar can make it stack
while the window is still wide. The page measures the title and action panes
at their current widths before allocating the document's height. When they stack,
the document moves below them and a fixed footer keeps its position on the same
resize step. Focus stays on the existing buttons.

For fitting action panes, use measurable content such as Labels, Buttons,
nonwrapping ButtonGroups, or standard single-line Inputs. Explicit-height
panes also participate. Use a declared pane height for custom content whose
height depends on submission.

A measurable action Column can also contain a wrapping ButtonGroup. Give
that pane a numeric minimum so the responsive header can find its breakpoint.
The action Column reserves every row of the group at its assigned width.
[Wrapping group setup](BUTTON_GROUP.md#wrap-a-group-inside-its-container)

### Reflow an editing row

Use the Input or Textarea layout record to set an editor's width. For
example, give a short reference field a fixed width and let a draft
Textarea and a guide share the rest.

```c
cui_bridge_set_visual_size(app, editors, -1, 0);
cui_bridge_set_gap(app, editors, 12);
const cui_bridge_input_layout_v1 reference = {
    .struct_size = sizeof reference,
    .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1,
    .width = 148,
};
const cui_bridge_textarea_layout_v1 draft_layout = {
    .struct_size = sizeof draft_layout,
    .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
    .width = -1,
    .min_rows = 2,
    .max_rows = 8,
    .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
};
cui_bridge_input_configure_layout_v1(app, reference_input, &reference);
cui_bridge_textarea_configure_layout_v1(app, draft, &draft_layout);
cui_bridge_set_visual_size(app, guide, -1, 160);
```

All three controls are direct children of `editors`. The row accounts for a
reference field submitted after the growing children. The Textarea and
TextView wrap at their new widths on the resize frame. The Textarea's
auto-grow height also moves the next row in that frame. Give the
single-line Input width `-1` if it should also share the remaining space.
The workspace example uses two growing editors, an InputGroup with a Reset
action and a Textarea. Use an outer [responsive pane policy](#stack-retained-panes-when-they-no-longer-fit)
to choose when to stack editors.

To put the editing Row above a document that fills the remaining height, make
the Textarea and fixed-width Input the Row's children. Mount the guide after
the Row in the same definite-sized Column and let it fill both dimensions.

```c
cui_bridge_set_visual_size(app, editors, -1, 0); /* Textarea and Input */
cui_bridge_set_visual_size(app, guide, -1, -1);  /* TextView below the Row */
```

The bridge reserves the taller editor on each frame. The TextView gives up
space as the draft wraps and takes it back as the Row gets shorter.

For a conversation, mount the scrollable history first and the reply Textarea
second in a definite Column. Its row limits keep the composer from taking over
the page as the window narrows.

```c
const cui_bridge_textarea_layout_v1 reply_layout = {
    .struct_size = sizeof reply_layout,
    .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
    .width = -1,
    .min_rows = 1,
    .max_rows = 6,
    .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
};
cui_bridge_set_visual_size(app, history, -1, -1);
cui_bridge_textarea_configure_layout_v1(app, reply, &reply_layout);
```

To stack the controls on narrow screens, put each field in its own Column
inside `editors` and give both fields width `-1`. The two Column handles
below are `draft_pane` and `reference_pane`. The TextView is still a sibling
of `editors`, below it in the page.

```c
const cui_bridge_responsive_pane_v1 panes[] = {
    {.pane = draft_pane, .minimum = 260, .grow = 1},
    {.pane = reference_pane, .minimum = 142},
};
cui_bridge_status status = cui_bridge_set_responsive_panes_v1(app, editors, panes, 2);
```

At an inner width of 414 units or more with a 12-unit gap, the panes sit
side by side and reserve the taller height. Below 414 units, each pane
fills the width and the page reserves both heights plus the gap. The
document takes its new height on the same frame, including on a text edit.

The [retained workspace](../bindings/bridge/examples/responsive_workspace.c)
shows Projects and Account navigation beside an editable workspace. The
navigation uses a content-based minimum with a 174-unit floor. The
Quick tips column fits its toolbar, status Tag and **Show checklist** Checkbox.
Switching to Account changes the Tag, and that frame wraps the document at its
new width. The Checkbox swaps between the guide and review steps using the
applied Boolean value. The toolbar copies the currently displayed guide.
A Select in the same column updates the project Table
status using a typed selection notification. Both use
`cui_bridge_poll_value_notification_v1`.
A [gradient heading](LABEL.md#paint-a-retained-heading-with-a-gradient) centers
in the main pane. The [project Table](TABLE.md#fit-a-retained-table-to-a-responsive-pane)
and [DescriptionList](DESCRIPTION_LIST.md#fit-project-details-to-a-pane)
are direct children of the same Row. They split its padded width and fit
their grid tracks and labels when the navigation stacks. A default horizontal
DescriptionList label uses half its allocated cell width, up to 120 logical
pixels, including when a fixed sibling takes part of the Row.
Build and run either layout from the repository root.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_responsive_workspace_example
./build/bridge_responsive_workspace_example
./build/bridge_responsive_workspace_example --narrow
```

With the SDL bridge available, open a resizable window using
`./build/bridge_responsive_workspace_example --native third_party/inter/Inter-Regular.otf`.

## Build and run

Portable assertions, including repeated resizing without a window:

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_NATIVE=OFF
cmake --build build --target test_responsive test_responsive_dashboard
python scripts/test_local.py --build-dir build -R '^responsive(_dashboard)?$'
```

Interactive native example (requires the existing SDL3, FreeType and HarfBuzz
adapters). Run from the repository root or supply an absolute `--font` path:

```sh
cmake -S . -B build-native -G Ninja -DCUI_REQUIRE_NATIVE=ON -DCUI_BUILD_RESPONSIVE_DASHBOARD=ON
cmake --build build-native --target cui_responsive_dashboard
./build-native/cui_responsive_dashboard --font third_party/inter/Inter-Regular.otf
```

Resize the window through 360, 800 and 1400 logical units, open/close Menu,
choose Reports, and sign in. Page/account/disclosure state survives resizing.
The callback runner owns native event dispatch, including redraw during resize;
the application submits one frame using the current logical container dimensions.
On macOS the target follows the existing bundle configuration and locates its
bundled Inter font. `--frames N --capture PATH.bmp` provides a finite smoke run;
automated runs must use an isolated display rather than the desktop session.

The WASI harness also registers the responsive policy and dashboard interaction
suites. With the pinned Zig/wasmtime tools:

```sh
uv run scripts/test_wasi.py --suite responsive --suite responsive_dashboard
```

Omit `--suite` to exercise all portable suites. WASI validates portable layout and
interactions; it does not emulate a browser or native resize event loop.
