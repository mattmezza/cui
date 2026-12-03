# Accessibility

Controls submit an independent semantic snapshot with identity, role, accessible name, bounds, disabled/checked/focused state and scalar value. Compound controls also expose relationships, selection, scroll ranges and modal scopes. Headless tests validate named subsets of these states and keyboard interactions; they do not establish complete family acceptance.

The browser gallery projects these snapshots into DOM controls for focus and assistive technologies. Its native text-input bridge supports composition for Input, Textarea, Editor, Questionnaire, Numeric, OTP, Combobox, Command and TimeField. Per-control filtering and history differ. Headless tests exercise caret and selection painting, pointer placement and Unicode editing. Bidirectional caret geometry, screen-reader interaction and mobile virtual keyboards still require qualification. [IME](IME.md) · [Editing](EDITING.md)

An optional Linux AccessKit adapter publishes native snapshots to AT-SPI for immediate C hosts and retained SDL applications built with the optional shared provider. Independent tests use an AT-SPI client on a private X11 display. Native Windows UIA, macOS AX and mobile accessibility bridges remain open. Real screen-reader, contrast, text scaling, reduced-motion and touch-target acceptance are separate v1.0 gates. [Retained setup](NATIVE_ACCESSIBILITY.md#retained-sdl-applications) · [Platform evidence](PLATFORM_MATRIX.md) · [v1 readiness](V1_READINESS.md)

AT-SPI exposes the committed text of focused plain Input and Textarea fields,
including read-only fields. Native requests to change the text or selection
require an editable field. [Focused native text](NATIVE_ACCESSIBILITY.md#focused-public-text)

## Read modal scope in a C host

After a successful frame, use each index from `cui_semantics` with
`cui_semantic_modal_state_v1`. Include `CUI_SEMANTIC_MODAL_VISIBLE` and
`CUI_SEMANTIC_MODAL_ROOT` in the host tree. Mark the root as modal and
omit `CUI_SEMANTIC_MODAL_BLOCKED` nodes from assistive navigation. The result
uses CUI's logical focus scopes, so a child composed in a portal still belongs
to its original scope. Keep the previous valid snapshot if the query returns
`CUI_SEMANTIC_MODAL_UNAVAILABLE`.

The Linux AccessKit adapter and the browser gallery apply this projection
automatically. Within the gallery preview, assistive navigation is limited to
the active modal dialog. A nested modal temporarily replaces its parent in
the accessibility tree. Dismissal restores the parent and its opener focus.
Nonmodal and keyboard-only sheets keep the surrounding controls in the tree.
Menu and listbox scopes preserve the dialog and its popup relationships.
Website navigation and gallery settings remain available outside the preview.
[Linux modal navigation](NATIVE_ACCESSIBILITY.md#modal-navigation)

## Focused browser text controls

While the browser gallery is editing a textbox, the actual focused DOM input
uses the finalized CUI name, description, label relationship, required state
and invalid state. The focused proxy sits beside the field's semantic mirror
and inherits its modal scope. The gallery hides the mirror from assistive
technology while the proxy represents it. Leaving the field restores the
mirror. If a dialog closes during an edit, the gallery retires the proxy
before taking down the dialog and returns keyboard focus to the canvas when
CUI has a focused owner there.

Direct text and composition events carry the finalized CUI input owner and
generation. Focused plain Input and Textarea fields also present the committed
value and single selection, including in composed forms. The editable Combobox
described below presents its public committed query. Password proxies remain
transient in hidden and revealed modes. The Input demo retains separate plain
and password editing models when switching modes.

Focused read-only plain Input and Textarea use a native read-only field to
expose the same bounded committed value and selection. CUI applies keyboard
navigation and selection. The editable proxy alone submits DOM edits,
composition and selection requests. Unfocused or unsupported fields
keep their semantic mirror. Leaving the preview clears and retires the proxy.
Chromium tests exercise Input, Textarea, Editor, Questionnaire, Form field
handoff, Password and the modal ColorPicker hex field. For focused plain Input
and Textarea, a browser caret or selection change is a request to CUI. The gallery
checks that the owner, generation and committed value still match, and translates
DOM UTF-16 positions to UTF-8 byte offsets. Textarea accounts for CRLF normalization
and both fields preserve backward selections. The bridge checks the selection
before a direct edit so an edit can use a selection made in the same browser task.
Retired proxies and password fields do not submit selection requests. Physical
screen-reader checks remain open.
[Selection API](https://w3c.github.io/selection-api/#selectionchange-event)

On a focused public field, a trusted browser Copy or Cut submits the current
selection to CUI's typed clipboard queue. Browser Paste submits a range
replacement for that selection. Both revalidate the committed value and the
focus generation. Read-only fields can copy from their DOM projection.
[Browser clipboard behavior](WEB_GALLERY.md#text-editing-and-clipboard)

Focused NumberInput uses the same value and selection path. On the
NumberInput demo, Chromium's native text Set Value goes through the
numeric draft validator. The focused field reflects the accepted draft
or restores its previous value and selection after rejection.
[NumberInput draft](NUMERIC.md#read-and-edit-the-focused-draft-with-assistive-technology)

### Read the focused public text value in a C host

Reserve capacity once after creating the context and read the snapshot after
each successful frame. The reservation is optional and uses the context's
`resource_bytes`. The WASM gallery reserves 4096 bytes.

```c
/* During host setup. */
bool text_value_enabled = cui_set_text_input_value_capacity_v1(ui, 4096);

/* After cui_end_frame. */
cui_text_input_value_v1 text;
if (text_value_enabled && cui_get_text_input_value_v1(ui, &text)) {
    /* Copy text.value for any longer-lived consumer. Its length, anchor
       and cursor are UTF-8 byte counts. A backward selection has anchor > cursor. */
}
```

Input, Textarea, and plain single-line Combobox and Command queries publish
committed text and selection. A custom C textbox
can call `cui_publish_text_input_value_v1` after submitting its focused
editable field and processing edits. The snapshot follows the finalized
focus, is owned by CUI and expires at the next frame, capacity change or
context destruction. It excludes password types, protected fields and IME
preedit. If the value is too large, the getter reports it as unavailable
and the frame still renders. The Editor uses the same snapshot when its shared
Textarea path has a single selection and plain text. Formatted values, inline
tokens and multiple selections use their existing semantic paths. The optional Linux
adapter uses the snapshot for [AT-SPI text queries](NATIVE_ACCESSIBILITY.md#focused-public-text).
Hosts opt in through C or the retained SDL provider.

`cui_get_text_input_line_starts_v1` reads the focused Textarea's resolved visual
row starts after the same frame. The borrowed array holds UTF-8 byte offsets
into the committed value, including zero and the offset of any empty final
row. CUI reserves at most 256 offsets from `resource_bytes`. Active composition,
folded or tokenized rows and exhausted storage can omit the array while the
committed value stays available. The Linux adapter uses it for AT-SPI line queries.

The browser maps byte endpoints to DOM UTF-16 offsets and projects Textarea
line endings as LF. CUI remains authoritative for edits and selection.
[HTML text-control selection](https://html.spec.whatwg.org/multipage/form-control-infrastructure.html#textFieldSelection)

### Request a selection from a C host

A host on the UI thread can queue a caret or selection request between frames.
For example, select the entire value of the currently focused public editor.

```c
cui_text_input_state editor;
cui_text_input_value_v1 value;
if (cui_get_text_input_config(ui, &editor) && cui_get_text_input_value_v1(ui, &value)) {
    bool enqueued = cui_queue_text_input_selection_v1(ui, editor.generation, editor.owner,
                                                    0, value.value.length);
    /* A successful enqueue requests the selection. The next frame resolves it. */
    (void)enqueued;
}
```

Pass UTF-8 byte offsets at grapheme boundaries. Anchor and cursor can express a
backward selection. The owner generation tracks the text-input session. If a
host translates offsets from an older snapshot, it must also check that the
published value still matches. CUI copies the current committed value into the
existing bounded input queue and compares it with the editor's text when handling
the event. Preedit, focus loss, a same-frame edit and a disabled or newly protected
field can invalidate the request. A selection change produces no text Change or
Submit callback. The gallery uses this API for browser requests on the plain
public Input and Textarea fields and reads the finalized selection back after the frame.

Use `cui_queue_accessibility_text_replace_v1(ui, editor.generation, editor.owner,
replacement)` to submit a whole-value accessibility edit from a C host on the
UI thread. The queue copies both the verified committed snapshot and the
replacement using `event_text_bytes`. The editors check for intervening changes
and active composition before applying their usual validation and undo rules.
An accepted edit follows the existing Change path. Input reports accessibility
as the event source. Textarea retains its frame-level change aggregation. A
replacement produces no Submit callback. The optional Linux adapter uses this
API for [AT-SPI SetTextContents](NATIVE_ACCESSIBILITY.md#focused-public-text).

A C host can also submit an atomic edit of a specific range. Use the same
finalized owner and value as for a selection request. This example replaces the
currently selected range regardless of the selection direction.

```c
cui_text_input_state editor;
cui_text_input_value_v1 value;
if (cui_get_text_input_config(ui, &editor) && cui_get_text_input_value_v1(ui, &value)) {
    size_t start = value.anchor < value.cursor ? value.anchor : value.cursor;
    size_t end = value.anchor > value.cursor ? value.anchor : value.cursor;
    bool enqueued = cui_queue_accessibility_text_replace_range_v1(
        ui, editor.generation, editor.owner, start, end, cui_string("Reviewed"));
    (void)enqueued;
}
```

Use half-open UTF-8 byte ranges at grapheme boundaries. Equal offsets insert
and an empty replacement deletes. The queue also charges one separator byte
against `event_text_bytes`. A successful edit places the caret after the
replacement, advancing over any joined grapheme. An editor with history records the change
as a single undo step. Identical replacements leave the selection as it was. Input reports one
accessibility Change for each accepted mutation. Textarea uses its existing
frame result. The Linux adapter uses this API for AT-SPI insert and delete.
[Native text editing](NATIVE_ACCESSIBILITY.md#focused-public-text)

For host clipboard actions, use the same finalized editor and byte offsets.
The editor calls its clipboard provider when it handles the queued event.
This example submits a paste at the current caret.

```c
cui_text_input_state editor;
cui_text_input_value_v1 value;
if (cui_get_text_input_config(ui, &editor) && cui_get_text_input_value_v1(ui, &value)) {
    bool enqueued = cui_queue_accessibility_text_clipboard_v1(
        ui, editor.generation, editor.owner, CUI_EVENT_TEXT_PASTE, value.cursor, value.cursor);
    (void)enqueued;
}
```

Use `CUI_EVENT_TEXT_COPY` or `CUI_EVENT_TEXT_CUT` with a half-open range.
The successful call queues a request against those exact committed bytes.
The editor can reject it if the value or focus changes before dispatch.
[Clipboard provider setup](INPUT.md#set-the-default-clipboard-in-immediate-c)

## Toggle buttons

Toggle and ToggleGroup publish an explicit pressed state. Button and the
primary half of DropdownButton opt in with `toggle_semantics` and take the
value from `toggled`. A selected paint style, a held pointer and an expanded
popup are separate states. Disabled and loading toggle buttons retain their
pressed value.

For a custom C Button, submit its real state as `checked` to `cui_interact`
and call `cui_set_semantic_toggle_button_v1` in the same frame. If the
application changes its value during submission, use `cui_update_semantic`
to publish the final value. The setter changes presence only. It returns
false for an invalid target or unavailable optional storage and leaves the
frame usable. Registered flags share a one-byte-per-element index with popup
and disclosure metadata. The finalized `cui_semantic_toggle_button_v1`
query distinguishes an unpressed toggle with `checked == false` from an
ordinary action.

The gallery uses `aria-pressed` and the optional Linux AccessKit provider
exposes the AT-SPI ToggleButton role and Pressed state. Link roles keep Link
semantics. Checkbox, Radio and Switch continue to expose their own checked
states.

## Menu and listbox triggers

Menu and DropdownButton expose a menu popup on the trigger and on rows that
open submenus. The primary split-button action and ordinary menu commands keep
their own action semantics. Select and Combobox expose listbox popups in both
single- and multiple-selection modes.
The WASM gallery publishes `aria-haspopup` and `aria-expanded`, including while
closed, and links `aria-controls` when the target is present. See the [WAI-ARIA
menu button pattern](https://www.w3.org/WAI/ARIA/apg/patterns/menu-button/) and
[submenu pattern](https://www.w3.org/WAI/ARIA/apg/patterns/menubar/).

The optional Linux adapter exposes HasPopup and Expandable on the trigger, plus
Expanded and ControllerFor while its popup is open. Linux AT-SPI tests also
listen for ordered Menu and DropdownButton expansion events. On a closing
command, the same completed snapshot reports the trigger collapsed and
withdraws the popup relationship. [Native popup evidence](NATIVE_ACCESSIBILITY.md#popup-triggers)

Custom C controls can call `cui_set_semantic_popup_v1` after `cui_interact`.
Use `CUI_SEMANTIC_POPUP_MENU` for a Button, Link or MenuItem, or
`CUI_SEMANTIC_POPUP_LISTBOX` for a Button or public single-line Textbox. Set
`cui_semantic_details.controls`
to the stable popup ID on every submission and set `expanded` to the final
state for that frame. The popup itself only needs submission while open.
Read `cui_semantic_popup_v1(ui, index)` alongside a finalized `cui_semantics`
entry. Core reserves one byte per configured element from `resource_bytes`
when the first marker is assigned. Failed reservation leaves the frame valid.
The raw marker has C accessors. Built-in retained components publish it through
the same adapters without a binding-level setting.

## Dialog triggers

Use `CUI_SEMANTIC_POPUP_DIALOG` on a Button, Link or MenuItem that opens a
dialog. Set `details.expanded` from the current frame and set `details.controls`
to the dialog ID when mounted. A collapsed trigger can leave `controls` zero.
The browser exposes `aria-haspopup="dialog"` and the popup's expansion state.
Linux exposes the generic HasPopup and Expandable states. Both hosts link the
trigger to the dialog while the dialog is present in their accessibility tree.

Immediate Popover does this when you call `cui_popover_link_trigger`. The
configured retained Popover links its anchor while the panel is mounted. The
ColorPicker palette publishes the marker automatically. While its modal is
open, the surrounding controls are outside the accessible modal scope.
[Popover guide](POPOVER_ANCHORS.md#keyboard-focus-and-the-trigger) ·
[Native popup evidence](NATIVE_ACCESSIBILITY.md#popup-triggers)

Styled DatePicker and DateTimePicker publish a dialog trigger. The calendar
panel takes its accessible name from the picker. It owns the modal scope by
default and keeps calendar controls, presets and time segments in the dialog.
The application can see the mounted relationship in the C snapshot while
the browser and Linux expose the modal itself. A nonmodal retained picker
keeps its opener and the mounted relationship visible together.
[Picker focus guide](DATE_LOCALE_YEAR.md#interaction-constraints-and-focus)

## Disclosure controls

After submitting a custom disclosure with `cui_interact`, set its final
`details.expanded` value with `cui_set_semantic_details` and mark it with
`cui_set_semantic_expandable_v1(ui, trigger, true)`. Set `details.controls`
when the trigger controls a separate panel with a stable ID. The marker can
be set on a Button, Link, MenuItem or TreeItem, including a disabled trigger.
Use the marker only for a real disclosure, so leaves and ordinary actions
have no expansion state. The marker also leaves the control's input behavior
unchanged.

The marker lasts for one frame and shares the popup marker's one byte per
configured element in `resource_bytes`. If storage is exhausted, the setter
returns false and the frame remains valid. On a finalized snapshot,
`cui_semantic_expandable_v1` reports whether `details.expanded` describes a
disclosure or valid popup trigger. The browser exposes `aria-expanded` and Linux
AT-SPI exposes Expandable and Expanded. Adding or withdrawing the marker on a
mounted, closed trigger updates its Expandable state and sends an AT-SPI
state-change event while it stays closed. The raw marker is a C API. Built-in
retained controls already supply it for Tree, Sidebar, Accordion and
Collapsible.

When a styled Accordion or Collapsible closes with focus inside its panel,
CUI restores focus to the enabled, visible trigger if the child leaves the
focus order. A focus transfer that has already taken place is preserved. The
WASM gallery routes accessible focus and activation through these controls and
withdraws the collapsed panel from its accessibility tree at the start of exit.
[Linux verification](NATIVE_ACCESSIBILITY.md#disclosure-controls)

## Choice option positions

Mounted List, Select and Combobox options report a one-based position and
the logical set size, including disabled options. Bounded lists keep these
values when the visible window moves. Combobox positions follow the current
filtered results. PageUp and PageDown move through a bounded list without a
scrollbar or a selection change. Browser options expose their logical
positions through `aria-posinset`
and `aria-setsize`. [Choice API and Base authoring](CHOICE.md) ·
[Linux verification](NATIVE_ACCESSIBILITY.md#choice-option-positions)

## Editable Combobox

Combobox keeps keyboard focus on the query while the highlighted option moves.
An enabled mounted suggestion appears as the query's active option independently
of the committed selection. The relation disappears when the popup closes, the
query loses focus, or no eligible suggestion is visible. Both selection modes
publish one accessible listbox per popup. The native C snapshot keeps the
Textbox role and adds the popup marker and copied committed query value.
Hosts that reserve focused text storage can also read the query and selection
and request caret or selection changes through the focused editor. Linux
AT-SPI uses that path for both selection modes. A styled query can also expose
character bounds and point-to-offset queries through the shared Input geometry
when the host provides shaping. Selecting an option or removing a chip
preserves geometry for unchanged query text. Linux AT-SPI can replace the
whole query, insert or delete a range, and use the host clipboard. An accepted
edit updates the query and matching suggestions independently of the committed
option. Retained C reports edits through its existing Query notification.
[Native Combobox](NATIVE_ACCESSIBILITY.md#popup-triggers)

The WASM gallery exposes the focused DOM input as a Combobox with list
autocomplete. It carries the committed query and selection between native
editing events, while the C editor remains responsible for accepting edits and
compositions. Inside a modal, the DOM input belongs to that dialog. Password
and ordinary transient-input projections still keep committed text out of the
proxy. [WAI-ARIA Combobox pattern](https://www.w3.org/WAI/ARIA/apg/patterns/combobox/)

## Active options

Custom C widgets can call `cui_set_semantic_active_option_v1(ui, owner, option)`
during submission. The owner is a textbox or focusable Group. Its `controls`
detail names a ListBox and the Option belongs to that list. A Group must also
contain the list semantically. Pass zero to clear the proposal. Each frame
starts without it. Lazy storage uses one `cui_id` per configured element,
charged to `resource_bytes` for the context lifetime. If reservation fails,
the setter returns false and the rest of the frame remains valid.

Read `cui_semantic_active_option_v1(ui, index)` after a successful frame
using an index into `cui_semantics`. It returns zero if keyboard focus belongs
elsewhere or if the owner, list or Option is missing, disabled, clipped or
outside the active scope. The relation is independent of selection and never
calls an activation handler. A browser host puts `aria-activedescendant` on
the actual focused DOM control, with `aria-controls` referencing the list.
The optional Linux adapter projects the same relation through AccessKit.
[Command example](COMMAND.md#expose-the-highlighted-result) · [WAI-ARIA focus rules](https://www.w3.org/TR/wai-aria-1.2/#aria-activedescendant)

## Committed text values

Custom C controls can call `cui_set_semantic_text_value_v1` after `cui_interact`.
Pass well-formed UTF-8 with no embedded NUL. The value is copied into the
frame arena and is separate from the name, description and scalar value.
The first nonempty value allocates an index charged to the context's
`resource_bytes`, at one `cui_str` per configured element. Capacity failure
invalidates the frame. Password and secret semantics withdraw the value.

After a successful frame, call `cui_semantic_text_value_v1` with the index of
the corresponding node from `cui_semantics`. A missing value is an empty
string. Copy the borrowed text before the next frame if an adapter needs it
later. The AccessKit adapter copies into its bounded snapshot and publishes
nonempty values independently of scalar values and names.

Ordered TimeField uses `CUI_ROLE_TIME_INPUT` for the single logical focus
owner and `CUI_ROLE_SPINBUTTON` for each segment. The root value is the
localized committed time. Segments provide the committed text, discrete
number, and range. Linux AT-SPI exposes the time through the default
description when no help text was supplied. The gallery groups the
segments and exposes the active proxy as a spinbutton with its segment
name, numeric value and full-time description. The ordered semantic
snapshot exposes read-only and invalid state while editing drafts and IME
preedit remain transient.

During an ordered frame, a visible enabled segment can receive
`CUI_ACCESSIBILITY_FOCUS` even though `cui_focused` and Tab still use the
field root. Native hosts can test eligibility after a completed frame with
`cui_accessibility_action_supported` and enqueue the request with
`cui_queue_accessibility_action`. Dispatch selects the segment before the
next queued input. The receipt keeps the segment ID and uses the ordinary
unconsumed Focus convention. The AccessKit bridge reports the selected
segment as focused to Linux AT-SPI. An eligible gallery mirror can request
that same focus and hands subsequent keyboard input to the active proxy.
Editable ordered segments also accept direct numeric Set Value through Core,
the optional Linux AT-SPI adapter, and the Chromium gallery transport. The edit
leaves the focused field and selected segment in place. Private AT-SPI checks
cover the native C field and the focused and passive browser spinbuttons.
Other browser engines and physical screen-reader qualification remain open.
[TimeField C guide](TIME_FIELD_LOCALIZED.md) ·
[Browser transport](CORE_NUMERIC_ACCESSIBILITY.md#browser-gallery-transport)
