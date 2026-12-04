# Input behavior and presentation

`cui_input_ex` combines the editor with an application-owned `cui_input_state` and options for size, width, placeholder, appearance, text alignment, disabled, readonly, required, invalid and an optional synchronous `cui_platform` clipboard interface. The convenience `cui_input` supplies defaults. Retained state preserves horizontal scrolling and pointer selection across frames. Applications own the editor and buffer.

Single-line inputs paint a caret and a selected-text background, clip text to the viewport, and adjust horizontal scrolling to keep the caret visible. Pointer placement measures UTF-8 scalar prefixes using the same configured font measurement as layout. Shift-click extends selection and captured dragging continues across frames. Secondary buttons do not mutate selection. Measurement is based on logical text order; shaping clusters, bidi and grapheme boundaries remain separate unfinished work. The renderer paints one unbroken text node with a selection underlay, preserving the same text measurement across selection boundaries. The legacy multiline rendering path still lacks caret painting, pointer placement and vertical movement; use the independent Textarea module for its bounded multiline engine.

With touch, a completed tap places the caret on release. A pan over the field
can scroll its containing pane or page while preserving the model's caret and
selection. Touch can focus the field on press. An active IME preedit still
ends on pointer-down.

### Insertion caret

Input, Textarea and Editor share the same caret behavior. A focused, editable
field shows its insertion caret immediately. It alternates between visible and
hidden every 500 ms. Editing or changing the insertion position or selection
restarts the visible phase. Reduced motion keeps the caret steady. The caret
also stays steady while an input method is composing text. The host still gets
the caret's location during the hidden phase.

Blur, disabling and read-only mode hide the insertion caret. A focused read-only
field can still highlight and copy a selection. The SDL3 host also hides the
caret while its window is inactive. Returning to the window starts a fresh
visible phase and preserves the field focus and selection. The same policy
applies in the editable parts of Input Group, ComboBox, Command and NumberInput
and to masked password fields. OtpInput uses the same blink defaults for its
editable cells with a separate [host-clock deadline](OTP.md).
A deadline-aware host can sleep between the two edges per second using
`cui_get_redraw_schedule()`. Existing hosts can continue honoring
`cui_needs_redraw()` to keep the caret animating. [Host scheduling](CORE.md#redraw-scheduling)

## Default keyboard editing

| Keys | Input | Textarea and Editor |
| --- | --- | --- |
| Ctrl+A or Command+A | Select all | Select all |
| Left/Right | Move by grapheme | Move by grapheme |
| Ctrl+Left/Right or Alt+Left/Right (Option on Mac) | Move by Unicode word segment | Move by Unicode word segment |
| Home/End | Move to the value edges | Move to the visual row edges |
| Ctrl+Home/End | Move to the value edges | Move to the document edges |
| Command+Left/Right | Move to the value edges | Move to the visual row edges |
| Command+Up/Down | Move to the value edges | Move to the document edges |
| Shift with a movement key | Extend selection | Extend selection |
| Up/Down | Keep the caret in place | Move between visual rows |
| Page Up/Down | Keep the caret in place | Move by a viewport of visual rows |
| Ctrl or Alt+Backspace/Delete | Delete by word | Delete by word |

Command refers to the host's Meta modifier. Command-arrow navigation accepts
Shift for selection. Ctrl and Alt retain their word movement on Left/Right.
The drawing-free edit engine uses logical lines, while styled multiline fields
use measured rows for Command+Left/Right.

The text fields in Input Group, Form and Settings use the Input defaults.
Command and ComboBox use plain Up/Down to navigate their result lists. An open
ComboBox also uses plain Home/End for its list. Shift or Ctrl with Home/End
edits the query selection or caret, even while suggestions are open.
Command+Up/Down and Command+Shift+Up/Down act on the query in either control.
Editable NumberInput shares the horizontal
navigation and selection keys, and uses Up/Down to step its value. OtpInput and
TimeField use keyboard navigation specific to their cells or segments.

The drawing-free `cui_base_input_ex` accepts a host-defined pointer-to-byte-offset callback and reduces pointer, keyboard, text and clipboard events in order. Readonly fields allow navigation, selection and copying while rejecting mutations. Disabled fields ignore input. Semantics carry readonly, required, invalid and multiline states. Validation flags are controlled by the application; this API does not infer validation rules.

Control/Meta+C copies the selection; X removes it only after a successful copy; V validates and inserts the returned UTF-8 text atomically. Missing/rejected clipboard access reports `CUI_EDIT_CLIPBOARD_UNAVAILABLE`, preserving the text. Control/Meta+Z, Shift+Z and Y use bounded editor history. `cui_edit_apply_event` lets other compound inputs preserve their own event ordering. Clipboard integration belongs to the host. The [WASM gallery](WEB_GALLERY.md) uses trusted browser copy, cut and paste events for these shortcuts in its text fields. The separate [IME guide](IME.md) covers preedit, commit and host caret geometry.

The gallery also accepts direct browser clipboard commands on a focused
public Input with a single selection. It routes Cut and Paste through the
same CUI validation and undo history used by other edits.

For work triggered by Enter, use the [retained Submit event](INPUT_SUBMIT.md).
Change reports applied edits. Use `on_text_change` in Python, JavaScript,
TypeScript and Rust or `OnTextChange` in Go to receive a copied text snapshot
during dispatch after step.
[Python release draft](BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md#handle-applied-text-changes) ·
[JavaScript and TypeScript release drafts](BRIDGE_VALUE_NOTIFICATIONS_JS.md#handle-applied-text-changes) ·
[Go release draft](BRIDGE_VALUE_NOTIFICATIONS_GO.md#handle-applied-text-changes) ·
[Rust release draft](BRIDGE_VALUE_NOTIFICATIONS_RUST.md#handle-applied-text-changes)

### Undo and redo in retained fields

Plain retained Input, Input Group, Textarea and Editor support Ctrl or Command+Z
for undo. Add Shift to redo, or use Ctrl or Command+Y. Undo and redo restore text
and selection and report the usual Change. The bridge reserves up to 32 KiB per
field for history, which holds six undo steps on supported builds. Consecutive
typing can share a step. Password fields have no undo history.

Replacing the value with `cui_bridge_set_text` starts a new history at the
supplied value. Writing back identical text, such as when mirroring Change,
preserves the existing history. Immediate C editors use the history budget
chosen in `cui_edit_config`. [Editor storage](EDITING.md)

### Set the default clipboard in immediate C

Register a clipboard provider once per context, on the UI thread between frames.
This example uses the optional SDL3 adapter's existing clipboard callbacks.

```c
#include <cui/cui_platform.h>
#include <cui/cui_sdl3.h>

bool install_clipboard(cui_context *ui, cui_sdl3 *host) {
    cui_platform clipboard = cui_sdl3_clipboard_interface(host);
    return cui_set_edit_clipboard(ui, &clipboard);
}
```

CUI copies the callback table. Keep the host alive while the context uses it
and call `cui_set_edit_clipboard(ui, NULL)` before removing the host. Callbacks
run synchronously on the UI thread. An explicit field provider overrides the
default. Set that field's clipboard option to the address of a live
zero-initialized `cui_platform` to disable clipboard access for that field.
NumberInput and Combobox use the context default directly. An immediate app can
[reserve a specific shortcut](#override-a-shortcut-in-immediate-c) on those fields.

### Use the clipboard in retained SDL apps

The SDL provider connects Input, Input Group, Textarea, Editor, Command search,
Combobox query and NumberInput to the system clipboard. Ctrl or Command with C, X or V copies,
cuts or pastes plain text. Copy leaves the value intact. Cut and paste use the
same Change notifications as other edits. An empty clipboard leaves text and
selection intact.

Read-only fields allow copying and keep their contents. Password fields accept
paste and block copy and cut before sending data to SDL. Applications can still
call `cui_bridge_clipboard_set` and `cui_bridge_clipboard_get` for explicit
clipboard actions on the UI thread between frames.
[Binding clipboard services](BINDING_BUILDERS.md#theme-clipboard-and-speech-services)

### Override a shortcut in immediate C

After `cui_begin_frame` and before submitting a field, match the key and target
ID in the routed events. Use `cui_consume_event` to suppress the built-in
handler for that event. This example reserves Ctrl+A for one field while
leaving its other shortcuts enabled.

```c
size_t count;
const cui_event *events = cui_frame_events(ui, &count);
for (size_t i = 0; i < count; ++i) {
    const cui_event *event = &events[i];
    if (!cui_event_consumed(ui, i) && cui_event_target(ui, i) == field_id &&
        event->type == CUI_EVENT_KEY_DOWN && event->key == CUI_KEY_A &&
        event->modifiers == CUI_MOD_CTRL && !event->ime_composing &&
        !event->prefer_character_input) {
        cui_consume_event(ui, i);
    }
}
```

Custom compound Input reducers can use `delegate_up_down` and the base
`delegate_home_end` option to handle those keys themselves, including
modified versions.

### Override a shortcut in retained C

Call `cui_bridge_set_suppressed_edit_keys_v1` between steps with a field handle
and up to 32 key and modifier pairs. It copies the list and replaces that
field's previous list. Pass `NULL, 0` to restore its defaults. Each entry
matches a key-down, including a repeat, with exactly those modifiers.
For example, a Ctrl+A override still allows Cmd+A and Ctrl+Shift+A.

Supported nodes are Input, Textarea, Editor, Input Group and NumberInput.
Configure a Form's actual field control by its handle. The same API accepts
arrows, Home/End, Page Up/Down, Backspace and Delete. A/Z/Y/C/X/V require Ctrl
or Cmd. For NumberInput, overriding the Up/Down keys also disables stepping
for those chords. Tab continues to follow the field's existing focus policy.
Built-in Settings fields and the embedded editors in ComboBox, Command,
TimeField and OtpInput have their own keyboard policies.

The filter applies to the field that received the event after focus routing.
It leaves text input, IME, key-up, pointer and accessibility input alone.
It does not deliver an app shortcut event or intercept OS defaults. To attach
your own shortcut action, handle the chord in the host that forwards keyboard
input to CUI.

This headless example suppresses Ctrl+A on one field and uses the ordinary
key queue to show the effect. Compile it against the retained C bridge.
In a native app, physical key events go through the same field filter.

```c
#include <cui/cui_bridge.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void check(cui_bridge_status status) {
    if (status != CUI_BRIDGE_OK) {
        fprintf(stderr, "CUI status %d\n", (int)status);
        exit(EXIT_FAILURE);
    }
}

int main(void) {
    const cui_bridge_options options = {
        .struct_size = sizeof options,
        .abi_version = CUI_BRIDGE_ABI_VERSION,
        .backend = CUI_BRIDGE_BACKEND_NONE,
        .width = 480,
        .height = 240
    };
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    check(status);
    cui_bridge_node root, title;
    check(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", &root));
    check(cui_bridge_node_create(app, root, CUI_BRIDGE_INPUT, "title", &title));
    check(cui_bridge_set_text(app, title, "Release notes"));
    const cui_bridge_key_chord_v1 suppressed_keys[] = {{CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL}};
    check(cui_bridge_set_suppressed_edit_keys_v1(app, title, suppressed_keys, 1));
    check(cui_bridge_step(app, 0));

    cui_bridge_rect bounds;
    check(cui_bridge_node_bounds(app, title, &bounds));
    float x = bounds.x + 10, y = bounds.y + 10;
    check(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y));
    check(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y));
    check(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_END, 0, 0));
    check(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL, 0));
    check(cui_bridge_queue_text(app, " updated"));
    check(cui_bridge_step(app, 0));
    char text[64];
    uint32_t required;
    check(cui_bridge_get_text(app, title, text, sizeof text, &required));
    puts(text);
    cui_bridge_destroy(app);
    return strcmp(text, "Release notes updated") == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
```

### Override a shortcut from Python, JavaScript or TypeScript

Call `app.supports_edit_shortcuts()` before applying an override or queuing
an extended key such as `home` or `a`. Call
`field.suppress_edit_keys(chords)` before mounting or between frames.
The builder copies the pairs. Omit the list or pass an empty list to restore
defaults. The app key queue and chord list use the same modifier bits.
Shift is 1, Ctrl 2, Alt 4 and Meta 8. With an older provider, an empty list keeps
ordinary editing available.

These examples build an editable title that ignores Ctrl+A and a second
field that keeps select-all. Run with no arguments for a headless check.
Pass the path to a font as the first argument to open the window on an
SDL-enabled build. The binding guide has the build and import commands.
[Build Python and Node bindings](BINDING_BUILDERS.md#dependencies-and-compiler)

#### Python editing example

```python
import sys

from cui_bridge import App, column, input, label

CTRL = 2
font = sys.argv[1] if len(sys.argv) > 1 else None
with App(backend="sdl" if font else "none", font_path=font, title="Editing shortcuts") as app:
    if not app.supports_edit_shortcuts():
        raise RuntimeError("Upgrade the CUI bridge to enable field shortcuts")
    title = input("title", "Release notes").suppress_edit_keys([("a", CTRL)])
    notes = input("notes", "General notes")
    app.mount(column().children(
        label("Title · Ctrl+A reserved"), title,
        label("Notes · standard shortcuts"), notes,
    ))
    if font:
        app.run()
    else:
        app.step()
        x, y, _, _ = app.bounds(title)
        app.queue_pointer("down", x + 10, y + 10)
        app.queue_pointer("up", x + 10, y + 10)
        app.queue_key("down", "end")
        app.queue_key("down", "a", CTRL)
        app.queue_text(" updated")
        app.step()
        assert title.current_text() == "Release notes updated"
        print(title.current_text())
```

#### Node editing example

```javascript
const assert = require('node:assert/strict');
const {App, column, input, label} = require('@cui/native');

const CTRL = 2;
const fontPath = process.argv[2];
const app = new App({backend: fontPath ? 'sdl' : 'headless', fontPath, title: 'Editing shortcuts'});
try {
  if (!app.supports_edit_shortcuts()) throw new Error('Upgrade the CUI bridge to enable field shortcuts');
  const title = input('title', 'Release notes').suppress_edit_keys([['a', CTRL]]);
  const notes = input('notes', 'General notes');
  app.mount(column().children(
    label('Title · Ctrl+A reserved'), title,
    label('Notes · standard shortcuts'), notes,
  ));
  if (fontPath) {
    app.run();
  } else {
    app.step();
    const {x, y} = title.bounds();
    app.pointer('down', x + 10, y + 10).pointer('up', x + 10, y + 10)
      .key('down', 'end').key('down', 'a', CTRL).text_input(' updated').step();
    assert.equal(title.current_text(), 'Release notes updated');
    console.log(title.current_text());
  }
} finally {
  app.dispose();
}
```

TypeScript uses the same builder with the `EditKeyChord` type for a reusable
list of exact key and modifier pairs.

```typescript
import {input, type EditKeyChord} from '@cui/native';

const titleChords: readonly EditKeyChord[] = [['a', 2]];
export const title = input('title', 'Release notes').suppress_edit_keys(titleChords);
```

### Override a shortcut from Go or Rust

In Go, probe `app.SupportsEditShortcuts()`, configure the builder with
`SuppressEditKeys`, and use `SetSuppressedEditKeys(nil)` to restore defaults
on a mounted field. The same `Key` constants work with `QueueKey`.
[Go setup](GO_BUILDERS.md)

In Rust, probe `app.supports_edit_shortcuts()` before configuring the builder
or calling `app.suppress_edit_keys(node, chords)`. Pass an empty slice on a
supported provider to restore defaults. Use `EditShortcutKey` with
`app.edit_key` to queue extended editing keys. The original `Key` and
`app.key` still accept their original keys on older providers.
[Rust setup](RUST_BUILDERS.md)

Both examples mount two text fields and print `Release notes updated`.
The first field reserves Ctrl+A. The second keeps select-all.

#### Go editing example

```go
package main

import (
	"fmt"

	"github.com/mattmezza/cui/bindings/go/cui"
)

func check(err error) {
	if err != nil {
		panic(err)
	}
}

func main() {
	app, err := cui.New(cui.Options{Width: 480, Height: 240})
	check(err)
	defer app.Close()
	supported, err := app.SupportsEditShortcuts()
	check(err)
	if !supported {
		panic(cui.ErrEditShortcutsUnavailable)
	}

	title := cui.Input("title").Text("Release notes").SuppressEditKeys(
		[]cui.EditKeyChord{{Key: cui.KeyA, Modifiers: cui.ModCtrl}},
	)
	notes := cui.Input("notes").Text("General notes")
	check(app.Mount(cui.Column("root").Children(title, notes)))
	check(app.Step(0))
	bounds, err := app.Bounds(title)
	check(err)
	x, y := bounds.X+10, bounds.Y+10
	check(app.QueuePointer(cui.PointerDown, x, y))
	check(app.QueuePointer(cui.PointerUp, x, y))
	check(app.QueueKey(cui.KeyDown, cui.End, 0, false))
	check(app.QueueKey(cui.KeyDown, cui.KeyA, cui.ModCtrl, false))
	check(app.QueueText(" updated"))
	check(app.Step(0))
	text, err := app.Text(title)
	check(err)
	fmt.Println(text)
}
```

#### Rust editing example

```rust
use cui_builders::{App, EditKeyChord, EditShortcutKey as EditKey, Error, Kind, Phase};

fn main() -> Result<(), Error> {
    const CTRL: u32 = 2;
    let mut app = App::headless(480., 240.)?;
    if !app.supports_edit_shortcuts() {
        return Err(Error::EDIT_SHORTCUTS_UNAVAILABLE);
    }

    let root = app.root(Kind::Column, "root")?;
    let title = app.build_child(root, Kind::Input, "title")?
        .text("Release notes")?
        .suppress_edit_keys(&[EditKeyChord { key: EditKey::A, modifiers: CTRL }])?
        .finish();
    let notes = app.child(root, Kind::Input, "notes")?;
    app.text(notes, "General notes")?;
    app.step(0.)?;
    let bounds = app.bounds(title)?;
    let (x, y) = (bounds.x + 10., bounds.y + 10.);
    app.pointer(Phase::Down, x, y)?;
    app.pointer(Phase::Up, x, y)?;
    app.edit_key(true, EditKey::End, 0, false)?;
    app.edit_key(true, EditKey::A, CTRL, false)?;
    app.queue_text(" updated")?;
    app.step(0.)?;
    println!("{}", app.editable_text(title)?);
    Ok(())
}
```

`tests/unit/test_input.c` checks UTF-8 clipboard round trips, copy failure, invalid paste, readonly and disabled behavior, semantic state, ordered undo/redo, variable-width pointer selection, captured dragging, all four themes, caret/selection draw geometry and horizontal scrolling. Its base-only target links core/base/editor without styled or theme objects. Existing editing property tests continue to exercise history and UTF-8 validity.

`cui_input_paint` exposes presentation without reducing events or registering a second textbox semantic. Compound components can run their own reducer once and reuse the caret/selection appearance. `cui_input_viewport_id` and the drawing-free `cui_base_input_hit_test` geometry helper let their reducers share measured pointer positioning. Tests prove painting alone leaves queued edits untouched and composition inserts each character once.

## Source sizes and fixed-height centering

`cui_input_options.size` defaults to `CUI_INPUT_MEDIUM` (zero), with SMALL, LARGE, XSMALL and CUSTOM choices. `cui_input_measure` exposes the preset and explicit refinements before box typography. Presets use `density` when positive, otherwise `theme.font_size / 16`:

| Size | Height | Font | Horizontal padding | Vertical padding | Line box |
| --- | ---: | ---: | ---: | ---: | ---: |
| XS | 20 | 12 | 4 | 0 | 20 |
| S | 24 | 14 | 8 | 2 | 20 |
| M | 32 | 14 | 10 | 8 | 20 |
| L | 44 | 16 | 12 | 10 | 20 |

Custom size sets the height directly and font to `custom_size * .875`, with horizontal/vertical padding 8/2 at the selected density. A positive `height` refines the frame height; `custom_height` also allows exact zero. Invalid/nonfinite metrics are rejected before interaction. The horizontal text inset includes the one-pixel border when present. The source single-line child has a fixed 20px line height and its row frame centers it on the cross axis: Medium's vertical padding does not enlarge its 32px frame. Actual glyph measurement is centered inside that line box. Numeric and custom compound renderers can reuse this through `cui_input_paint`.

`name` labels the semantic node and is no longer painted as a second row. This corrects the previous Input appearance. `no_appearance` suppresses the frame surface/border; `no_border` keeps the surface. Focus/invalid border colors remain separately controlled. There is no outer source focus shadow yet. `text_align` supports Start, Center and End. Both growing and fixed-width fields align text in the current layout pass. Selection uses `theme.selection` without changing the foreground, and the caret uses independent `theme.caret` with source height 85% of the line box. Disabled appearance uses input background at 20% alpha and muted foreground at 50% alpha. Complete bidi caret and selection geometry and native context menus remain open.

Growing single-line inputs now align text through the current layout pass. Their inner content no longer uses a previous-frame viewport width as a minimum, so changing parent width or horizontal padding does not force a stale viewport size. Headless tests cover left, center and right alignment on the first frame and after shrink/grow transitions with changing padding; the regression fails against the previous implementation.

Single-line inputs render both their value and placeholder as one unwrapped line,
including when the host supplies only a measurement callback. The content viewport
clips overflow; focused values scroll horizontally to keep the caret visible.
A long placeholder does not increase the input height or wrap into extra lines.

Growing single-line fields (`width = -1`) constrain long populated values to the
resolved frame width on the first frame and after parent resizing. The outer and
text-viewport clips remain active; InputGroup prefix/suffix segments retain their
widths. An extra internal layout row provides this containment.

### Use the box's typography

Give an integrated single-line field the same typography as the rest of
its form. This example uses a family ID registered by the host and grows
with its parent.

```c
cui_begin_box(ui, search_panel, (cui_box){.width = -1, .gap = 8});
if (cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
        .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_FONT_SIZE |
                  CUI_TEXT_DEFAULT_LINE_HEIGHT | CUI_TEXT_DEFAULT_WEIGHT,
        .font_size = 18,
        .line_height = 26,
        .style = {.family = body_family, .weight = CUI_TEXT_WEIGHT_SEMIBOLD}
    })) {
    cui_label(ui, &theme, cui_string("Search"));
    cui_input_ex(ui, input_id, &theme, cui_string("Search"), edit, &state,
                 (cui_input_options){.width = -1,
                                     .placeholder = cui_string("Search projects")});
}
cui_end_box(ui);
```

The default Medium field takes a positive scoped font size and scales its
preset line height proportionally. Other legacy sizes and explicit
`design_size` values keep their font size. A scoped line height applies to
any preset. Set it to zero for the provider's natural line height.
The automatic frame height grows with a taller line. Explicit heights
and each preset's horizontal padding still apply. Scoped foreground colors
the enabled value. The placeholder and disabled value retain the theme's
muted colors. Selection, caret, and focus colors remain theme-controlled.

`cui_input`, `cui_input_ex`, and `cui_input_events` sample the box scope when
the field is submitted. The same type drives pointer hit testing, scrolling,
selection, IME positioning and paint. A masked field shapes its bullet display
with the scoped style. The box scope leaves its edit and redaction contracts
intact. `cui_input_paint` with a separately supplied reducer uses explicit
metrics. [Input Group](FORMS.md#share-typography-across-the-field-and-addons) also
uses the box scope. Other compound controls follow their own typography rules. Retained standalone fields can inherit the existing Row and Column
size and color defaults. For the full scope and local resets, see the
[typography guide](TYPOGRAPHY.md#share-typography-with-a-box).

### Follow the current parent width

Set `width = -1` inside a parent sized by your layout. During a resize, the
viewport uses its current width for horizontal scroll, selection paint, the
caret and the IME anchor. Long values scroll from the start edge. Center and
End take effect when the text fits. A placeholder aligns by its own width.

```c
/* Within the sized parent, during submission. Retain edit and state. */
cui_input_result result = cui_input_ex(ui, input_id, &theme, cui_string("Name"),
    edit, &state, (cui_input_options){.width = -1});
/* After cui_end_frame, if your application needs the actual scroll offset. */
float painted_scroll;
bool has_painted_scroll = cui_input_scroll_x(ui, input_id, &painted_scroll);
```

The optional query returns true for the growing single-line viewport in the
latest successful frame, including a field composed by InputGroup. It leaves
its output untouched during submission and when the viewport is absent or the
frame fails. Fixed-width fields continue to update `state.scroll_x` at
submission. Growing fields also keep that synchronous update, then reconcile
the last painted offset on the next submission when the supplied scroll is
unchanged. An explicit change to the supplied scroll is honored. The layout
pass retains no pointer to the caller’s state.

Each admitted growing viewport uses one bounded Core resource for this placement.
Resource exhaustion is reported as `CUI_ERROR_CAPACITY`. The C query has no
handwritten Python, Node, Go or Rust facade. The single-line behavior does not
cover same-frame multiline rewrap or animated width overrides. See the
[resize design and regression](design/INPUT_GROW_WIDTH.md).

## Configure retained Input in C

Place a filter field directly above a height-filling TextView or DataTable
in a definite Column. The Column first reserves the Input's resolved height,
including scoped typography when height is automatic. Resizing keeps the
editor focused and the viewport sized to the room below it.
[Responsive workspace](RESPONSIVE_LAYOUT.md#fill-the-height-between-a-toolbar-and-a-status-bar)

Use the retained bridge when the application owns a tree of widgets and handles
copied events between steps. This function adds a growing single-line Input to
an existing Column or Form item.

```c
#include <cui/cui_bridge.h>

cui_bridge_status add_city_input(cui_bridge_app *app, cui_bridge_node parent,
                                 cui_bridge_node *field) {
    const cui_bridge_input_layout_v1 layout = {
        .struct_size = sizeof layout,
        .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1,
        .width = -1,
        .design_size = CUI_BRIDGE_SIZE_BASE,
        .text_align = CUI_BRIDGE_INPUT_ALIGN_START_V1,
    };
    cui_bridge_status status =
        cui_bridge_node_create(app, parent, CUI_BRIDGE_INPUT, "city", field);
    if (status == CUI_BRIDGE_OK) {
        status = cui_bridge_input_configure_layout_v1(app, *field, &layout);
        if (status == CUI_BRIDGE_OK)
            status = cui_bridge_input_set_placeholder_v1(app, *field, "Enter a city");
        if (status != CUI_BRIDGE_OK)
            (void)cui_bridge_node_remove(app, *field);
    }
    return status;
}
```

Call these functions on the owner thread between steps. Size accepts the
shared scale from `CUI_BRIDGE_SIZE_XS` through `CUI_BRIDGE_SIZE_9XL`.
`CUI_BRIDGE_SIZE_INHERIT` selects the original Input metrics. Width zero uses
280 logical pixels, and height zero follows the size. Positive dimensions can
be up to 4096 logical pixels. In a definite retained Row, width `-1` takes
an equal share of the remaining width. A fixed or default width leaves the
rest of that width for growing siblings, including multiline text.
[Editing row example](RESPONSIVE_LAYOUT.md#reflow-an-editing-row)

Select Start, Center or End alignment with
`text_align`. Set `CUI_BRIDGE_INPUT_READONLY_V1` in `flags` to allow focus,
navigation and selection while preventing edits.

The bridge copies the layout and up to 4096 bytes of valid UTF-8 placeholder
text. Passing `NULL` to the layout setter restores the default layout while
keeping the placeholder. Pass an empty string to the placeholder setter to
clear it. The getter returns the stored descriptor or the defaults.
Configuration preserves the edit value, history, and event queue. Keep using
`cui_bridge_poll_event_ex` for one copied Change record per changed field per
step.

The built-in Settings renderer owns its text fields and uses detail text as
the field title. Its fields return `CUI_BRIDGE_INVALID_STATE` from these
functions.

## Mask a retained C password field

Call `cui_bridge_input_enable_password_v1` immediately after creating an
Input or InputGroup, before the first successful value write or the first
step that submits the field. Pass `CUI_BRIDGE_INPUT_CURRENT_PASSWORD_V1`
when asking for an existing password or `CUI_BRIDGE_INPUT_NEW_PASSWORD_V1`
when asking the user to create one. The choice is fixed for that node.

```c
cui_bridge_status status = cui_bridge_input_enable_password_v1(
    app, field, CUI_BRIDGE_INPUT_CURRENT_PASSWORD_V1);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_input_set_submit_notifications_v1(app, field, 1);
```

The field masks typed and composing text, reports its password purpose to
the host, and disables Copy, Cut and undo history. Use a descriptive node
key for its accessibility name. The accessibility node omits the value. Continue to use `cui_bridge_set_text` for silent owner
writes or to clear the field. Read the live value with
`cui_bridge_input_copy_password_v1` only when your app needs it. If the
buffer is too small, retry with the reported capacity including NUL.
The maximum is 4097 bytes including NUL. Keep this buffer out of logs and
release it promptly after use. The app and host still handle input in
ordinary process memory.

Change and Submit carry no password string or byte count. The older queue
views represent the redacted text as an empty string. A wide collection poll
can distinguish password Change from a plain empty value. Submit keeps its
available input evidence and clears `CUI_BRIDGE_INPUT_SUBMIT_HAS_TEXT_V1`.
When handling submissions after step, the password copy returns the current
live value. If two submissions arrive in one step, each has its own input
evidence and neither carries a historical password snapshot.

Settings-owned editors continue using plain Input. The Python, JavaScript,
TypeScript, Go and Rust builders currently expose plain text fields.

Run the [C password example](../bindings/bridge/examples/password_input.c)
in the existing CMake build. It demonstrates submitting and clearing a masked
field without printing the value.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_password_input_example
./build/bridge_password_input_example
```

With an SDL-enabled provider, pass a font path to the executable to run the
native window. [Compiler and native dependencies](BINDING_BUILDERS.md#dependencies-and-compiler) ·
[Change and Submit wire contract](BRIDGE_VALUE_NOTIFICATIONS.md#redacted-password-changes)

## Configure an Input in Python, JavaScript or TypeScript

`input_layout` copies replacement options. In Python call it with keyword
arguments or with no arguments to restore defaults. In JavaScript or
TypeScript pass an options object, `null`, or omit the argument. Use
`placeholder("")` to clear the hint independently. It accepts up to 4096
UTF-8 bytes. `on_change` continues to deliver the copied text for each step
that changes the value. On older providers the standard Input can still
be edited. Probe `supports_input_layout()` before using the optional layout
or placeholder.

This City form fills its column and updates a Label when you edit the
value. Follow the [binding setup guide](BINDING_BUILDERS.md) to install your
language binding. Set `CUI_FONT` to a local TTF or OTF font to open an SDL
window. With that variable unset the examples run one headless step.

```python
import os
from cui_bridge import App, column, input, label

font = os.environ.get("CUI_FONT")
with App(backend="sdl" if font else "none", font_path=font,
         width=520, height=220, title="City form") as app:
    status = label("No city entered")
    city = input("city").on_change(lambda event: status.label(event.text or "No city entered"))
    if app.supports_input_layout():
        city.input_layout(width=-1, design_size="lg").placeholder("Enter a city")
    app.mount(column().gap(12).children(label("City"), city, status))
    if font:
        app.run()
    else:
        app.step()
```

```javascript
const { App, column, input, label } = require('@cui/native');

const font = process.env.CUI_FONT;
const app = new App({
  backend: font ? 'sdl' : 'headless', fontPath: font,
  width: 520, height: 220, title: 'City form',
});
try {
  const status = label('No city entered');
  const city = input('city').on_change(event => status.label(event.text || 'No city entered'));
  if (app.supports_input_layout()) {
    city.input_layout({width: -1, design_size: 'lg'}).placeholder('Enter a city');
  }
  app.mount(column().gap(12).children(label('City'), city, status));
  if (font) app.run();
  else app.step();
} finally {
  app.dispose();
}
```

The TypeScript definitions expose `InputLayout` for the options object.

## Configure an Input in Go or Rust

These examples add a City field to a retained Column and print each committed
text change. Use `CUI_FONT` to open an SDL window. The default runs headlessly.
See [Go setup](GO_BUILDERS.md) and [Rust setup](RUST_BUILDERS.md) for native
features and linker requirements.

Save this as `city.go` in your Go module and run `go run city.go`. Include
`-tags cui_native` when running the native example on Linux.

```go
package main

import (
    "fmt"
    "os"

    cui "github.com/mattmezza/cui/bindings/go/cui"
)

func main() {
    font := os.Getenv("CUI_FONT")
    app, err := cui.New(cui.Options{
        Native: font != "", FontPath: font, Title: "City form", Width: 520, Height: 220,
    })
    must(err)
    defer app.Close()

    city := cui.Input("city").OnChange(func(event cui.Event) {
        fmt.Println(event.Text)
    })
    supported, err := app.SupportsInputLayout()
    must(err)
    if supported {
        city.InputLayout(&cui.InputLayout{Width: -1, DesignSize: cui.LG}).
            Placeholder("Enter a city")
    }
    must(app.Mount(cui.Column("root").GapPx(12).Children(cui.Label("City"), city)))
    if font != "" {
        must(app.Run(1.0 / 60.0))
    } else {
        must(app.Step(1.0 / 60.0))
    }
}

func must(err error) {
    if err != nil {
        panic(err)
    }
}
```

In Go, use `SetInputLayout(nil)` and `SetPlaceholder("")` to reset layout
and hint independently. The `Set` methods return errors directly.

For Rust, save this as `src/main.rs` in a binary crate using
`cui-builders`. Run `cargo run` or add `--features cui-builders/native`
to enable the native host.

```rust
use cui_builders::{App, DesignSize, InputLayout, Kind, Result};

fn main() -> Result<()> {
    let font = std::env::var("CUI_FONT").ok().filter(|path| !path.is_empty());
    let mut app = match &font {
        Some(path) => App::sdl(520., 220., "City form", path)?,
        None => App::headless(520., 220.)?,
    };
    let root = app.build_root(Kind::Column, "root")?.gap_px(12.)?.finish();
    app.build_child(root, Kind::Label, "heading")?.text("City")?;
    let supported = app.supports_input_layout();
    let mut city = app.build_child(root, Kind::Input, "city")?;
    if supported {
        city = city.input_layout(Some(InputLayout {
            width: -1.,
            design_size: DesignSize::Lg,
            ..InputLayout::default()
        }))?.placeholder("Enter a city")?;
    }
    city.on_change_event(|event| {
        println!("{}", event.text);
    })?;
    if font.is_some() {
        app.run()?;
    } else {
        app.step(1. / 60.)?;
    }
    Ok(())
}
```

For live updates, Rust exposes `app.input_layout(node, options)` and
`app.set_input_placeholder(node, text)`. Pass `None` or an empty string
to reset the respective option.
