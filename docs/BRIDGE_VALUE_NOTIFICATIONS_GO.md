# Go owning value notifications

`(*App).PollValueNotificationV1() (ValueNotificationV1, bool, error)` is an additive,
manual owning view over the existing FIFO. `PollNotificationV1`, its struct and enum,
legacy `PollEvent` and automatic dispatch use that same FIFO. A successful poll
consumes one record.

Use `PollInteractionNotificationV1` to receive the supported typed categories together,
including ButtonGroup changes. [Shared stream and runnable example](BRIDGE_VALUE_NOTIFICATIONS.md#read-one-typed-interaction-stream)

```go
field := cui.Input("name")
app, err := cui.New(cui.Options{})
if err != nil { panic(err) }
defer app.Close()
if err := app.Mount(cui.Column("root").Children(field)); err != nil { panic(err) }
if err := app.Step(1.0 / 60); err != nil { panic(err) }
for {
    event, ok, err := app.PollValueNotificationV1()
    if err != nil { panic(err) }
    if !ok { break }
    switch event.Kind {
    case cui.ValueNotificationScalarChangeV1:
        fmt.Println(event.Scalar.Value)
    case cui.ValueNotificationTextChangeV1:
        fmt.Println(event.Text.Text)
    case cui.ValueNotificationSelectionChangeV1:
        fmt.Println(event.Selection.Handle)
    }
}
```

The example assumes imports `fmt` and `github.com/mattmezza/cui/bindings/go/cui`.
Call `Step` after host input as appropriate; it does not automatically dispatch Go
handlers. Do not also drain through `Dispatch`/`Run` when manual ownership is intended.
All consumers divide the same queue rather than receiving independent copies.

`ValueNotificationKindV1` is a separate enum, with activation, boolean, table,
surface-close and legacy alternatives plus scalar/text/selection. Exactly the
kind-selected payload pointer is nonnil; activation/legacy have no typed pointer.
The new payloads are `ScalarChangeV1{Value float64}`, `TextChangeV1{Text string}` and
`SelectionChangeV1{Handle Handle, Node *Node}`. The common fields mirror the existing
view, including complete owning `LegacySnapshotV1`. Existing enum values/types do
not acquire extra alternatives.

Frames remain exact `uint64`, handles/indices exact `uint32`, scalar values binary64.
NumberInput retains its double precision; Slider/Rating cannot recover precision
already lost in float models. See [the C allowlist](BRIDGE_VALUE_NOTIFICATIONS.md)
for the four scalar, four plain-text and five selection producers. Combobox/menu
and unsupported producers remain LEGACY, with no JSON parsing or invented evidence.
The bridge has no secure-text configuration or inferred redaction. This API is not
a forwarding layer for all direct-C event facades.

Values, strings and identities are copied and survive later model mutation/removal
and app disposal. Go records are caller-mutable, not frozen objects. Payload pointers
point to owned Go allocations, not C storage. Optional `Node` references are live
objects resolved by exact slot **and generation**, not immutable model snapshots.
A removed historical selection retains its identity but resolves to nil.

Both dynamic symbol lookup and the portable static weak-symbol path independently
resolve size/version/category/poll capabilities. Only advertised known category
bits are requested; unknown capability bits are ignored. Missing optional symbols,
wrong layout/version or no known category fails before polling, without fallback
to a legacy drain. Older libraries remain usable through existing polling APIs.

The existing allocation policy starts at 4097 bytes, permits one strictly growing
retry and caps capacity at 1 MiB including NUL. `ErrNotificationPayloadLimit` and
inconsistent retries leave the live record queued. Successful native polling
consumes before decoding; malformed kind/tag/metadata/UTF-8/payload errors cannot
roll the record back. Decode checks include genuine frame presence, legacy identity
consistency, finite scalar values, full selection identity and negotiated tags.
No source/input-index/activation metadata is fabricated.

## Handle applied numeric changes

Call `app.SupportsScalarChangeCallbacks()` to check the bundled SDK or loaded
bridge. Register `OnScalarChange(func(cui.ScalarChangeNotificationV1))` on a
Slider, NumberInput, Rating or Pagination builder. For a live mounted control,
use `SetScalarChangeHandler` to register or replace the handler and check the
returned error. Passing `nil` restores ordinary Change. Older providers
continue to support `OnChange`.

```go
quantity.OnScalarChange(func(event cui.ScalarChangeNotificationV1) {
    if err := status.SetText(fmt.Sprintf("%g items", event.Value)); err != nil {
        panic(err)
    }
})
```

The owning snapshot contains the applied `Value` and the live owner `Node`.
`HasFrame` distinguishes a captured frame from a NumberInput Settings reset
made between steps. The value and metadata stay available after removal or
close. Handlers run on the app's owner thread during `Dispatch` after `Step`
or through `Run`. They observe changes already applied by the component.

A typed handler takes precedence over ordinary Change for that record.
Manual polling consumes the same record. A callback that registers the
first scalar handler enables its category on the next drain. Within an
active drain, each record uses the handler then installed for its owner.
Clearing or removing the last handler drops the category on the next drain.
Scalar-only dispatch uses the 4097-byte buffer. An oversized record stays
queued for a manual retry.

Run the order preview from the repository root. It exercises all four
controls and prints `Order preview updated` in the headless run. The optional
native run uses SDL3, FreeType and HarfBuzz.
[Example source](../bindings/go/examples/scalar_callbacks/main.go) ·
[Go SDK setup](GO_BUILDERS.md#packaged-build-time-cui-bridge)

```sh
cd bindings/go
go run ./examples/scalar_callbacks
go run -tags cui_native ./examples/scalar_callbacks -font ../../third_party/inter/Inter-Regular.otf
```

## Handle applied text changes

Call `app.SupportsTextChangeCallbacks()` to check the bundled SDK or loaded
bridge. Register `OnTextChange(func(cui.TextChangeNotificationV1))` on an
Input, Textarea, Editor or InputGroup builder. On a mounted field,
`SetTextChangeHandler` registers or replaces the handler and returns an error
if the provider lacks support. Passing `nil` restores ordinary `OnChange`.

```go
title.OnTextChange(func(event cui.TextChangeNotificationV1) {
    if err := preview.SetText(event.Text); err != nil {
        panic(err)
    }
})
```

The owning Go string contains the final text for that field submission,
including an empty value. `HasFrame` is false for a Settings Input reset
between steps. Keep the text and metadata after removal or close. The `Node`
wrapper follows the mounted node's lifetime.

Handlers run during `Dispatch` after `Step`, or through `Run`. A typed handler
takes precedence over ordinary Change for its record. Manual polling also
consumes the record. Within an active TEXT drain, each record uses the handler
then installed for its owner. Registering the first TEXT handler during a
drain takes effect on the next drain. Submit and addon Click keep their own
records and order. A direct `SetText` is silent. TEXT-only dispatch uses the
4097-byte polling buffer. A larger record stays queued for a manual retry.

The release draft shows four live previews and exercises all four text fields
in its headless run. The optional native run uses SDL3, FreeType and HarfBuzz.
[Example source](../bindings/go/examples/text_callbacks/main.go) ·
[Go SDK setup](GO_BUILDERS.md#packaged-build-time-cui-bridge)

```sh
cd bindings/go
go run ./examples/text_callbacks
go run -tags cui_native ./examples/text_callbacks -font ../../third_party/inter/Inter-Regular.otf
```

## Handle applied selection

Use `OnSelectionChange(func(cui.SelectionChangeNotificationV1))` on a
RadioGroup, Tabs, Select, single List or Stepper. Call
`app.SupportsSelectionChangeCallbacks()` before registration when the app
may load an older shared bridge. `SetSelectionChangeHandler` returns
`ErrSelectionChangeCallbacksUnavailable` on an unsupported mounted
provider. Mount checks a builder's opt-in before attaching its nodes.

```go
staging, production := cui.Item("staging", "Staging"), cui.Item("production", "Production")
environment := cui.RadioGroup("environment").Children(staging, production).Selected(staging)
if app.SupportsSelectionChangeCallbacks() {
    environment.OnSelectionChange(func(event cui.SelectionChangeNotificationV1) {
        fmt.Println("Deployment target selected", event.SelectedHandle)
    })
} else {
    environment.OnChange(func(event cui.Event) {
        fmt.Println("Deployment target selected", event.SelectedHandle)
    })
}
```

Handlers run synchronously on the app's goroutine during `Dispatch` after
`Step` or through `Run`. The typed handler takes precedence over ordinary
Change for that record. Pass `nil` to restore ordinary Change. The first
registration during a drain takes effect on the next drain. Within an active
category, each delivery uses its owner's current handler.

`SelectedHandle` preserves the Item slot and generation at enqueue.
`SelectedNode` resolves the exact Item while it is mounted and can be nil
after removal. The copied handle and frame remain available after close.
Programmatic selection setters stay silent. List can report the same Item
on another activation. Select may suppress a submission that returns to
its initial choice. Manual polling consumes the same record without calling a
handler. A dispatch capacity error leaves the record available for manual retry.

The deployment review binds RadioGroup, Select and Stepper to a rendered
summary. The default run checks all three headlessly. The optional native
run needs SDL3, FreeType and HarfBuzz.

```sh
cd bindings/go
go run ./examples/selection_callbacks
go run -tags cui_native ./examples/selection_callbacks -font ../../third_party/inter/Inter-Regular.otf
```

[Example source](../bindings/go/examples/selection_callbacks/main.go) ·
[Go SDK setup](GO_BUILDERS.md#packaged-build-time-cui-bridge)

## Named Dialog action activations

`SupportsDialogActionNotifications()` checks the matching optional category.
`PollDialogActionNotificationV1()` consumes one record and returns
`(DialogNotificationV1, bool, error)`. The record has either `Action` for an
owned `DialogActionNotificationV1` or `Value` for an ordinary
`ValueNotificationV1`. The old value and Attachment polls keep their existing
types and see the named action as an ordinary Button Click. An unsupported
provider returns `ErrDialogActionNotificationsUnavailable` before a queue
record is consumed.

The copied action contains the full Button and `DialogHandle` identities,
`Role`, `Source`, optional `EventIndex`, exact `Frame` and legacy snapshot.
`Node` and `Dialog` resolve live objects by full handle. `Source` uses
`ActivationSourceUnknownV1` for missing evidence. A nil `EventIndex` denotes
unavailable evidence. Use the separate Surface CLOSE notification to observe
the outcome. [Reports example and build instructions](DIALOG_COMPOSITION.md#read-named-footer-actions-in-go)

The Linux headless suite covers the bundled bridge, an explicitly loaded
current bridge, and synthetic evidence validation. Configure with
`-DCUI_GO_DIALOG_ACTION_TESTS=ON` and build `cui_bridge` and
`cui_go_dialog_action_provider`. The optional
`-DCUI_GO_DIALOG_ACTION_LEGACY_LIBRARY=/path/to/libcui_bridge.so` includes a
real composed Dialog provider that lacks the new category.

```sh
python scripts/test_local.py --build-dir build -- -R '^bridge_go_dialog_action_'
```

## Built-in Dialog close causes

`SupportsDialogCloseNotifications()` checks the matching optional category.
After `Step(dt)`, call `PollDialogNotificationV1()` for one
`DialogInteractionNotificationV1`. Its `Close` field holds a
`DialogCloseNotificationV1` snapshot. The other alternatives are `Action`
for supported named Footer activations and `Value` for other records.
`PollDialogActionNotificationV1()` keeps its original return type.

The snapshot contains the copied handle, exact frame, existing result,
typed cause and any available input evidence. `Node` resolves the live
owner by full handle. Missing `Source` is `ActivationSourceUnknownV1`.
`EventIndex` is nil when unavailable. If the close category is unavailable,
the combined poll returns `ErrDialogCloseNotificationsUnavailable` before
reading the queue. [Complete Reports workspace](DIALOG_COMPOSITION.md#read-built-in-close-causes-in-go)

The same CTest set covers current bundled and dynamic providers, examples,
and isolated close wire validation. Build `cui_go_dialog_close_provider` for
the synthetic cases. Configure with
`-DCUI_GO_DIALOG_CLOSE_LEGACY_LIBRARY=/path/to/libcui_bridge.so` for a real
earlier provider with named Footer activations and without close causes.

## Accordion and Collapsible expansion

`app.SupportsDisclosureChangeNotifications()` checks the provider before
registering `OnDisclosureChange` on an Accordion or Collapsible. The handler
can read the affected widget, the owner, previous and final expanded values,
and the available input evidence. The same copied
`DisclosureChangeNotificationV1` is available through the shared interaction
poll. [Handler and runnable example](DISCLOSURE_EVENTS.md#handle-expansion-in-go)

## Handle DataTable interactions

Use `app.SupportsDataTableInteractions()` with a dynamically loaded provider.
After binding headers and rows, install `table.OnDataTableInteraction(handle)`
or call `SetDataTableInteractionHandler(handle)` between steps. The handler
enables capture for that table and receives copied records during `Dispatch`
or `Run`, after the CUI step. Each record carries exactly one of `Selection`,
`Sort`, `Activation` and `Context`. Row keys are stable unsigned 32-bit values.
Columns are one-based. The frame-local `EventIndex` is optional and `Source`
can be unknown. The context variant requests application action, such as
opening a menu. Sorting records the applied direction while the app still
owns the ordering of its rows.

For a manual drain, use `table.CaptureDataTableInteractions(true)` and read
`event.DataTableInteraction` from `app.PollInteractionNotificationV1()`. Passing
nil to `SetDataTableInteractionHandler` leaves capture armed. Use
`SetDataTableInteractionCapture(false)` to stop future records. Captured
records survive disabling, and removing the table discards its pending
records. Retained snapshots already copied to Go can outlive the app.

Exact operations share the bounded FIFO with the existing summary events.
Legacy polling skips exact operations. The shared poll can read both exact
and summary records. Choose a single event path for each side effect.
On an older provider, keep capture disabled and handle the ordinary summary.

[Runnable inbox](../bindings/go/examples/data_table_interactions/main.go)

```sh
cd bindings/go
go run ./examples/data_table_interactions
```

The default run verifies that a header click reorders the inbox headlessly.
For a native window, append `--font /path/to/Inter-Regular.ttf` and use an
SDL-enabled provider. On Linux, the repository verifies bundled, dynamic
and incomplete-provider cases through the isolated display wrapper.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON -DCUI_GO_DATA_TABLE_INTERACTION_TESTS=ON
cmake --build build --parallel 2 --target cui_data_table_interaction_fixture
python scripts/test_local.py --build-dir build -- -R '^bridge_go_data_table_interactions_'
```

## Evidence and reproduction

`bindings/go/cui/value_notifications_v1_test.go` exercises real queued NumberInput,
Input and RadioGroup events in both static and dynamic builds, binary64 precision,
old/new FIFO interleaving, setter/disabled silence, copied UTF-8 and actual removal of a historical selection.
Go's public mounted-tree API cannot append/recreate a replacement in this fixture.
A separate **synthetic registry entry** checks same-slot/different-generation lookup;
this is not Go allocator-reuse proof. Actual C allocator reuse is covered separately
by C/Python/JS tests. An actual older initial-V1 library proves unavailable value
polling leaves queued text available to the old poll.

Build test executables offline, without regenerating SDK copies:

```sh
cd bindings/go
GOTOOLCHAIN=local GOPROXY=off go test -tags cui_dynamic -c ./cui -o "$build_dir/go-dynamic.test"
GOTOOLCHAIN=local GOPROXY=off go test -c ./cui -o "$build_dir/go-static.test"
```

Use `CGO_CFLAGS=-I/absolute/canonical/include` when testing against a newer canonical
header before SDK regeneration. Register executables in an external CTest harness.
Set `CUI_VALUE_REAL=1` for real producers; dynamic mode also needs an absolute
`CUI_BRIDGE_LIBRARY`. For an actual older library set `CUI_VALUE_OLD=1` and run only
`-test.run=^TestValueNotificationV1TextFIFO$`. Static portable checks exclude
`-test.skip=^TestNativeRunLifecycle$`; SDL runner tests need their native build/font
and are outside this portable slice. Existing V1 and other portable Go tests remain
included. Run CTest only through `python scripts/test_local.py --build-dir "$build_dir"`.

The isolated Linux provider in `cui/testdata/value_notifications_provider.c` is
synthetic protocol evidence, not input evidence. Compile it with strict C11 warnings,
`-fPIC -shared`, canonical `-Iinclude`, and `-Wl,--no-as-needed -L"$old_bridge_dir"
-lcui_bridge -Wl,-rpath,"$old_bridge_dir"`. It depends on the actual older bridge for
normal App functions; do not substitute it for production. The no-known-category and missing-query modes also retain actual queued text for the old poll. A second build with
`-DCUI_VALUE_FIXTURE_MISSING` omits the category query. Point dynamic library selection
to the provider and run only `TestValueNotificationV1Protocol`, fresh process per
`CUI_VALUE_FIXTURE` mode: `edges`, `capacity`, `size`, `unavailable`, `missing`, `limit`,
`zero`, `repeat`, `tag`, `kind`, `utf8`, `nul`, `flags`. These check exact uint64 extremes,
unknown capability filtering, optional exports, malformed output and bounded copies.

Rust value wrappers and generated SDK publication remain separate integration work.

The repository integrator runner also stages current SDK sources and registers
static, dynamic, legacy, protocol and actual older-library cases offline:

```sh
python scripts/test_notification_bindings.py --build-dir /absolute/validation-dir \
  --library /absolute/current/libcui_bridge.so \
  --value-older-library /absolute/initial-v1/libcui_bridge.so
```

The older value library must expose initial V1 but lack the new value symbols.
Without it, missing-export/older-library no-drain cases are explicitly deferred.
The independent `--older-library` option tests a genuinely pre-V1 library instead.

## Resize and reorder DataTable columns

Set one layout per bound source column. Check `SupportsDataTableColumns`
when using an externally supplied library. Column resizing and reordering
work independently of `SupportsDataTableColumnEvents`. In an app that does
not observe these changes, omit the handler.

```go
inbox := cui.DataTable("inbox").
	TableDataKeyed([]string{"Subject", "Sender"},
		[][]string{{"Release notes", "Build team"}}, []uint32{101}).
	ConfigureTableColumns([]cui.DataTableColumnLayout{
		{Width: 178, Minimum: 108, Maximum: 260, Resizable: true, Movable: true},
		{Width: 142, Movable: true},
	}).
	OnDataTableColumnEvent(func(event cui.DataTableColumnNotificationV1) {
		if event.Width != nil {
			fmt.Printf("Column %d is %.0f wide\n", event.Column, event.Width.Width)
		} else if event.Move != nil {
			fmt.Printf("Column %d moved to position %d\n", event.Column, event.Move.Index+1)
		}
	})
```

After mounting, read `inbox.TableColumnLayout(0)` for source column zero.
It returns the applied width, bounds, flags and a zero-based display index.
Input events carry a stable one-based source key and available input evidence.
Drag a resize grip at a header edge, drag a movable heading across its
neighbor, or focus the heading and use Ctrl+Left/Right.

For manual polling, use `CaptureDataTableColumnEvents(true)` and read the
`DataTableColumn` variant of `PollInteractionNotificationV1` before Dispatch.
Pass `nil` to `SetDataTableColumnEventHandler` to remove a callback while
preserving capture. Disabling capture leaves already queued changes readable.
Same-column-count keyed row replacement preserves layouts and display order.
Positional replacement, a different column count, or `SetDataTableColumns(nil)`
restores defaults. Existing sort and selection keep using source columns.

The full inbox exercises resizing, changing the display position and sorting
keyed rows. Run from `bindings/go` with `go run ./examples/data_table_interactions`.
Add `-font /absolute/path/to/font.ttf` for the SDL variant.
[Runnable Go source](../bindings/go/examples/data_table_interactions/main.go)

## Pin DataTable columns

Pin a leading prefix in display order. The rest of the table scrolls
horizontally. Same-count keyed refreshes preserve the pins. A positional
replacement or changed column count clears them.

```go
inbox := cui.DataTable("inbox").
	TableDataKeyed([]string{"Subject", "Status"},
		[][]string{{"Release notes", "Ready"}}, []uint32{101}).
	VisualSize(168, 160)
supported, err := app.SupportsDataTableColumnPinning()
if err != nil {
	return err
}
if supported {
	inbox.PinTableColumns(1)
}
if err := app.Mount(cui.Column("root").Children(inbox)); err != nil {
	return err
}
```

Use `inbox.TablePinnedColumnCount()` after mounting. Change the count
between steps with `SetDataTablePinnedColumnCount`. Pass zero to unpin.

[Pinning and viewport behavior](BRIDGE_COMPONENTS.md#pin-retained-datatable-columns-in-c)

## Show DataTable loading

After binding a matrix, use `table.TableLoading(true)` before mounting or
`table.SetDataTableLoading(true)` between steps. Use `app.SupportsDataTableLoading()`
to check the provider. On the UI thread, apply the accepted rows and clear loading.

```go
if err := table.SetTableKeyed([]string{"Subject", "Status"},
    [][]string{{"Release notes", "Ready"}}, []uint32{11}); err != nil {
    return err
}
return table.SetDataTableLoading(false)
```

The flag survives data replacement and pauses paging while set. [Loading and paging contract](BRIDGE_COMPONENTS.md#show-a-retained-datatable-loading-state)

## Enable DataTable row headers

Enable the numbered leading band on a keyed table. If your app can load
external bridges, check `SupportsDataTableRowHeaders` for layout and
`SupportsDataTableRowHeaderEvents` before registering a handler.

```go
inbox := cui.DataTable("inbox").
	TableDataKeyed([]string{"Subject"}, [][]string{{"Release notes"}}, []uint32{101}).
	ConfigureTableRowHeaders(true, 0).
	OnDataTableRowHeaderEvent(func(event cui.DataTableRowHeaderNotificationV1) {
		switch event.Reason {
		case cui.DataTableRowHeaderActivateV1:
			fmt.Println("Open message", event.RowKey)
		case cui.DataTableRowHeaderContextV1:
			fmt.Println("Show actions for message", event.RowKey)
		}
	})
```

Width zero uses 40 logical pixels. Explicit widths are 16 through 256.
After mount and Step, use `inbox.TableRowHeaderBounds(101)` to query the
mounted box. Keyed refreshes preserve the band. Row mode allows selection
through the band. In Cell and Column modes, the row header can be focused
and invoked while the current selection stays in its chosen mode.

The handler runs in `Dispatch` after Step. For manual delivery, enable
`CaptureDataTableRowHeaderEvents(true)` and read the `DataTableRowHeader`
field from `PollInteractionNotificationV1` before dispatch. Setting the
handler to `nil` leaves capture enabled. Disabling capture preserves records
already queued. Snapshots own the key and available input evidence.

From `bindings/go`, run `go run ./examples/data_table_interactions` to open
a row by key in a headless frame. Add `-multi` to select and archive a range
or `-font /absolute/path/to/font.ttf` to use a native SDL window.
[Runnable Go inbox](../bindings/go/examples/data_table_interactions/main.go)

## Select and archive several DataTable rows

Bind a keyed matrix and configure a capacity before mounting. State setters
copy the source keys, apply silently, and accept up to 4096 selected pairs.

```go
status := cui.Label("Choose messages")
inbox := cui.DataTable("inbox").
    TableDataKeyed([]string{"Subject"}, [][]string{{"Design review"}, {"Release notes"}}, []uint32{31, 80}).
    SelectionMode(cui.SelectRows).
    ConfigureTableMultiSelection(32).
    OnDataTableSelectionSet(func(event cui.DataTableSelectionSetNotificationV1) {
        _ = status.SetText(fmt.Sprintf("%d messages selected", len(event.Value)))
    })
if err := inbox.ReplaceDataTableSelectionSet([]cui.DataTableSelectionPair{{RowKey: 31}}); err != nil {
    return err
}
```

In row mode `Column` is zero. Column mode uses a one-based source column
and zero `RowKey`. Cell mode uses both axes. `DataTableSelectionSet` returns an
independent copy in unspecified order. Replacement makes the last supplied
pair the range anchor. Pass `nil` to clear the set or set capacity zero to
restore single selection. Same-column-count keyed refreshes preserve surviving
pairs. Use `SupportsDataTableMultiSelection` and
`SupportsDataTableSelectionSetEvents` to check the two capabilities.

An exact record owns both canonical sets, their primary pairs, and input
evidence when available. `EventIndex` is optional even when `Source` is known.
Use `OnDataTableSelectionSet` for after-step delivery through `Dispatch` or
enable `CaptureDataTableSelectionSets(true)` and read the
`DataTableSelectionSet` field of `PollInteractionNotificationV1`. Both paths
consume the same queue. Passing a nil handler keeps capture. Disabling
capture stops new snapshots and preserves those already queued.

Run from `bindings/go`. The headless run exercises Shift range selection
and archives both selected messages. Add `-font /path/to/Inter-Regular.ttf`
to open a window with an SDL-enabled provider.

```sh
go run ./examples/data_table_interactions -multi
```

[Runnable inbox](../bindings/go/examples/data_table_interactions/main.go) ·
[C selection contract](BRIDGE_COMPONENTS.md#select-multiple-retained-datatable-rows-or-cells-in-c)
