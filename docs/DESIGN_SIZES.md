# Design sizes

Styled controls accept an appended `cui_design_size design_size`. Zero
(`CUI_DESIGN_INHERIT`) keeps their previous legacy size and custom metric behavior.
Existing zero initializers remain valid. Public structs have grown: rebuild callers
when updating the library.

The shared scale is xs, sm, base, md, lg, xl, 2xl, 3xl, 4xl, 5xl, 6xl, 7xl,
8xl and 9xl. Base and md deliberately share metrics. Explicit sizes resolve the
existing public `cui_design_measure` table, including font, line height, control
height, horizontal/vertical padding, gap and indicator size. Normal styled density
is `theme.font_size / 16`; compact density changes those metrics once.

The newly supported options are Badge, Progress (including circular Progress),
Tag, Attachment model, DropdownButton, Tabs, DescriptionList, Icon, Toolbar,
Settings, Questionnaire and Speech button/waveform. These join the previously
supported Button, check/radio/switch/toggle, Input, Textarea, NumberInput, OTP,
List, Select, Combobox, Menu and Form families.

## Geometry and composition

Explicit design size replaces legacy size-derived metrics. Caller-provided widths,
height/diameter overrides, custom boxes and artwork transforms keep their existing
precedence. Invalid enum values submit no UI and perform no input reduction or
callback. Invalid density and bounded bitmap capacity failures remain explicit
failures. All public API types remain portable C11.

A Badge sizes its count/dot/icon indicator; the application still owns its wrapped
content dimensions. Linear Progress uses one quarter of the scale control height
unless a height is supplied. Circular Progress uses the scale control height unless
a diameter is supplied; raster storage remains caller-owned and capacity-checked. The bounded circle
geometry limit is 4096 pixels; raster scale is at most four (16384-pixel extent).
Insufficient capacity rejects before touching storage or motion state.
Tag padding also accommodates the enlarged font's vertical padding. DescriptionList
labels retain their 7/8 text ratio. Attachment preserves caller card width and
media aspect; its text, glyph, height and padding follow the scale.

Toolbar presentation metrics carry the resolved design size to nested groups and
custom children. Settings' built-in field controls use the original theme plus
the explicit size, avoiding a second density multiplication. Custom render callbacks
receive the original control theme and the design size in their render options;
they must apply that size to their own child controls.

Questionnaire root options propagate size and density to composable parts. Its
`density` defaults to the root theme density, or one for standalone parts. A part
with `custom_size` keeps its explicit size choice; an explicit positive density
overrides inherited density. Custom choice views carry the design size. Speech
waveform width defaults to six font units and height to the scale control height;
explicit waveform dimensions remain authoritative.

## Retained C controls

Include `cui/cui_bridge.h` and call `cui_bridge_set_design_size` after creating
an eligible node. These calls assume `tabs`, `list` and `export_button` are
handles in the same app. Check each returned `cui_bridge_status` as usual.

```c
cui_bridge_status tab_status = cui_bridge_set_design_size(app, tabs, CUI_BRIDGE_SIZE_SM);
cui_bridge_status list_status = cui_bridge_set_design_size(app, list, CUI_BRIDGE_SIZE_BASE);
cui_bridge_status export_status = cui_bridge_set_design_size(app, export_button, CUI_BRIDGE_SIZE_LG);
```

Use it with Button, ButtonGroup, Avatar, Stepper, Pagination, Rating, Attachment,
Tabs, List, Menu, DropdownButton, Select, ComboBox, both Badge kinds, Checkbox,
Switch, Toggle, Radio, RadioGroup, Slider, SliderModel, Input, Textarea, NumberInput, OtpInput,
InputGroup, ColorPicker, DatePicker, DateTimePicker, Form, Settings, Toolbar,
Tag, DescriptionList, Progress, Table, DataTable, Icon, Spinner, Accordion and Collapsible.
Size changes
apply on the next frame and preserve values,
selection, search queries and queued events. Set `CUI_BRIDGE_SIZE_INHERIT` to restore legacy metrics.
For a configured Badge, the setter updates the indicator size in its copied
configuration. The children and explicit Icon geometry keep their own sizes.
For a ButtonGroup, an explicit group size overrides the sizes on its segments.
For Rating, it sizes each mark and the optional Clear button and preserves any
authored mark-row width. The shared setter and the component configuration
write the same size. The last successful write wins.
[Rating options](BRIDGE_COMPONENTS.md#configure-a-retained-rating-from-c) ·
[Grouped buttons](BUTTON_GROUP.md#share-segment-styles-in-retained-c)

Rust’s generic retained setter delegates to the same C function. Python,
JavaScript, TypeScript and Go builders expose named sizes for their documented
subset, including the configured Input and Badge options.

Icon and Spinner use the indicator extent. Configured Icon reports the
shared size in its copied options and keeps its explicit axis and box
constraints. A Spinner size overrides its stored pixel or rem sizing
until you select Inherit. The rotation keeps its current phase.
[Icon sizing](ICON.md#size-a-retained-icon) ·
[Spinner sizing](SPINNER.md#use-the-shared-size-scale)

Set a size on the Accordion to change every trigger. Set it on a Collapsible
to change its own trigger. Both the shared setter and the disclosure
configuration write the same size. Authored heading styles can set their own
typography or row geometry. [Disclosure sizing](BRIDGE_COMPONENTS.md#resize-retained-disclosures)

For Table, the size applies to row height, cell padding and text. Set the
width and row colors separately. For DataTable, it sets the minimum height
of rows and headings and the default size of built-in text. Changes preserve
the visible logical row subject to scroll limits.
[Retained Table example](TABLE.md#style-a-retained-table-in-c) · [DataTable row size](TABLE.md#set-the-retained-datatable-row-size)

The [Project Workspace](../bindings/bridge/examples/choice_workspace.c) uses
small Tabs and a base-sized List. Follow its [build commands](CHOICE.md#bounded-tabs-and-list-in-retained-c).

## Size an ordinary Slider

The ordinary Slider updates the caller's float during submission. Use
`cui_slider_ex` in a definite Column to fill its current width.

```c
bool changed = cui_slider_ex(ui, slider_id, theme, cui_string("Review progress"),
    &progress, 0, 100, 1,
    (cui_scalar_slider_options){.width = -1, .design_size = CUI_DESIGN_SM});
```

An explicit width uses logical pixels. A named size sets the label size,
padding and track thickness. The sized slider maps pointer coordinates to
the previously painted track, so the two ends correspond to the minimum
and maximum even during resize. Keyboard interaction and the original
`cui_slider` defaults retain their existing behavior.

In retained C set the size with `cui_bridge_set_design_size` and the width
with `cui_bridge_set_visual_size(app, slider, -1, 0)`. The workspace places
the Slider beside a fitting Label in a definite Row. In a Notification
slot its width follows the card, with an optional positive width cap.
Edits use the existing typed scalar Change. [Runnable workspace](../bindings/bridge/examples/responsive_workspace.c)

With native numeric accessibility enabled, assistive technology can set the
ordinary Slider using the same units as `minimum` and `maximum`. An applied
change updates the float and returns true. Retained Change carries the applied
value. [Native setup](NATIVE_ACCESSIBILITY.md#scalar-slider-values)

Use the shared retained setter for the controlled SliderModel as well. The
track and thumbs scale across both axes, as in the WASM Slider gallery.
`CUI_BRIDGE_SIZE_INHERIT` restores the model's configured `rem`.
[Controlled Slider guide](BRIDGE_SLIDER_MODEL.md#values-authoring-and-lifetime)

## Build a form with an adjustable size

Set the Form's size for row labels and spacing. Size each retained child
separately to change its control metrics. RadioGroup applies its
size to each option. InputGroup sizes the input and its inline or block addons
together. For Settings, set the size on the Settings node. It applies to the
built-in fields, whose handles reject independent size overrides.

The Input layout V1 record and the shared setter use the same size. The latest
successful call determines the size, and the layout getter reports it. Changing
only the size preserves width, height, alignment, read-only state and placeholder.
Passing a null Input layout restores design size and other layout defaults.
Textarea preserves explicit width, height and row constraints. With an automatic
width, a sized NumberInput reserves room for both step buttons, affixes and an
editable value. Callers using immediate C can provide an explicit width.

The [Notification preferences example](../bindings/bridge/examples/form_sizes.c)
updates the form, toolbar and save status from a Button click. The Toolbar's
chrome and built-in Display label change size, while the size command keeps its
own Button geometry. The summary's DescriptionList scales its labels, values
and insets. The Draft/Saved Tag and linear Progress bar scale with the same
token. Progress keeps its 160-pixel width and uses one quarter of the token's
control height. Inherit restores the legacy 8-pixel track.

Typed edits survive the size change. The Apply button updates the status and
completion value through ordinary C bridge setters. Build from the repository root
with the C bridge enabled. Add `-DCUI_REQUIRE_NATIVE=ON` when configuring a
native build. See the [native starter guide](NATIVE_APP_STARTER.md#prerequisites)
for compiler and SDL requirements.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_form_sizes_example
./build/bridge_form_sizes_example
./build/bridge_form_sizes_example --native third_party/inter/Inter-Regular.otf
```

The first launch runs a headless interaction check. The `--native` command
opens the example window on the user's display.

## Menus and split controls

In immediate C, set `cui_menu_tree_options.popup.design_size` to size the
Menu trigger and hierarchical rows. For DropdownButton, an explicit root
`design_size` also sizes the menu rows when the menu leaves both its named
size and legacy size at their defaults. Set `menu.popup.design_size` to give
the menu a separate named size. A non-default legacy `menu.size` keeps its
own dimensions when the named popup size inherits. `popup.row_height` can
set the row height directly on a named-size menu. Large labels need a wide
enough popup, and bounded popups may show fewer rows at larger sizes.

## Gallery and Tabs

The gallery exposes the shared fourteen-size selector for these families and hides
their old four-size selectors. A named size changes submitted canvas geometry and
text. Supersized controls can require scrolling or more application layout
space. The NumberInput preview reserves room for both step buttons and the
editable quantity. OtpInput accounts for the chosen grouping and density.
When either preview is wider than the available space, swipe or scroll
horizontally inside the preview to reach the remaining controls.

The Tabs overflow trigger has square geometry, a centered SVG chevron and a minimum
32-pixel hit area even at compact xs. Its semantic Button is named “All tabs”.
Horizontal and vertical overflow use the existing menu, keyboard and selection
reducer. Set `overflow.options.popup.design_size` to size its menu rows. The
retained Tabs setter applies the chosen size to the overflow menu automatically.

## Validation

Headless regressions compare the private Base-only table with the public resolver
through all fourteen sizes at normal, compact and doubled density, then check
actual submitted dimensions, text fonts, invalid-input atomicity and compound
propagation. `tests/web/test_design_sizes.py` runs a built gallery in real Chromium,
checks all twelve newly exposed story families and both circular Progress variants at
every size and compact density. It also exercises sized menu rows and both
overflow axes with centered SVGs and actual menu activation. On a narrow touch
viewport, it checks 9xl NumberInput stepping and grouped OTP editing after
horizontal panning. The retained
regressions verify size changes with open popups and selection through the
existing queue. Retained form tests cover the scale across text and selection
controls, sizing through a Settings owner and Input layout V1 compatibility.

Run the warning build and `python scripts/test_local.py --build-dir build`
on Linux. Build the gallery with `python3 scripts/build_web.py`, then use
`uv run tests/web/test_design_sizes.py --directory build/web --chromium /path/to/chrome`.
