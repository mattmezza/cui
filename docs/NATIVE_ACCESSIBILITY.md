# Optional Linux native accessibility

This backend publishes completed CUI semantic snapshots through pinned AccessKit
and executes targeted Focus/Click through Core's accessibility action queue.
The opt-in numeric mode also forwards Value requests to typed Slider thumbs.
The automated Linux X11 test uses a real SDL3 window and independent libAT-SPI
client over D-Bus and covers the actions described here. Orca and physical
screen-reader acceptance remain open.
Windows/macOS adapters and Wayland screen extents are not implemented here.

Immediate and retained C apps can also opt in to Linux desktop contrast and
reduced-motion settings. This uses the SDL adapter and GIO independently of AccessKit.
[Linux desktop preferences](SDL_SYSTEM_APPEARANCE.md#linux-contrast-and-reduced-motion)

## Build and use

Ordinary builds keep `CUI_BUILD_ACCESSIBILITY=OFF` and do not inspect the cache,
invoke Rust or fetch dependencies. Explicitly prebuild the pinned archive with
Python 3.11+ and Rust 1.85+/Cargo, then enable the optional Linux adapter:

```sh
python3 scripts/build_accesskit.py
cmake -S . -B build -G Ninja -DCUI_BUILD_ACCESSIBILITY=ON
cmake --build build
python scripts/test_local.py --build-dir build -R accessibility
cmake --install build --prefix /your/local/prefix
```

CMake imports the existing archive and verifies its SHA-256 against the build
receipt. It also checks the pinned source archive, lockfile, extensions and
private header. Rerun the builder to refresh a cache created before the current AT-SPI
extension. The installed `share/cui/licenses/accesskit/accesskit-build.json`
identifies the local binary, ownership shim and AT-SPI patches by checksum. This is a host-built
Linux package; cross compilation is rejected. Native runtime tests additionally
require SDL3/Freetype/HarfBuzz, libAT-SPI, DBus/gdbus and Xvfb. CMake reports when
those tests are omitted, while the portable snapshot/action tests remain available.

The standalone harness also remains available via
`cmake -S backends/accesskit -B build-accesskit -G Ninja`. It is a validation
harness rather than the installation/package entry point.
Use `--cache PATH` and `-DACCESSKIT_CACHE=PATH` together for another private cache.
Nothing installs globally. The script verifies the archive, every cached source
file and Cargo.lock, and uses `cargo build --release --locked`. A private Cargo
path override extends the states, relations and text operations in the pinned
adapter. The override keeps the locked dependency graph. The local extensions have
checksums in `backends/accesskit/extension.json` and the cache's
`cui-extension.json`. [Cargo path overrides](https://doc.rust-lang.org/cargo/reference/overriding-dependencies.html#paths-overrides)
See [dependency metadata](../third_party/accesskit/README.md) for licenses and
binary-distribution notice requirements.

Create one `cui_accessibility` per window. On the UI thread:

```c
cui_accessibility *a = cui_accessibility_create((cui_accessibility_config){0});
/* Each frame, before begin_frame: */
cui_accessibility_drain(a, ui);
/* poll host input, begin/build/end the ordinary CUI frame */
cui_accessibility_window window;
if (cui_sdl3_accessibility_window(host, &window))
    cui_accessibility_update(a, ui, window); /* after end_frame */
/* On close, before destroying host/callback user: */
cui_accessibility_destroy(a);
```

Publish **every completed frame**, including removal frames. `update` rejects
Core errors and invalid UTF-8/NUL/nonfinite metadata atomically. Core errors are
sticky: handle them and call `cui_clear_error` according to Core's existing
contract. Never call update during a frame or race public operations with destroy.
The SDL helper only returns portable metadata; it adds no Rust/native bridge
linkage to the SDL library. Its borrowed title is copied by update. Other hosts
supply equivalent title/focus/outer/inner metadata themselves. Window coordinates
and semantic bounds must use the same logical units. X11 1x is tested; mixed-DPI
and decoration behavior require additional platform validation.

## Retained SDL applications

Build the shared bridge from the repository root after preparing the same
pinned AccessKit cache. Both build options are required.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_ACCESSIBILITY=ON -DCUI_BUILD_BRIDGE=ON -DCUI_REQUIRE_NATIVE=ON
cmake --build build --target cui_bridge
```

The shared provider automatically attaches AccessKit to visible retained SDL
windows on Linux with the X11 or Wayland driver. X11 is covered by the native
fixture. Wayland and physical screen readers still need validation. Use the
same app creation and event APIs. For example, run the existing Python
preferences UI with this provider:

```sh
PYTHONPATH=bindings/python CUI_BRIDGE_LIBRARY="$PWD/build/libcui_bridge.so" \
  python bindings/python/examples/boolean_callbacks.py "$PWD/third_party/inter/Inter-Regular.otf"
```

The bridge drains requests before frame submission and copies each successfully
rendered frame's semantics. It enables numeric actions for eligible controls
and reserves focused public text storage when the adapter starts.
When a focus scope closes during submission, Core drops its semantic nodes and
preserves the text values of nodes that remain.
Hiding withdraws the tree and drops any pending native requests. Showing
publishes a fresh tree after the next rendered frame. The host closes the
adapter before destroying its SDL window. A thread-safe, pointer-free SDL
queue event wakes an idle run loop. If the queue is full or rejects the wake,
the request stays pending until the next host frame. No foreign callback calls
Core or the retained application. Poll or dispatch the existing event queues
on the owner thread.

Adapter setup or snapshot errors leave the retained renderer usable. A rejected
snapshot preserves the last tree, withdraws its focused text and suspends numeric
actions under the usual adapter rules. Released prebuilt language SDKs and the built-in Go and Rust
static providers do not include this opt-in. Python, Node, Go in dynamic mode,
and Rust linked to a shared provider can select the root build through their
[binding setup](BINDING_BUILDERS.md). Their native screen-reader acceptance is
still open.

### Resizable divider values

With the [numeric host opt-in](#numeric-slider-actions), a native Resizable
divider appears as an AT-SPI Separator with its current position and reachable
limits in logical pixels. Set Current Value uses the same redistribution as
keyboard and pointer resizing and leaves focus in place. A fractional offset
can shrink an earlier pane if the adjacent pane is at its minimum. The enabled
divider emits the same copied Change and Commit notifications with an
accessibility source. Disabled dividers can still be read through AT-SPI.
The private X11 and D-Bus fixture exercises the fractional request and checks
that disabling the divider prevents further changes. Physical screen-reader
acceptance remains open.
[Resizable](RESIZABLE.md#set-a-divider-position-with-assistive-technology)

### Sheet resize values

A styled Sheet's resize handle exposes its adjustable width or height as a
Slider in logical pixels. With numeric actions enabled, AT-SPI Set Current
Value applies to Styled C, Root-managed and retained Sheet layouts. An
independent AT-SPI client on private X11 and D-Bus reads the limits, sets a
fractional width and verifies that focus and the saved width survive a fixed
range. Physical screen-reader acceptance remains open.
[Sheet resize](SURFACES.md#resize-a-sheet-with-assistive-technology)

### Sidebar actions

The retained SDL fixture uses an independent libAT-SPI client on private X11
and D-Bus. Clicking the disclosure button reveals nested Items and queues a
typed Disclosure with accessibility as its source. Clicking an enabled
descendant queues Sidebar Change followed by Item Click in the same frame,
while focus stays on the previously focused row. The disabled descendant
exposes neither Click nor Selectable.

The client reads Expandable and Expanded on the branch row and its caret.
Leaf rows omit both states. The disabled descendant omits Enabled and Sensitive.
The client also sends Component ScrollTo to reveal an overscan row in the body
with hidden scrollbars. It checks the new row bounds, unchanged focus and
selection, and an empty retained interaction queue.
Wayland and physical screen-reader announcements need separate acceptance.

## Focused public text

An immediate C host can reserve focused text storage once after creating the
context. Check the return value if your application needs this capability.
Then publish accessibility after each frame as shown above.

```c
bool reserved = cui_set_text_input_value_capacity_v1(ui, 4096);
```

The retained SDL provider with AccessKit reserves 4096 bytes automatically.
Enabled plain Input and Textarea publish their committed value and single
selection when focused, including in read-only mode. The main retained Input
and Textarea renderers use the node key as their accessible name when no
separate label is set. AT-SPI clients can
read the text, character count, caret and normalized selection. Range and caret
offsets are Unicode scalar indices. Newlines, including CRLF, stay in the text.
The AT-SPI line query follows Textarea's resolved visual rows, including soft
wrapping that changes on the resize frame. The adapter uses logical LF lines
when visual rows are unavailable. A trailing LF preserves the empty last row.
AT-SPI word queries use the editor's Unicode 17 word segmentation. Word ranges
typically include the whitespace before the following word. Soft wrapping and
internal run splits preserve those ranges. A word boundary within a grapheme
maps to that grapheme's start.
[AT-SPI text granularity](https://gnome.pages.gitlab.gnome.org/at-spi2-core/libatspi/method.Text.get_string_at_offset.html)

Styled Input and Textarea can also provide character and range extents and
map a point to a text offset. The adapter projects the renderer's shaped advance
boxes at the current frame's text origin. Input follows alignment and horizontal
scroll. Textarea uses its painted visual rows, including wrapping resolved
during resize. A painted character's advance box can extend beyond the viewport
edge. A line separator at the end of a measured row has zero advance.

Geometry requires one distinct, nonoverlapping shaped cluster per grapheme in
the measured row. Different scripts and fonts can use separate shaping runs.
Each run keeps its painted position and direction while text, selection and
line queries use logical order. Empty or off-screen Textarea rows, rows with
shared or overlapping clusters, and active composition keep their text without
extents. A range that spans a row without geometry has no range extent.
[AT-SPI character extents](https://gnome.pages.gitlab.gnome.org/at-spi2-core/libatspi/method.Text.get_character_extents.html)

Focused NumberInput also exposes its exact draft and single selection.
Styled NumberInput uses the same character geometry path. Native text
editing obeys the numeric draft grammar. A private Linux AT-SPI fixture
reads and edits a retained value above the precision of a semantic float
and observes one typed scalar Change. The textbox keeps its separate
step buttons. [NumberInput draft](NUMERIC.md#read-and-edit-the-focused-draft-with-assistive-technology)

Each snapshot copies at most 4096 value bytes. The copy, its terminator and
one byte per grapheme use the adapter's existing string bank. Admission reserves
room for the worst case of two bytes per value byte plus the terminator. Each
line uses one node from the existing `max_nodes` budget per run of up to 255
graphemes, with extra splits at shaping boundaries for rows with geometry.
The adapter links runs on the same line and stores two additional bytes per
visual row in the string bank. Word segmentation uses a bounded temporary
bitset when building the native tree. Optional geometry uses two floats and
one byte per grapheme and one placement record per row in the same string bank,
plus temporary shaping data for one row. If the extra runs exceed the node
budget, the adapter publishes the text without extents. With the value snapshot
enabled, Core can retain descriptions of up to 256 painted rows for a value of
at most 4096 bytes.
These descriptions count against its `resource_bytes` budget. Geometry
allocation failure leaves the text available. Invalid row
boundaries or exhausted row storage fall back to logical lines. If those lines
also exceed capacity, a grapheme exceeds 255 UTF-8 bytes, or a selection endpoint
falls inside a grapheme, the field keeps its semantics and withdraws Text. Losing field or window focus, entering a password mode, removing the
field or rejecting a snapshot also withdraws the value. IME preedit, formatted
values, inline tokens and multiple selections are
outside this projection. The plain single-selection Editor path shares the
Textarea model.

Read-only controls publish text, selection and available geometry without
starting an IME session. The adapter marks them ReadOnly and omits native
editing and selection actions. Changing editability retires prior text run
IDs. The normal keyboard selection and copy rules still apply.

For editable controls, AT-SPI SetCaretOffset and selection changes route through the UI thread and
the normal CUI input queue. The adapter translates AccessKit run positions to
UTF-8 bytes and rejects requests if their run IDs, focus generation or published
text have expired. Changes to visual line or shaping run boundaries retire the
old run IDs. The editor applies a selection only if the committed bytes
still match at that point in the input order. While IME composition is active,
the existing selection stays with the editor. A transport acknowledgement only
confirms submission. Read the next snapshot to observe the applied selection.
AT-SPI `EditableText.SetTextContents` requests a replacement of the entire
committed value. The adapter copies the request before returning to
AccessKit. All pending replacements together can hold 4097 bytes, including
terminators, within the normal action count limit. The editor processes the
request in input order and applies its own acceptance and capacity checks.
A stale request, rejected value or protected editor keeps its current text.
Read the next snapshot to observe the result.

AT-SPI `EditableText.InsertText` and `DeleteText` use the same ordered queue
for focused plain Input, Textarea, Combobox and Command queries. Pass Unicode
scalar offsets at grapheme boundaries. InsertText takes a UTF-8 byte count and
rejects a count that cuts a scalar in half. A count of `-1` inserts the whole string. DeleteText removes the
half-open range without using the clipboard. Both operations use CUI's
[atomic range edit](ACCESSIBILITY.md#request-a-selection-from-a-c-host), placing
the caret at the edit. Retained Input and Textarea record the mutation as one
undo step. The transport carries both end points along with the copied
replacement. Stale run IDs, invalid ranges and fields
that become read-only or lose focus cannot apply an edit. Acknowledgement
confirms submission. Read the next text snapshot to verify the range edit.
[AT-SPI InsertText](https://gnome.pages.gitlab.gnome.org/at-spi2-core/libatspi/method.EditableText.insert_text.html) · [AT-SPI DeleteText](https://gnome.pages.gitlab.gnome.org/at-spi2-core/libatspi/method.EditableText.delete_text.html)

For those same editable fields, `CopyText` copies a half-open character range
and `CutText` removes that range after a successful clipboard write.
`PasteText` inserts plain text at the requested character offset.
An empty paste preserves the field and its selection. Paste accepts up to 4096
NUL-free UTF-8 bytes and follows the field's usual validation and capacity
rules. Copy leaves the selection intact. A cut can leave the range copied if
subsequent field validation rejects deletion.

Retained SDL applications have a clipboard provider by default. Immediate hosts
can [register a context clipboard provider](INPUT.md#set-the-default-clipboard-in-immediate-c).
The clipboard is accessed only on the UI thread after the queued request
reaches the editor and its focus, text and composition still match. AT-SPI
acknowledges submission. Read the next text snapshot or system clipboard to
observe the effect. Read-only fields continue to support their local keyboard
copy path. Protected text and non-Linux accessibility adapters are outside
this clipboard coverage.
[AT-SPI CopyText](https://gnome.pages.gitlab.gnome.org/at-spi2-core/libatspi/method.EditableText.copy_text.html) · [AT-SPI CutText](https://gnome.pages.gitlab.gnome.org/at-spi2-core/libatspi/method.EditableText.cut_text.html) · [AT-SPI PasteText](https://gnome.pages.gitlab.gnome.org/at-spi2-core/libatspi/method.EditableText.paste_text.html)

## Modal navigation

The Linux adapter exposes only the active modal dialog's scope and its
descendants. A Dialog or AlertDialog semantic submitted inside the scope with
the same ID appears as the root and carries the AT-SPI Modal state. The
projection follows CUI's logical focus scopes through portals and nested
modals. Children whose semantic parent was hidden attach to the modal root.
Nonmodal overlays, keyboard-only focus traps and menu or listbox input scopes
leave their surrounding context exposed. A menu inside a modal dialog leaves
the dialog in the tree while the underlying application stays hidden.

Nodes hidden by a published modal use no native snapshot capacity. Their native
tokens expire and queued actions for them are discarded. When the modal closes,
the underlying nodes reappear with new tokens. Successful publications apply
these transitions. The adapter retains the previous tree on a rejected update.
The private Linux client verifies the Modal state and navigation through an
outer dialog, a portaled nested alert, and dismissal. The retained composition
tests verify the scope through nested Dialog, AlertDialog and Sheet lifecycles.
Platform-specific screen-reader announcements still need acceptance testing.

## Ownership, generations and actions

Defaults allocate two banks of up to 2048 semantic records and 65536 string bytes
per bank, plus 128 requests. Callers can configure larger bounds before create.
Creation returns null on size overflow/C allocation failure. `stats.native_active`
reports observed native activation; successful creation alone does not prove a
working desktop accessibility bus/client. Snapshot overflow preserves the
previous tree and tokens with focused text withdrawn, and reports
`CUI_A11Y_CAPACITY`. Names, descriptions and titles are deep copied.
Unchanged snapshots skip native tree allocations. Published changes currently
use full bounded tree updates; record/relationship lookup is linear, so large
trees should be profiled before increasing the default limit. AccessKit/Rust has
its own allocation behavior; native allocator exhaustion can abort and is not
covered by CUI's recoverable C allocation contract.

A native token is never reused within a bridge. Removing/reintroducing an ID or
changing its role generates a new token, so old queued requests cannot activate
its replacement. Applications must change the CUI ID for a same-frame logical
replacement with the same role; Core exposes no identity stronger than ID/role.
Skipping removal snapshots would also erase this distinction. Public token and
request helpers use the same bounded mailbox as native callbacks, useful for
portable host adapters and tests.

Foreign-thread AccessKit handlers read the locked copied snapshot and enqueue
tokens with their supported actions and any numeric scalar. The optional wake
callback may post to a thread-safe host queue. It must not call Core or window
operations, reenter this backend, or wait for the UI thread. Main-thread drain
revalidates token and Core capability, discards
stale/disabled/modal-obscured requests, and preserves unqueued requests on Core
backpressure. Invalid/stale requests never enter Core. Core queue capacity errors
retain Core's normal observable/sticky error contract. Multiple Click requests
remain individual Core events; the existing boolean interaction API may coalesce
same-control activations within one frame.

`destroy` closes the mailbox and disables wake synchronously. Pinned Unix adapter
removal is asynchronous: the private Rust Arc ownership wrapper retains C storage
until the last activation/action/deactivation handler drops, then releases it once
on that thread. Callers may destroy Core/window/wake userdata after public destroy
returns. No process-lifetime tombstone pool or dangling frame strings are used.

## Choice option positions

The Linux adapter converts CUI's one-based position to the zero-based value
AccessKit expects. AT-SPI exposes the one-based position again as `posinset`
and reads `setsize` from an enclosing Listbox. The private X11 test opens a
bounded Select and reads position 2 of 5 while the fifth option is outside
the semantic tree. PageDown brings the fifth option into the tree and moves
focus to it while preserving selection. PageUp returns focus to the second
option. Physical screen-reader announcements remain open.

## Command result selection

Command publishes the submitted result it currently highlights as a selected
option in its list box. When CUI keyboard focus is on Command's query or its
quick-action Group, AccessKit also receives the current active option. The
private X11 AT-SPI test reads the initial selection, clicks another result and
verifies that it becomes selected and focused in AT-SPI. It then verifies that
an Arrow key moves accessibility focus to the next active option and that
leaving the palette clears this focus. The query keeps CUI keyboard focus
during navigation and Click delivers one typed accessibility activation.
The private X11 test also reveals a partially clipped result through AT-SPI
ScrollTo while preserving the query focus and highlighted result. The
results pane grows horizontally and has a hidden scrollbar.

A focused plain single-line query also exposes its text, caret and selection.
Assistive technology can replace the query, insert or delete a range, or use
the host clipboard. The palette filters and may move the highlight. Confirming
a result takes a separate action. Shaped character bounds follow the painted
text. When Escape or a synchronous callback changes that text after paint,
CUI publishes the current value and withdraws the geometry until repaint.
A Query notification from one native edit carries its accessibility source and
frame-local event index. Command keeps its usual frame-level query aggregation.
Physical screen-reader acceptance remains open.
[Command guide](COMMAND.md#expose-the-highlighted-result)

## Numeric Slider actions

Create the optional adapter with numeric mode enabled. Submit a typed Base or
Styled Slider model with a request handler in each frame. The existing
drain-before-frame and update-after-frame loop applies.

```c
cui_accessibility_options_v1 options = {
    .version = CUI_ACCESSIBILITY_OPTIONS_V1,
    .flags = CUI_ACCESSIBILITY_ENABLE_NUMERIC,
};
cui_accessibility *a = cui_accessibility_create_with_options_v1(
    (cui_accessibility_config){0}, sizeof(options), &options);
/* Check a before using the adapter. */
```

The adapter advertises the numeric actions supported by each completed Core
semantic. Increment and Decrement use the ordinary request API. The typed
`cui_accessibility_request_set_value_v1` API copies a finite double into the
same bounded FIFO as Focus and Activate. Numeric mode adds
`max_actions * sizeof(double)` bytes for these copies, 1 KiB at the default
capacity on Linux x86-64. Neither constructor adds per-request allocation.
The old constructor and V1 options with zero flags use the Focus/Activate policy.

Pinned AT-SPI exposes the Value setter. Typed Slider publishes a linear fraction
in **[0, 1]**, including logarithmic visual Sliders. The reducer maps this to the
application's domain, applies step and neighbor constraints, and delivers a
synchronous request on the UI thread. Each Range thumb is a separate target.
The application decides whether to accept the value and submits the confirmed
value in its next frame. A successful mailbox or native setter call confirms
transport only. The pinned AT-SPI adapter has no Increment or Decrement action
entry. Those actions are exercised through the C mailbox.

Numeric mode projects Sliders without a writable Set Value capability as
read-only. Failed publication keeps the last visible tree, suspends new numeric
admission and drops queued numeric requests while preserving Focus/Activate.
Publishing a revoked capability drops requests for it even if the same token
later regains that capability. Drain also checks Core readiness and current
capability. If drain encounters
Core queue capacity, acknowledge its Core error with `cui_clear_error` before
starting the frame, publish that completed frame, then drain again. The remaining
request stays in order with its original copied scalar.

### Scalar Slider values

`cui_base_slider`, `cui_slider`, `cui_slider_ex` and an ordinary retained
Slider expose their actual minimum, maximum and value in the application's
units. With numeric mode enabled, AT-SPI SetCurrentValue clamps the requested
value and snaps it to the configured step. The exact maximum stays reachable
when it falls between steps. Core Increment and Decrement use one configured
step or one hundredth of the range for a continuous slider.

Adjustments update the caller's float during submission, keep focus in place,
and use the existing return value or retained scalar Change. Disabled and
fixed-range sliders stop offering numeric edit actions. The typed Slider model
uses the fractional values and owner-approved requests described above.
[Ordinary Slider example](DESIGN_SIZES.md#size-an-ordinary-slider)

### TimeField segment values

Each editable segment of an ordered TimeField is an AT-SPI SpinButton with a
step of one and the field's published range. With the numeric adapter option
enabled, SetCurrentValue targets that segment, including when another control
has focus. Requests use the ordered frame. The widget validates the complete
time and publishes its existing aggregate change after application. A read-only
segment keeps its display and focus action while retiring direct value edits.

A private Linux X11 and D-Bus client edits the actual localized Styled TimeField,
reads the updated number and Arabic time, and checks focus and the observer.
Physical screen-reader acceptance remains open.
[C example and bounds](TIME_FIELD_LOCALIZED.md#set-an-ordered-segments-value)

## Mapping and limits

A Button with the optional toggle marker maps to the AT-SPI ToggleButton role.
Its checked value maps to Pressed. Unmarked buttons use the ordinary PushButton
role. The private AT-SPI test checks both role transitions and activation-driven
changes while the same CUI ID stays mounted. [C authoring](ACCESSIBILITY.md#toggle-buttons)

All current CUI roles map explicitly to AccessKit roles. Generic containers can be
flattened by the platform. The tree includes parent/child order, names and copied
descriptions, checked/selected/expanded/disabled/readonly/required/busy/invalid
states, orientation, numeric range metadata, collection positions/table indices,
scroll metadata, live-region policy, focus and window-relative semantic bounds.
Static Label names use AccessKit's label-value convention. `controls` and
`labelled_by` map to native-node references; missing targets are omitted and parent
cycles are rejected. Platform state mappings vary. The native adapter follows
the [active modal scope](#modal-navigation). Bounds are the full semantic
rectangles. The adapter does not project partial clipping.

On Linux, a disabled control omits AT-SPI Enabled and Sensitive. A disabled
text field also omits Editable. An enabled read-only control retains Enabled
and Sensitive and publishes ReadOnly where the role supports it. Disabling
and re-enabling a mounted control emits changes to both availability states.
Application state and Core action eligibility govern whether requests apply.

Focus, Activate and opted-in numeric actions require Core support. Window
activation stays with the host. Button, Checkbox, Switch, Radio, Link and
eligible menu items use the ordinary activation path. Enabled List, Select and
styled Combobox options, enabled Tabs and enabled Tree rows opt into Activate.
Tree branch buttons also accept Activate to expand or collapse. Mounted
DataTable cells, row headers and eligible column headers support targeted
actions. [Focused public text](#focused-public-text) supports reading the value.
Editable fields support changing the selection and replacing the entire value.
Mounted descendants of styled Scrollable, VirtualList, the Sidebar body and
bounded Tabs accept ScrollTo, including when the scrollbar is hidden. Styled
DataTable accepts ScrollTo for mounted descendants of its viewports.
Styled Sheet and composed Dialog and AlertDialog accept it inside their
scrolling bodies. Command accepts it for mounted results. MessageScroller
accepts it for mounted semantic messages and their controls. In Settings it
reveals mounted controls in the scrolling page and navigation rows in the
virtual workspace. Document-wide ranges and scroll actions for other scrolling
component families remain open.
See the [Core action contract](ACCESSIBILITY_ACTIONS.md).

### Label relationships

The optional Linux adapter exposes `cui_semantic_details.labelled_by` as
AT-SPI LabelledBy when the target is present in the exported tree. This
applies to controls associated with a [Form label](FORMS.md) and to composed
dialogs with a semantic title. The relation disappears when the target is
removed or excluded from the accessible tree. `controls` continues to expose
ControllerFor. Reverse LabelFor queries are outside the current mapping.

The private AT-SPI fixture checks that both forward relations resolve to the
same Label, disappear when it is removed and return when it is mounted again.
The tested libAT-SPI 2.62.1 warns about AccessKit's cache signal signatures.
Direct queries and actions pass after explicit cache refresh. Cache and
physical screen-reader compatibility remain open.

### Scrollbar value

Visible, enabled bars that use the shared Scrollbar reducer expose an AT-SPI
Value in logical pixels, from zero to the current maximum offset. A private X11
test sets a fractional position on a retained Scrollable, verifies the reported
offset and its Change notification, and checks that disabling the owner retires
the adjustment. Focus stays in place. Custom hosts can enable this transport
with `cui_accessibility_create_with_options_v1` and its numeric-values flag.
[Scrollbar behavior](SCROLL.md#adjust-a-scrollbar-with-assistive-technology)

### Rating value

Rating exposes an AT-SPI slider value in stars. With the native numeric
transport enabled, AT-SPI SetCurrentValue applies the configured whole or half
step in immediate and retained C. Direct tests under private X11 check a
fractional request, the reported value, unchanged focus, the immediate Change
callback, and the retained scalar notification. Read-only and disabled Rating
retire their numeric edit actions. Core also supports Increment and Decrement
for hosts that can provide them. The pinned Linux AT-SPI adapter exposes Set
Value. Use the same numeric host opt-in as for [Slider](#numeric-slider-actions).
[Rating behavior](NUMERIC.md#rating)

### Reveal a child in Scrollable

An AT-SPI client can send Component ScrollTo with nearest, edge or corner
placement. A private Linux test reveals an offscreen button and then aligns it
to the top of a retained Scrollable with a hidden bar. It checks the published
bounds, retained Change notifications and unchanged focus.
[Immediate C and retained usage](SCROLL.md#reveal-a-child-with-assistive-technology)

A private Linux test also reveals a named overscan row in a retained VirtualList.
It checks the row's movement into the viewport, one Change notification and
unchanged focus. Rows outside the mounted window remain absent from the tree.
[VirtualList usage](VIRTUAL_LIST.md#reveal-a-mounted-row-with-assistive-technology)

### Reveal a message in a conversation

A private Linux AT-SPI client aligns a named, mounted MessageScroller row
to the top of a conversation with a hidden scrollbar. The retained app
reports a scroll Change while keyboard focus stays on the conversation.
Headless C also verifies nearest and bottom placement and the pause in
follow-latest when revealing earlier history.
[MessageScroller usage](MESSAGE.md#reveal-a-mounted-message-with-assistive-technology)

### Reveal a control in Sheet or a composed Dialog

ScrollTo moves the Body while the header and footer stay fixed and keyboard
focus stays on the same control. A private Linux AT-SPI test exercises a
nonmodal Sheet with a hidden scrollbar. Headless C checks edge placement in modal, nonmodal and
trapped-focus Sheets and in composed Dialog and AlertDialog. Physical
screen-reader and browser ScrollTo checks remain open.
[Sheet usage](SURFACES.md#scroll-to-a-sheet-control-without-focusing-it) ·
[Dialog usage](DIALOG_COMPOSITION.md#scroll-the-body)

### Popup triggers

Menu, listbox and dialog triggers supply popup type and current expansion state to
AccessKit. CUI's pinned Linux build exposes HasPopup and Expandable while the
trigger is present, plus Expanded and ControllerFor while its popup is open.
The Linux AT-SPI client queries those states for Menu, the Link-style
DropdownButton trigger, Select and Combobox. It also receives the Menu's
Expanded state changes in open-then-close order, including for the Link
DropdownButton trigger. Open targets expose their own
Menu or ListBox role. The immediate Popover fixture opens a dialog from AT-SPI
and closes it from a child action. It verifies HasPopup and Expandable while
closed and Expanded with a Dialog ControllerFor target while open. The HasPopup
bit is generic, and the Linux adapter still omits a popup type attribute.
The AT-SPI DatePicker fixture invokes the collapsed trigger, selects a day
inside the named modal dialog and verifies the committed date and restored
trigger focus. The modal retires background actions while open.
The adapter projects a Textbox with a listbox popup as AccessKit's editable
Combobox. The independent Linux client verifies the Combobox role, mounted
listbox relation, active suggestion and targeted selection. With focused-value
storage enabled, AT-SPI Text supplies the committed query, Unicode offsets,
caret and single selection for plain single- and multi-choice Comboboxes.
`SetCaretOffset` and selection requests use the same editor queue and stale
value checks as Input. They leave the popup and committed option selection
alone. The public query remains available in the semantic snapshot and as a
description. Styled queries use the same shaped character geometry as Input.
The independent retained fixture checks a non-ASCII character's bounds and
point-to-offset lookup before and after suggestion selection. Headless tests
also verify multi-choice chip removal and withdraw the row geometry if a
callback changes the query after paint. Whole-value replacement, range
insertion and deletion, and clipboard requests use the same snapshot and
editor checks as Input. Accepted replacements and pastes open or refilter
suggestions, unless a later dismissal closes the popup. Edits keep the
committed option until activation. The retained SDL fixture checks query
notifications for replacement, cut and paste while keeping the selected
option. Query text ranges are withdrawn when focus leaves the field.
Physical screen-reader acceptance remains open.

Primary provenance: [accesskit-c pin](https://github.com/AccessKit/accesskit-c/tree/0824c4a1e3a4d13ce5582df20e394fba49485a15),
[Unix adapter ownership](https://docs.rs/accesskit_unix/0.23.0/src/accesskit_unix/adapter.rs.html),
[AT-SPI relationship mapping](https://docs.rs/accesskit_atspi_common/0.20.0/src/accesskit_atspi_common/node.rs.html),
[SDL window bounds](https://wiki.libsdl.org/SDL3/SDL_GetWindowBordersSize).

### Disclosure controls

Tree branch rows and their caret buttons, Sidebar disclosures, and Accordion
and Collapsible triggers publish explicit expansion state. HoverCard publishes
it on a tap-to-toggle trigger that owns the relationship. AT-SPI exposes
Expandable in both states and Expanded when the disclosure is open. The same
mounted trigger can gain or lose Expandable while its panel stays closed. A
private X11 fixture verifies both state-change events in order and reads back
the resulting state from AT-SPI. The retained Tree fixture clicks the caret in both directions, checks
the branch state, and verifies that the child appears and disappears. Leaf
rows have no Expandable state. A separate immediate C fixture activates the
HoverCard trigger with AT-SPI and verifies Expandable, Expanded and
ControllerFor across open and close. The retained X11 fixture opens an
Accordion item and a Collapsible from AT-SPI, places focus on a panel button,
then closes the panel from C and verifies that the button disappears and the
trigger regains focus. Physical screen-reader announcements remain to be
verified. [Custom C disclosures](ACCESSIBILITY.md#disclosure-controls)

### Table column spans

The Linux AccessKit adapter copies Core's static Table column spans when it
publishes a snapshot. The cell keeps its stable identity, first column index
and span. A span change alone updates the snapshot. The adapter contract is
covered headlessly. Assistive-technology announcements remain to be verified.

### DataTable sort announcements

The Linux AccessKit adapter maps the active column's direction to its sort
property. AT-SPI clients can query the header description for “Sorted
ascending” or “Sorted descending”. The adapter uses the direction as a
description when the application leaves the header description empty.
Header names, available actions and focus stay stable.

When a published sort state changes on a mounted header, the adapter emits a
polite AT-SPI announcement with the heading and direction, or “Sorting
cleared”. Switching columns announces the new sorted heading once. The Grid
semantic carries the current direction even when the sorted heading is out of
view, so scrolling does not report that sorting was cleared. The announcement
reflects the final published state when several edits share one frame. Initial
publication, unchanged frames and window reactivation do not replay it.

The private X11 test listens for actual AT-SPI announcements and queries the
header descriptions. Physical screen-reader acceptance remains open.
[Targeted DataTable actions](TABLE_EVENTS.md#targeted-accessibility-actions)

With the optional numbered band enabled, the Linux retained provider exposes
the first source cell as the row header's name and routes AT-SPI Click to the
header's stable key. The private X11 test verifies a copied activation record
with accessibility evidence while the existing Cell-mode selection survives.
[Retained row headers](BRIDGE_COMPONENTS.md#enable-retained-datatable-row-headers-in-c)

### DataTable ScrollTo

Linux AT-SPI ScrollTo reveals a mounted cell in a styled DataTable, including
through the retained provider. It aligns the scrolling column suffix and the
row viewport independently, so the pinned column keeps its position. This
also works with hidden bars. A private X11 client requests ScrollTo on a
partially clipped cell, verifies both bounds, and checks that the retained
table records no selection, activation or sort. Unmounted virtual rows and
physical screen-reader validation remain open.
[C usage and timing](TABLE_EVENTS.md#reveal-a-mounted-cell-without-focusing-it)

### Tree ScrollTo

The optional Linux provider can reveal a partially clipped Item in a retained
Tree with its scrollbar hidden. A private X11 client checks the Item's bounds
before and after ScrollTo and verifies that the selected Item keeps focus and
that the bridge delivers no interaction notification. Styled C headless tests
also cover fully clipped overscan rows, branch buttons and an active row drag.
[Tree usage](TREE.md#reveal-a-mounted-item-with-assistive-technology)

## Validation

Headless tests cover copied-string lifetimes, unchanged frames, UTF-8 rejection,
atomic string/node capacity failure, configured larger capacity, generations,
missing/stale/disabled/modal targets, invalid actions, threaded mailbox overflow,
Core backpressure, exactly-once drain and boolean coalescing. Private counters
check release exactly once after repeated create/destroy and async native teardown.
The real native test queries roles, screen extents, ControllerFor and LabelledBy
targets and checked state. It requests Component Focus and Action Click and
observes the Core effects. It checks disabled actions and removed and restored
nodes. It observes Enabled and Sensitive state changes when a Button is disabled
and re-enabled. It also
checks the state of a disabled text field and Menu row and an enabled read-only
Slider. It holds a real native action pending during destruction and verifies
wake runs off the UI thread. The frame label is
intentionally overwritten immediately after snapshot publication.
The same client sets the Value of a typed Slider thumb, verifies the normalized
request and confirmed domain value, and checks that an owner rejection leaves the
published value unchanged. A passive Slider exposes read-only state in numeric
mode. The headless mailbox fixture covers exact double copying across queue
backpressure, order, stale tokens, revocation, failed publication and shutdown.

The root build's test also selects a requested Select option, checks that Focus
leaves the selection alone, and verifies focus restoration. It invokes a flat
Menu command while the first row still has focus and checks that the disabled
row has no action. It activates both Link controls of a DropdownButton and
confirms that the trigger opens the menu without emitting a command. Actual
Menu and DropdownButton commands report accessibility as their input source.
A manual Tabs strip keeps its selection on native Focus and selects the
requested tab on Click. The client first reveals the clipped tab in the bounded
strip using ScrollTo and verifies its geometry, unchanged selection and focus.
The standalone harness exercises the Core transport.
The retained shared-provider fixture checks that a native Checkbox Click
queues one typed Change. A Tree row Click queues selection followed by
invocation with the selected Item handle and accessibility source. A DataTable
header Click queues a sort change for the requested column, and a cell Click
queues selection with the requested stable row key and updates the cell's
native Selected state. The test also enables retained C interaction capture
and checks accessibility evidence on header sort, cell selection and invocation.
The native text fixture verifies Unicode caret offsets, backward selection,
selection-only changes, logical lines, empty values and withdrawal. The shared
provider fixture uses AT-SPI to focus a retained Input, reads the selection
after injected SDL Ctrl+A and requests a different selection and caret. It
verifies that a request for a replaced value cannot change the new selection,
then selects across lines in a retained Textarea.
It also verifies read-only Input and Textarea text, including wrapped rows,
selection and the rejection of a replacement queued before the read-only frame.
The independent client inserts a truncated UTF-8 string, deletes a combining-mark
grapheme, verifies Ctrl+Z restores the previous text and caret, and deletes a
range crossing Textarea rows. It checks invalid UTF-8 byte counts, split
graphemes, stale ranges and requests queued before a transition to read-only.
The fixture confirms that a native Slider Value request
leaves the value untouched until the owner accepts it. The client observes
withdrawal and pending-action cancellation on hide, republication on show
and a Checkbox change after waking the event-driven SDL run loop.
Physical screen-reader, mixed-DPI and non-X11 acceptance remain open.

```sh
cmake -S backends/accesskit -B build-accesskit-asan -G Ninja -DCUI_SANITIZE=ON
cmake --build build-accesskit-asan
ASAN_OPTIONS=detect_leaks=1 ctest --test-dir build-accesskit-asan --output-on-failure
ASAN_OPTIONS=detect_leaks=0 backends/accesskit/run_native.sh ./build-accesskit-asan/test_accessibility_native
```

C Core/backend/SDK code is ASan/UBSan instrumented; the pinned Rust release
library is not. Native leak detection is disabled for host libraries; C backend
release counters remain checked. The runner isolates DBus/Xvfb and uses in-memory
GSettings, never changing desktop accessibility settings. It starts the installed
registry explicitly because service activation may require a systemd user manager.
Installation includes the portable accessibility header, production adapter,
private static AccessKit archive, CUI Core, AccessKit C/Rust notices and the
aggregate inventory of all ninety pinned Linux dependency notices. Private
test hooks and the upstream AccessKit header are not installed.

A relocated installation supports either:

```cmake
find_package(CUIAccessibility CONFIG REQUIRED)
target_link_libraries(app PRIVATE CUI::cui_accessibility)
```

or `pkg-config --static --cflags --libs cui-accessibility`. CMake links Core,
the imported Rust archive, Threads, dl and m transitively; pkg-config includes
the static dependency flags. Set `CMAKE_PREFIX_PATH` or `PKG_CONFIG_LIBDIR` to
the installation. Neither interface references the original private cache.

`tests/packaging/test_accessibility_package.py --build build` installs into a
temporary prefix, relocates it, compiles/runs strict C11 consumers through both
interfaces, checks real Focus/Activate effects, all ninety notices, artifact SHA
and absence of private test symbols. It also builds ordinary Core with a
nonexistent cache while the option is OFF and checks missing/corrupt-cache
configuration failures. The optional root CTest suite registers this proof.
Full native runtime coverage still has the phase1 limits documented above.
The reserved distribution check may remain stale until integration regenerates
the global bundles.
