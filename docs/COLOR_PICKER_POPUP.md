# Choose a color with a palette, HSLA controls and hex

Use `cui_color_picker_popup` in an immediate C frame to open a palette from a
Button. A swatch click or a complete hex value followed by Enter applies the
selection. Hovering or typing a valid value updates the preview. Escape and a
primary press outside the panel close it and return focus to the trigger.

Keep this state at a stable address for the life of the view. Initialize it
before the first frame and destroy the entry after consuming the last draw list.
Pass the host viewport in logical pixels on each submission.

```c
#include "cui/cui_color_picker_popup.h"

typedef struct {
    cui_color_picker_popup_state picker;
    cui_color_hsla_value accent;
} preferences;

bool preferences_init(preferences *prefs) {
    *prefs = (preferences){0};
    return cui_color_hsla_entry_init(&prefs->picker.entry, prefs->accent)
        == CUI_COLOR_HSLA_ENTRY_OK;
}

static void apply_accent(void *user, const cui_color_picker_popup_commit_event *commit) {
    preferences *prefs = user;
    prefs->accent = commit->value;
}

static void update_accent(void *user, const cui_color_picker_channels_change *change) {
    preferences *prefs = user;
    prefs->accent = change->value;
}

void preferences_draw(preferences *prefs, cui_context *ui, const cui_theme *theme,
                      cui_rect viewport, bool disabled) {
    const cui_color_hsla palette[] = {{.62f, .8f, .56f, 1}, {.42f, .7f, .35f, 1}};
    (void)cui_color_picker_popup(ui, cui_id_from(ui, "accent"), theme,
        cui_string("Accent color"), &prefs->picker,
        (cui_color_picker_popup_options){.viewport = viewport, .width = 240,
            .design_size = CUI_DESIGN_BASE, .disabled = disabled, .hsla_tab = true,
            .placeholder = cui_string("Choose an accent"),
            .palette = palette, .palette_count = sizeof palette / sizeof *palette},
        (cui_color_picker_popup_handler){.on_commit = apply_accent, .user = prefs,
            .on_channels_change = update_accent});
}

void preferences_destroy(preferences *prefs) {
    cui_color_hsla_entry_destroy(&prefs->picker.entry);
}
```

Set `palette = NULL` and `palette_count = 0` for theme colors, or supply up to
`CUI_COLOR_PICKER_POPUP_MAX_SWATCHES` normalized HSLA values. Each swatch has its
own Tab stop and accessible hex name. Use `design_size` for the Button and
hex field, and `clipboard` for the host's existing Input clipboard provider.
Opening focuses the hex field. Enter on an incomplete draft leaves the panel
open and increments `rejected_submits`.

With a swatch focused, Left and Right move within its row and Up and Down
stay in its column. Home and End jump to the first and last swatch. The
popup scrolls to reveal a newly focused swatch as space permits. Use Enter or
Space to apply the color. With duplicate colors, the first exact match is
checked and every copy remains selectable.

When navigation and confirmation are queued together, the commit's
`event.target` and `swatch` identify the chosen recipient. The nested activation
snapshot keeps the original routed target and input evidence.

To clear the selection, call
`cui_color_hsla_entry_sync(&prefs->picker.entry, (cui_color_hsla_value){0}, true)`
between submissions, after consuming the previous draw list. Check the return
value before changing the application model. A present value with alpha zero
is still a selection. Swatch commits preserve the supplied HSLA floats.
Submitting hex parses the displayed bytes into a new value.

Read `result.commit` or use `on_commit` for side effects. Pick one path.
Both describe the same applied value and preserve copied evidence where it
was available. An optional `on_open_change` runs before `on_commit` after
the closing scope has been withdrawn. Copy a payload by value to use later.
Disabled and omitted views withdraw the popup silently. A new opening
restores the draft from the committed value. For swatch allocation failure,
the popup stays open and reports the outcome. Text queued after that swatch
is skipped for the submission.

Set `.hsla_tab = true` to show Palette and HSLA tabs. Shift+Tab from the hex
field reaches the selected tab. Use Left and Right to switch tabs. The HSLA
tab shows Hue, Saturation, Lightness and Alpha on color ramps. Drag or tap a
track, or focus its thumb and use Left, Right, Home and End. Each channel
runs from 0 to 1 in steps of .01. Hosts that forward CUI numeric accessibility
actions can adjust the named Slider directly.

Channel edits apply while the popup stays open. Each submission reports one
`channels` batch with the previous and final float values, the affected channel
mask, the number of applied updates and the last update's input evidence. Use
that result or `on_channels_change` to apply side effects once. A valid hex
submission in the same frame takes precedence. Closing after a channel update
leaves the latest applied value in place.

The palette trigger announces a dialog popup. The modal palette owns the
accessible scope while open and returns focus to its trigger when closed.
[Dialog trigger contract](ACCESSIBILITY.md#dialog-triggers)

## Add a palette popup in retained C

Create a `CUI_BRIDGE_COLOR_PICKER`, give it an accessible name with
`cui_bridge_set_text`, and set an initial packed `0xRRGGBBAA` value. Enable
the same palette and hex editor used by immediate C.

```c
const cui_bridge_color_picker_popup_config_v1 popup = {
    .struct_size = sizeof popup,
    .flags = CUI_BRIDGE_COLOR_PICKER_POPUP_HSLA_V1 | CUI_BRIDGE_COLOR_PICKER_POPUP_CAPTURE_V1,
    .palette_count = 2,
    .palette_rgba = {UINT32_C(0x228866ff), UINT32_C(0x9e63f680)},
};
cui_bridge_status status = cui_bridge_color_picker_set_popup_v1(app, picker, &popup);
```

The node copies up to 24 swatches. An empty palette uses theme colors. Omit
the HSLA flag for a palette and hex editor. Set the trigger and editor
scale with `cui_bridge_set_design_size`. The host supplies the viewport and
clipboard. The ColorPicker withdraws the popup when the viewport is smaller
than 28 logical pixels on either axis. A `NULL` configuration restores the
inline HSV picker for ordinary nodes. Live Table and DataTable cells and
Dock toolbars keep a compact trigger and return to the theme palette.
Saturation/value, hue and alpha bounds are available via
`cui_bridge_color_part_bounds` in inline mode.
[Dock toolbar example](DOCK.md#pick-a-color-from-a-retained-panel-toolbar)

Set independent shadows on the trigger and palette panel with the retained
target API. The styles remain attached to the node when it switches to
inline HSV. [Picker shadows](BRIDGE_PART_SHADOWS.md#calendar-and-color-picker-shadows)

### Place a ColorPicker beside a document

Use `cui_bridge_set_visual_size` with a positive width to set the ColorPicker
width in logical pixels. Zero restores the default of 240. The inline picker
uses 240 for widths below 120 and caps its controls at 1000. It adds theme
padding outside that width and keeps the hex preview within the control area.
The palette trigger uses the requested width, capped at the host width.
These widths contribute to ordinary Rows and fitting Columns, so a neighboring
growing TextView wraps at its updated width during resize. Opening the palette
leaves the trigger's layout width unchanged.

A definite Column can place a ColorPicker above or below a TextView with
height `-1`. The inline control reserves its full height, including the
HSV plane, channels, hex preview and theme spacing. Palette mode reserves
the trigger height at the current design size and scoped typography. The
floating palette stays outside the flow when open. For a toolbar in that
Column, put the picker in an ordinary Row with definite width and automatic
height. The appearance preferences example puts a palette trigger below a
filling preview.

If input changes the measured caption height after the filling TextView has
already been submitted, the host requests a fresh frame with the updated
reservation. Controls before the TextView update its reservation in the same
step.

### Read and replace the retained value

The owner can call `cui_bridge_get_color_rgba` for the live packed value and
`cui_bridge_set_color_rgba` to replace the value and draft silently. RGB and
alpha bytes survive a round trip through swatch selection or hex confirmation.
The retained UI rounds HSLA channel results to the nearest byte for display
and notifications. Its live controls keep float precision while the node is
mounted. Immediate C continues to support float HSLA ownership and its original
hex formatting.

Drain the shared queue after each step with `cui_bridge_poll_value_notification_v1`. Request
`CUI_BRIDGE_VALUE_COLOR_RGBA_V1` for applied color changes, including live HSLA
updates. When capture is enabled, request `CUI_BRIDGE_VALUE_COLOR_PICKER_POPUP_V1`
for open and close edges and explicit confirmation. A changed swatch or
valid hex confirmation yields Change, Lifecycle, then Commit. Confirming the
current color yields Lifecycle and Commit. Incomplete hex text leaves
the popup open. Escape and outside press close without committing the draft.
Disabled or omitted nodes and owner configuration changes withdraw silently.
Closing a retained Dialog, AlertDialog, Sheet or Popover also withdraws the
color popup silently and preserves the applied RGBA. An animated Sheet
withdraws it when exit begins. Observe the enclosing surface's Close for
that lifecycle.

The popup notice is a fixed-size copy with the reason, flagged source and
frame-local index when available. A Commit also contains the previous and
applied packed colors, plus a zero-based index for a swatch. Read these
records for distinct effects, such as refreshing a live preview on Change
and saving preferences on Commit. Polling consumes each record once. Legacy
pollers skip optional notices and still receive their usual Change. On queue
overflow, Step returns `CUI_BRIDGE_CAPACITY` and retains the queued prefix and
the already applied model. Removing the node invalidates its queued records.
For a dynamically loaded bridge, resolve the popup setter and check the
advertised popup payload bit before requesting it.

Build and run the [appearance preferences example](../bindings/bridge/examples/color_picker_preferences.c)
from the repository root. The headless run enters a hex value and confirms it.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_color_picker_preferences_example
./build/bridge_color_picker_preferences_example
```

Pass `--notification` to run the example with a ColorPicker in a retained
Notification Actions slot. This palette is nonmodal and fits around the
picker trigger and the card's independent Close. Outside presses preserve
the receiving control's input and focus.
[Notification composition](NOTIFICATION_COMPOSITION.md#choose-an-accent-in-retained-c)

Pass `--datatable` to edit the Design workspace's color from a keyed live
body cell. Its nonmodal palette keeps the table selection independent of the
picker. [DataTable cell guide](BRIDGE_COMPONENTS.md#edit-a-color-in-a-keyed-datatable-cell)

For an interactive window, configure the [SDL native backend](NATIVE_APP_STARTER.md)
and pass a font path, such as `third_party/inter/Inter-Regular.otf`, as the
example's first argument, or after `--notification` or `--datatable`. The five language builders
continue to offer the inline picker. Screen sampling remains a host integration, including the
gallery's browser eyedropper.

[Immediate public header](../include/cui/cui_color_picker_popup.h) ·
[Retained public header](../include/cui/cui_bridge.h) ·
[HSLA model guide](COLOR_HSLA_ENTRY.md)
