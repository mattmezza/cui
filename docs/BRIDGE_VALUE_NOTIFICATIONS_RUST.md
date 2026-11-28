# Rust owning value notifications

`App::poll_value_notification_v1(&mut self) -> Result<Option<ValueNotificationV1>>`
is a separate opt-in owning view over the existing queue. It returns the
`ValueNotificationV1` enum. A successful poll consumes one record from the
same FIFO read by `poll_notification_v1`, `dispatch` and `run`.

Use `poll_interaction_notification_v1` to receive the supported typed categories together,
including ButtonGroup changes and Accordion or Collapsible expansion.
[Shared stream and runnable example](BRIDGE_VALUE_NOTIFICATIONS.md#read-one-typed-interaction-stream) ·
[Typed expansion and owner handlers](DISCLOSURE_EVENTS.md#handle-expansion-in-rust)

```rust
use cui_builders::{App, Kind, ValueNotificationV1};
fn main() -> Result<(), cui_builders::Error> {
let mut app = App::headless(640., 480.)?;
let root = app.root(Kind::Column, "root")?;
app.child(root, Kind::Input, "name")?;
app.step(1. / 60.)?;
while let Some(event) = app.poll_value_notification_v1()? {
    match event {
        ValueNotificationV1::ScalarChange(_, value) => println!("{value}"),
        ValueNotificationV1::TextChange(_, text) => println!("{text}"),
        ValueNotificationV1::SelectionChange(_, selected) => println!("{:?}", selected.handle),
        _ => {}
    }
}
Ok(())
}
```

Call `step` after host input as needed.
`step` does not dispatch Rust callbacks. Choose manual draining or the existing
callback dispatch loop deliberately.

The separate enum retains activation, boolean, table, surface-close and legacy
alternatives, and adds `ScalarChange(MetadataV1, f64)`,
`TextChange(MetadataV1, String)` and
`SelectionChange(MetadataV1, SelectionChangeV1)`. The latter contains
`handle: RawHandle` and `node: Option<Node>`. Full legacy snapshots remain available
in common metadata. Strings/numeric values/identities are owned Rust data and survive
later mutation, removal, queue reuse and app drop. Rust callers can mutate their own
returned values; this is not an immutable model snapshot.

Frames are exact `u64`, slots/generations/indices exact `u32`, scalar values binary64.
NumberInput keeps its double precision; Slider/Rating cannot recover precision
already lost in float models. Optional Node capabilities are checked against the
current full C slot/generation using a read-only getter before being returned; a
removed identity does not resolve to a replacement generation. Node values remain
live capabilities, not retained C objects; later operations still validate them.

See [the C allowlist](BRIDGE_VALUE_NOTIFICATIONS.md) for the four scalar, four plain
text and five selection producers. Combobox/menu and unsupported producers remain
LEGACY. Nothing parses their JSON or invents input source, activation or index
metadata. No bridge secure-text configuration or inferred redaction is provided.
This does not establish uniform direct-C component-event-facade coverage.

Dynamic builds resolve optional size/version/category/poll exports, verify layout,
and request only advertised known category bits. Unknown capability bits are ignored.
Missing exports, unsupported version or no known categories return `Error(9)` before
polling, without fallback to another drain. A layout mismatch returns
`NOTIFICATION_PROTOCOL_ERROR`. Older dynamic libraries remain usable through their
existing APIs. **Static builds link strong symbols from the paired bundled SDK**, as
the existing Rust V1 implementation does; rebuild the crate with its matching bundled
bridge. Compatibility with mismatched older static archives is not promised. Rust
stable provides no portable weak-symbol mechanism here.

The shared allocation policy starts at 4097 bytes and permits one strictly growing
retry capped at 1 MiB including NUL. `NOTIFICATION_PAYLOAD_LIMIT` and inconsistent
capacity responses leave a live record queued. Successful native polling consumes
before decode; malformed output cannot be rolled back. Validation covers schema,
flags, kind/tag, legacy/frame/identity consistency, negotiated tags, finite scalar
values, selected identities, UTF-8 and NUL termination. Invalid UTF-8 returns `Error(7)`;
other malformed output returns `NOTIFICATION_PROTOCOL_ERROR`.

## Handle applied numeric changes

Use `app.supports_scalar_change_callbacks()` to probe the provider. Register
`on_scalar_change` through the builder or with a live Slider, NumberInput,
Rating or Pagination handle on `App`. The handler receives
`&ScalarChangeNotificationV1` with `value: f64` and copied metadata. Clone
the snapshot to keep it after the handler returns. The live owner handle can
expire independently of the value. `metadata.has_frame` distinguishes a
captured frame from a NumberInput Settings reset made between steps.

The handler runs synchronously during `dispatch` after `step`, or through
`run_with`. It observes the applied value and takes precedence over ordinary
Change for that record. Store application state in the callback and update the
UI after dispatch or in the `run_with` after-frame hook. Choose a handler or
manual polling for each side effect because both consume the same records.

Use `clear_scalar_change_handler(node)` to restore ordinary Change. Removal
and close release registered handlers. When dispatch starts with zero scalar
handlers, it leaves the scalar callback category disabled. Scalar-only
dispatch uses the ordinary 4097-byte buffer. A capacity error leaves the
record queued for a manual retry.

The order preview updates a total, confidence rating and page using the four
supported controls. Run it from the repository root. The first command runs
headlessly and prints `Order preview updated`. The second opens the app with
the native feature and uses SDL3, FreeType and HarfBuzz.
[Example source](../bindings/rust/examples/scalar_callbacks.rs) ·
[Rust setup](RUST_BUILDERS.md)

```sh
cargo run --offline --locked --manifest-path bindings/rust/Cargo.toml --example scalar_callbacks
cargo run --offline --locked --manifest-path bindings/rust/Cargo.toml --features native \
  --example scalar_callbacks -- third_party/inter/Inter-Regular.otf
```

## Handle applied text changes

Call `app.supports_text_change_callbacks()` to check the bundled SDK or loaded
bridge. Use the builder's `on_text_change` method or
`app.on_text_change(node, handler)` on an Input, Textarea, Editor or InputGroup.
Use `clear_text_change_handler(node)` to restore ordinary Change. Providers
without TEXT support still deliver ordinary Change.

```rust
let copy = draft.clone(); // Rc<RefCell<String>>
app.on_text_change(title, move |event| {
    *copy.borrow_mut() = event.text().to_owned();
})?;
```

The callback borrows an owned `TextChangeNotificationV1` during dispatch after
`step`. `event.text()` reads the copied UTF-8 from the snapshot, including
an empty value. Clone the event to keep both text and metadata after the call.
A Settings Input reset between steps has `metadata.has_frame == false`.
Removal and close release registered handlers.

The typed handler takes precedence over ordinary Change for its record.
Manual polling consumes the same record. Input and InputGroup can also send
the independent per-Enter Submit, and addon Click keeps its own order.
Direct text setters stay silent. TEXT-only dispatch uses the 4097-byte buffer.
A capacity error leaves the record queued for a manual retry.

The release draft updates a summary from the four fields. Apply updates after
`dispatch()` or in the `run_with` after-frame hook. The first command runs
headlessly and prints `Release draft preview updated`. The optional native run
uses SDL3, FreeType and HarfBuzz.
[Example source](../bindings/rust/examples/text_callbacks.rs) ·
[Rust setup](RUST_BUILDERS.md)

```sh
cargo run --offline --locked --manifest-path bindings/rust/Cargo.toml --example text_callbacks
cargo run --offline --locked --manifest-path bindings/rust/Cargo.toml --features native \
  --example text_callbacks -- third_party/inter/Inter-Regular.otf
```

## Handle applied selection

Register `on_selection_change` on RadioGroup, Tabs, Select, single List or
Stepper through the builder or `App`. Probe
`app.supports_selection_change_callbacks()` when the app may load an older
shared bridge. The handler receives a borrowed `&SelectionChangeNotificationV1`
and runs synchronously during `dispatch()` after `step()`.

```rust
let environment = app.child(root, Kind::RadioGroup, "environment")?;
let staging = app.build_child(environment, Kind::Item, "staging")?.text("Staging")?.finish();
app.build_child(environment, Kind::Item, "production")?.text("Production")?;
app.select(environment, staging)?;
if app.supports_selection_change_callbacks() {
    app.on_selection_change(environment, |event| {
        println!("Deployment target selected {:?}", event.selection.handle);
    })?;
} else {
    app.on_change_event(environment, |event| {
        println!("Deployment target selected {:?}", event.selected);
    })?;
}
```

The handler replaces ordinary Change for that record. Call
`clear_selection_change_handler(node)` to restore ordinary delivery. The
handler can update application state. Apply CUI changes after `dispatch()`
or in the `run_with` after-frame hook. Manual polling consumes the same
record without invoking a callback. A capacity error leaves a record available
for manual retry.

`selection.handle` preserves the captured Item slot and generation.
`selection.node` resolves that exact Item if it is still mounted. Clone the
snapshot to keep its metadata and handle after the call. Node removal and app
close release their handlers. Direct selection setters stay silent. An
activation can report the same List Item again. Select may suppress a
submission that returns to its initial choice.

The deployment review updates a visible summary using RadioGroup, Select
and Stepper. Run it from the repository root. The first command verifies
the three interactions headlessly. The native run needs SDL3, FreeType
and HarfBuzz.

```sh
cargo run --offline --locked --manifest-path bindings/rust/Cargo.toml --example selection_callbacks
cargo run --offline --locked --manifest-path bindings/rust/Cargo.toml --features native \
  --example selection_callbacks -- third_party/inter/Inter-Regular.otf
```

[Example source](../bindings/rust/examples/selection_callbacks.rs) ·
[Rust setup](RUST_BUILDERS.md)

## Named Dialog action activations

Check `App::supports_dialog_action_notifications()` and call
`App::poll_dialog_action_notification_v1()` after `step`.
`DialogNotificationV1::Action` carries the copied Button `MetadataV1`, full
`dialog_handle`, optional live `dialog`, `role`, optional `source` and
optional `event_index`. `DialogNotificationV1::Value` carries ordinary
value records, including the separate Close result. Existing value and
Attachment polls keep their previous types and see the named Button as an
ordinary activation.

An older provider without the category returns
`Error::DIALOG_ACTION_NOTIFICATIONS_UNAVAILABLE` before a record is consumed.
An incompatible V1 layout returns `NOTIFICATION_PROTOCOL_ERROR`. Use ordinary
callbacks or an existing poll on older shared providers. Choose one delivery
path for a side effect. [Runnable reports example](DIALOG_COMPOSITION.md#read-named-footer-actions-in-rust)

On Linux, configure with `-DCUI_RUST_DIALOG_ACTION_TESTS=ON`, then build
`cui_bridge` and `cui_rust_dialog_action_fixture`. The tests cover current
bundled and shared bridges, actual pointer and keyboard input, removal, and
separate synthetic wire validation. To check an older composed provider
without this category, configure
`-DCUI_RUST_DIALOG_ACTION_LEGACY_LIBRARY=/path/to/libcui_bridge.so`.

```sh
python scripts/test_local.py --build-dir build -- -R '^bridge_rust_dialog_action_'
```

## Built-in Dialog close causes

Check `App::supports_dialog_close_notifications()` before opting in, then
call `App::poll_dialog_notification_v1()` after `step`. A
`DialogNotificationV1::Close` holds the copied `DialogCloseNotificationV1`
with the result, typed cause and any available input evidence. A programmatic
request has no source or event index. The owner handle and frame live in
`metadata`, along with the optional live owner and copied legacy snapshot.
The poll can also return `Action` for supported named Footer activations
and `Value` for ordinary records, including the owner result after a named
Footer dismissal. [Complete Reports workspace](DIALOG_COMPOSITION.md#read-built-in-close-causes-in-rust)

An older provider without close causes returns
`Error::DIALOG_CLOSE_NOTIFICATIONS_UNAVAILABLE` before consuming a queue
record. The action-only poll, legacy polls and callbacks keep their
ordinary delivery. Use one shared-queue path for each side effect.

The same CTest set covers bundled and shared Linux providers, the workspace
example and wire validation. Build `cui_rust_dialog_close_fixture` for the
synthetic cases. Configure with
`-DCUI_RUST_DIALOG_CLOSE_LEGACY_LIBRARY=/path/to/libcui_bridge.so` to include a
real earlier provider with named Footer activations and without close causes.

## Handle DataTable interactions

Check `app.supports_data_table_interactions()` when loading a shared provider.
On a builder, bind headers and rows before calling
`on_data_table_interaction(handler)`. With an existing table, use
`app.on_data_table_interaction(table, handler)`. The handler enables capture and
borrows the owning snapshot during `dispatch` or `run`, after the CUI step.
Copy `event.interaction` or clone the record for later use. Match
`DataTableInteractionV1::Selection`, `Sort`, `Activation` and `Context`.
Context targets distinguish a body cell from a column header. Row keys are
stable `u32` values. Columns are one-based. `source` and the frame-local
`event_index` are independently optional.

For manual delivery, enable `capture_data_table_interactions(true)` on a
builder or call `app.set_data_table_interaction_capture(table, true)`. Read the
`DataTableInteraction` variant from `app.poll_interaction_notification_v1()`.
Clearing the handler leaves capture available for manual polling. Disabling
capture preserves records already queued. Removing the table drops its
pending records and releases the callback. Copied records can outlive the app.

Exact operations and the aggregate selection and sort summaries share the
existing bounded queue. The legacy poll skips the exact operations. Choose
one path for each side effect. For older providers, keep capture disabled and
handle the ordinary summaries. The app sorts and rebinds its own keyed rows.

[Runnable Rust inbox](../bindings/rust/examples/data_table_interactions.rs)

```sh
cargo run --offline --manifest-path bindings/rust/Cargo.toml --example data_table_interactions
```

The default run verifies a sort headlessly. With an SDL-enabled provider, pass
`-- --font /path/to/Inter-Regular.ttf` to open the interactive inbox. The sample
collects operations during dispatch and applies row or status updates in the
after-frame hook.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON -DCUI_RUST_DATA_TABLE_INTERACTION_TESTS=ON
cmake --build build --parallel 2 --target cui_data_table_interaction_fixture
python scripts/test_local.py --build-dir build -- -R '^bridge_rust_data_table_interactions_'
```

## Evidence and reproduction

`tests/value_notifications_v1.rs` uses actual NumberInput/Input/RadioGroup input in
both static and dynamic builds: precision, setter/disabled silence, old/new FIFO, existing Checkbox/DataTable typed alternatives,
owned copies after app drop, and actual selection removal plus same-slot/new-generation
replacement through Rust's public `child` API. Old and new selected identities remain
distinct and the historical event has no live Node. The old enum's exhaustive-match
fixture compiles unchanged.

Build offline using existing pinned dependencies (this crate adds none):

```sh
CUI_BRIDGE_LIB_DIR="$bridge_dir" CARGO_TARGET_DIR="$dynamic_target" \
  cargo test --offline --manifest-path bindings/rust/Cargo.toml --no-run
CARGO_TARGET_DIR="$static_target" \
  cargo test --offline --manifest-path bindings/rust/Cargo.toml --no-run
```

Register the resulting unit, builders, callback-panic, notification and value test
executables in an external CTest harness, with `CUI_VALUE_REAL=1` and
`--test-threads=1`. Serialized tests respect the process-global layout runtime.
Exclude `run_native` explicitly from these portable checks; SDL runner proof requires
its separate native build and font. Execute native CTest only through
`python scripts/test_local.py --build-dir "$build_dir"` (private Xvfb).

For older-library proof, run the dynamic value executable with an actual initial-V1
library selected through `LD_LIBRARY_PATH`, `CUI_VALUE_OLD=1`, and test filter
`real_text_fifo_or_older_library_no_drain`. It queues real UTF-8 input, checks value
polling is unavailable, then retrieves the unchanged text with old polling.

`tests/fixtures/value_notifications_provider.c` is separate Linux **synthetic protocol
proof**, not UI input evidence. Compile it with strict C11 warnings, `-fPIC -shared`,
canonical `-Iinclude`, and link normal App exports from an actual older bridge with
`-Wl,--no-as-needed -L"$old_bridge_dir" -lcui_bridge -Wl,-rpath,"$old_bridge_dir"`.
Compile another with `-DCUI_VALUE_FIXTURE_MISSING` to omit its category query.
Use `LD_PRELOAD` for the provider and `LD_LIBRARY_PATH` for the old bridge; run only
`synthetic_protocol` in a fresh dynamic test process per `CUI_VALUE_FIXTURE` mode:
`edges`, `capacity`, `size`, `unavailable`, `missing`, `limit`, `zero`, `repeat`, `tag`,
`kind`, `utf8`, `nul`, `flags`. This covers uint64 extremes, unknown-bit filtering,
partial exports, malformed output and bounded 8192-byte copies. The no-known-category
and missing-query modes also run the real text test to verify no drain.

Generated SDK/package publication is separate integrator work; no SDK copies change
in this wrapper slice.

## Resize and reorder DataTable columns

Check `app.supports_data_table_columns()` when using an externally supplied
library. Bind one copied layout per source column after binding the matrix.
Apps that need after-step observations also check
`app.supports_data_table_column_events()`.

```rust
use cui_builders::{DataTableColumnChangeV1 as Change, DataTableColumnLayout, Kind};

let inbox = app
    .build_child(root, Kind::DataTable, "inbox")?
    .data_table_keyed(&["Subject", "Sender"], &[&["Release notes", "Build team"]], &[101])?
    .configure_table_columns(Some(&[
        DataTableColumnLayout {
            width: 178., minimum: 108., maximum: 260., resizable: true, movable: true,
        },
        DataTableColumnLayout { movable: true, ..DataTableColumnLayout::fixed(142.) },
    ]))?
    .on_data_table_column_event(|event| match event.change {
        Change::Width { width, .. } => println!("Column {} is {width:.0} wide", event.column),
        Change::Move { index, .. } => println!("Column {} moved to position {}", event.column, index + 1),
        _ => (),
    })?
    .finish();
```

Read `app.table_column_layout(inbox, 0)?` for source column zero. Display indices
are zero-based. Input events carry one-based source keys. Drag the grip at the
edge of the header to resize. Drag a movable heading or use Ctrl+Left/Right on
the focused heading to reorder.

Use `capture_data_table_column_events(true)` and match
`InteractionNotificationV1::DataTableColumn` for manual polling. Poll before
Dispatch when you need to drain the records yourself. Clearing the handler
leaves capture enabled. Disabling capture preserves records already queued.
Keyed refreshes with the same column count preserve the applied widths and order.
Positional replacement, a different column count, or
`app.configure_table_columns(inbox, None)` restores defaults.

Run the full inbox headlessly with
`cargo run --offline --manifest-path bindings/rust/Cargo.toml --example data_table_interactions`.
Add `-- --font /absolute/path/to/font.ttf` for SDL.
[Runnable Rust source](../bindings/rust/examples/data_table_interactions.rs)

## Pin DataTable columns

Pin a leading prefix in display order. The rest of the table scrolls
horizontally. Same-count keyed refreshes preserve the pins. A positional
replacement or changed column count clears them.

```rust
let pinned = app.supports_data_table_column_pinning();
let inbox = app
    .build_child(root, Kind::DataTable, "inbox")?
    .data_table_keyed(&["Subject", "Status"], &[&["Release notes", "Ready"]], &[101])?
    .visual_size(168., 160.)?
    .finish();
if pinned {
    app.pin_table_columns(inbox, 1)?;
}
```

Use `app.table_pinned_column_count(inbox)?` to read the applied prefix
length. The builder also offers `.pin_table_columns(count)?` after the data
is set. Pass zero to unpin.

[Pinning and viewport behavior](BRIDGE_COMPONENTS.md#pin-retained-datatable-columns-in-c)

## Show DataTable loading

Use `table_loading(true)?` on the builder after binding the matrix or
`app.set_data_table_loading(table, true)?` between steps.
`app.supports_data_table_loading()` checks the provider. Apply the accepted
rows and clear loading on the UI thread.

```rust
app.data_table_keyed(table, &["Subject", "Status"],
    &[&["Release notes", "Ready"]], &[11])?;
app.set_data_table_loading(table, false)?;
```

The flag survives data replacement and pauses paging while set. [Loading and paging contract](BRIDGE_COMPONENTS.md#show-a-retained-datatable-loading-state)

## Enable DataTable row headers

Bind the keyed matrix first. For externally supplied bridges, probe
`supports_data_table_row_headers()` for layout and
`supports_data_table_row_header_events()` for event capture separately.

```rust
use cui_builders::{DataTableRowHeaderReasonV1 as Reason, Kind};

let inbox = app
    .build_child(root, Kind::DataTable, "inbox")?
    .data_table_keyed(&["Subject"], &[&["Release notes"]], &[101])?
    .configure_table_row_headers(true, 0.)?
    .on_data_table_row_header_event(|event| match event.reason {
        Reason::Activate => println!("Open message {}", event.row_key),
        Reason::ContextRequest => println!("Show actions for message {}", event.row_key),
        _ => (),
    })?
    .finish();
```

Width zero uses 40 logical pixels. Explicit widths are 16 through 256.
After a completed step, `app.table_row_header_bounds(inbox, 101)?` returns
the mounted box. Keyed refreshes preserve the band. Row mode allows
selection through the band. Cell and Column modes preserve their
selection when a row header is invoked.

The owner handler runs in `dispatch()` after step. Clone a record to retain
it. For manual polling, enable `capture_data_table_row_header_events(true)`
and match `InteractionNotificationV1::DataTableRowHeader` before dispatch.
Clearing the handler leaves capture enabled. Disabling capture preserves
records already queued.

From the repo root, run
`cargo run --offline --manifest-path bindings/rust/Cargo.toml --example data_table_interactions`
for a headless open by stable key. Add `-- --multi` to select and archive a
range or `-- --font /absolute/path/to/font.ttf` to use a native SDL window.
[Runnable Rust inbox](../bindings/rust/examples/data_table_interactions.rs)

## Select and archive several DataTable rows

Enable a bounded selection set on a bound table. Check
`app.supports_data_table_multi_selection()` for live state and
`app.supports_data_table_selection_set_events()` for exact notifications when
the app can load an external bridge.

```rust
use cui_builders::{DataTableSelectionMode, Kind};

let inbox = app
    .build_child(root, Kind::DataTable, "inbox")?
    .data_table_keyed(
        &["Subject", "Sender"],
        &[&["Release notes", "Build team"], &["Design review", "Morgan"]],
        &[101, 205],
    )?
    .data_table_selection_mode(DataTableSelectionMode::Row)?
    .configure_table_multi_selection(64)?
    .on_data_table_selection_set(|change| {
        println!("{} selected", change.value.len());
    })?
    .finish();

let selected = app.table_selection_set(inbox)?;
```

Use Ctrl+click to toggle rows and Shift+click or Shift+Down to select a range.
A row pair uses the stable row key and column zero. Column pairs use row key
zero and a one-based source column. Cell pairs use both keys. Same-column-count
keyed refreshes retain surviving pairs. `replace_table_selection_set` copies
the supplied pairs and emits no event. Its last pair becomes the primary.

The callback runs during dispatch after step. Clone its notification to retain
both sorted snapshots and the historical input evidence. The primary can be
outside the selected set after a toggle. Use the set itself for membership.
For manual delivery, enable `capture_data_table_selection_sets(true)` on the
builder and match `InteractionNotificationV1::DataTableSelectionSet` before
dispatch drains the shared queue.

Run the inbox headlessly, including its range-selection and archive checks.

```sh
cargo run --offline --manifest-path bindings/rust/Cargo.toml --example data_table_interactions -- --multi
```

Append `--font /absolute/path/to/font.ttf` to open a native window.
[Runnable Rust inbox](../bindings/rust/examples/data_table_interactions.rs)
