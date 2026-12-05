# Controlled typed Slider through the C bridge

Unreleased C bridge, Python, Node/TypeScript, Go and Rust subsets. Include `<cui/cui_bridge.h>` from the same revision as
the library. `cui_bridge_slider_model_versions() & 1` advertises this independent
schema; old libraries lack this symbol. Foreign loaders must resolve the entire
optional symbol group before use. The [Python controlled builder](PYTHON_SLIDER_MODEL.md) wraps this route; [Node/TypeScript](NODE_SLIDER_MODEL.md) uses the same copied C records; [Go](GO_SLIDER_MODEL.md) owns value copies with explicit acceptance.
The [Rust subset](RUST_SLIDER_MODEL.md) uses a restricted callback context;
Linux dynamic and matching bundled-static checks passed on1.99.1, with MSRV1.85.1 pending. Existing `slider()` builders keep their scalar
float precision, autoacceptance and CHANGE timing.

Enable the owned request queue once, then create kind81 with
`cui_bridge_slider_model_create_v1(app, parent, key, ...)`. Use a Row or Column parent. A tree of ordinary Rows and Columns and
named Notification Body and Actions slots can host the model in C.
There is no implicit root. Use the versioned factory for all SliderModels.
[Notification example](NOTIFICATION_COMPOSITION.md#edit-an-interval-in-retained-c)
The normal bridge owns the UI tree, copied key/name, reducer and presentation
state. No model pointer or callback crosses this ABI.

## Values, authoring and lifetime

Config, queue options and receipts require exact `sizeof`, schema1 and reserved0;
all size arguments are bytes. Unknown enums/flags reject atomically. Domains and
values retain doubles: Single ignores `start` and copies it as0; Range requires
ordered start/end in the complete domain. Log bounds must be positive. Domain
step must be finite/nonnegative; zero means continuous. Source math and its
numerical limits are in [the value guide](SLIDER_MODEL_VALUES.md).

`rem` must be finite/positive; fixed `length` must be finite/positive. Parent-fill
ignores and canonicalizes length to0. Both orientations use ordinary source flow;
vertical parent-fill inside registered scroll and named Notification slots
remains unsupported. Reverse
changes fill, not numeric direction. Disabled uses `cui_bridge_set_disabled`;
readonly, request emission, reduced motion and focus-ring visibility are config
flags. Config/direct owner replacement/copied name/changed disabled policy revise
receipt authority. Configure retains the reducer so an active gesture can CANCEL
against its captured old kind/domain. Never automatically accept CANCEL values
under a changed domain.

Set a shared size with the same retained C setter used by other controls.

```c
cui_bridge_set_design_size(app, slider, CUI_BRIDGE_SIZE_SM);
/* Restore the configured rem. */
cui_bridge_set_design_size(app, slider, CUI_BRIDGE_SIZE_INHERIT);
```

The shared indicator extent sets the track thickness and thumb dimensions on
the next frame. The saved `rem`, axis and requested length remain intact.
INHERIT uses the latest `rem` supplied to the versioned config. Sizing itself
emits no request and leaves the current receipt window intact. A Notification
slot omits the slider for frames when it lacks room for the sized control,
using the ordinary omission rules for gestures and receipts. See the
[runnable C example](../bindings/bridge/examples/slider_model.c).

The copied queue is separate from all legacy polling. Capacity is1..4096, default
4096. Before each node reduces input, reserve conservatively `3*frame_events+1`
free records; CAPACITY leaves that node's reducer, input and callbacks untouched.
Drain backlog before retrying. Already emitted records/application effects are
not rolled back when another node or a later Core operation fails.

## Share width with another pane

In a [definite retained Row](RESPONSIVE_LAYOUT.md#fill-the-remaining-width-beside-a-fixed-pane),
a fixed horizontal SliderModel reserves its configured length. A vertical
SliderModel reserves its cross-axis width at the current size. A horizontal
SliderModel with `CUI_BRIDGE_SLIDER_PARENT` shares the remaining width equally
with growing siblings. For example, put a range slider and a TextView in the
same Row, then configure them to grow together.

```c
/* app, slider, and notes are live. config and value are the current owner copies. */
config.orientation = CUI_BRIDGE_SLIDER_HORIZONTAL;
config.layout = CUI_BRIDGE_SLIDER_PARENT;
cui_bridge_slider_model_configure_v1(app, slider, sizeof config, &config,
                                     sizeof value, &value);
cui_bridge_set_visual_size(app, notes, -1, 160);
```

The TextView wraps and the slider track resizes on the same frame. A zero
allocation omits the slider and expires its receipts. With requests enabled,
an interrupted drag emits `CUI_BRIDGE_SLIDER_CANCEL` with
`CUI_BRIDGE_SLIDER_REASON_OMITTED` on the next visible submission. The owner
value stays intact.

## Share height in a retained Column

A vertical SliderModel with fixed length reserves that height beside a filling
TextView. A horizontal SliderModel reserves its cross-axis height, which follows
the shared size or configured `rem`.

For an adjustable vertical fader, make it and the TextView direct children
of a definite Column. Configure the fader for parent layout and set the
TextView height to `-1`.

```c
config.orientation = CUI_BRIDGE_SLIDER_VERTICAL;
config.layout = CUI_BRIDGE_SLIDER_PARENT;
cui_bridge_slider_model_configure_v1(app, fader, sizeof config, &config,
                                     sizeof value, &value);
cui_bridge_set_visual_size(app, notes, -1, -1);
```

The Column divides its remaining height equally between the growers after
fixed content, padding and gaps. A zero-height allocation omits the fader
and expires its receipts. Restoring space reports `CUI_BRIDGE_SLIDER_CANCEL`
with `CUI_BRIDGE_SLIDER_REASON_OMITTED` for an interrupted drag.

### Fit a fader above a growing editor

Place the parent-sized fader before an auto-growing Textarea in a definite
Column. The fader can fill the remainder alone or share it with a filling
TextView. Configure the editor and the fixed footer as siblings in that Column.

```c
const cui_bridge_textarea_layout_v1 reply_layout = {
    .struct_size = sizeof reply_layout,
    .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
    .width = -1,
    .min_rows = 1,
    .max_rows = 6,
    .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
};
cui_bridge_set_gap(app, column, 8);
cui_bridge_textarea_configure_layout_v1(app, reply, &reply_layout);
cui_bridge_set_visual_size(app, footer, -1, 32);
```

The track, fill and thumbs use the height left after the edit in the current
frame. Pointer input uses the preceding painted track. If the new allocation
falls below one logical pixel, the fader and its input targets are omitted and
that frame's fader proposals are withheld. Consumed input stays with its
original reducer. Earlier queued proposals remain readable with expired
receipts. Deleting lines can restore the fader in the
same edit frame with the same owner value and editor focus.

## Poll, decide and accept

After a successful step (or from the existing native `after_frame` callback),
poll `cui_bridge_poll_slider_request_v1`. Each result owns every byte, including
64-bit identity, frame/index, raw input evidence and a full Single/Range pair.
No pointer is borrowed from the application. Records remain readable after the
next frame or destroy. Polling does not accept a value or invoke foreign code.

Request `current` is the immutable entry owner snapshot. Repeated original-order
keys evolve `requested` intent, even if an earlier proposal was rejected. The
owner explicitly accepts a complete valid pair using
`cui_bridge_accept_slider_request_v1`; it may instead supply another valid pair.
Only actual issued receipts in the latest admitted painted state-frame are
accepted, in increasing sequence order. This schedules a future repaint: it does
not repaint the already completed frame or enqueue CHANGE. Reject by doing
nothing. There is no rollback/replay of input or already accepted work.

Ordinary subsequent submission, omission, removal/reuse, configuration/source
replacement or invalid Core geometry expires authority. A live expired queued
record remains readable; polling prunes removed origins. Invalid size preserves
queue/output; EMPTY and failures preserve output. Clearing an error does not
restore an invalid semantic snapshot. Geometry-only recovery does not renew
model state-frame authority.

All app access is serialized on the owner OS thread, which stays alive through
destroy. Successful enable captures the TLS owner; later normal/typed ready
operations reject another thread. No migration/concurrent destruction is
supported. Do not nest step/run during native after-frame dispatch. Future
foreign callbacks must copy records before calling users, hold no mutable runtime
borrow, catch exceptions before returning through C, and preserve existing legacy
dispatch timing. This slice adds no foreign callback.

App handles and copied receipts stay within the matching loaded bridge image or
WASM module instance. Epoch uniqueness is scoped to that image/instance, including
all of its apps; independently loaded duplicate libraries/modules have separate
counters. Cross-image receipt mixing is unsupported. These checks validate
ordinary ownership and issued authority; they are not a security boundary against
malicious in-process callers.

`get_presentation` copies actual completed render status, absolute accumulated
Core time and passive deadline. Hosts coalesce
`host_now + max(0, next_wake_seconds - core_time)` with their own deadlines.
Part bounds report actual completed geometry, not ID-derived presence; absent
parts return EMPTY unchanged. Thumb bounds describe the outer rem-sized
interaction/layout box, not the inner `rem-2` surface or outward rings. Disabled
thumb paint is omitted, while disabled track/fill bounds remain available.
These observations describe composition and scheduling. Retained C can set a
copied palette and override individual part fills in Draw V2 frames. These
setters leave issued receipts and event ordering intact.
[Palette guide](SLIDER_PALETTE.md#use-a-palette-on-a-retained-slider) ·
[Part fills](BRIDGE_DRAW_V2.md#style-retained-sliders) ·
[Part shadows](BRIDGE_PART_SHADOWS.md#slidermodel-track-fill-and-thumb-faces)

## Set the pointer cursor

Call the shared retained control setter after creating the SliderModel.
It applies to the track's hit area and any visible thumb, including while
the track or a thumb holds pointer capture. This applies to both orientations
and both Single and Range. Use the same setter for the legacy scalar Slider.

```c
cui_bridge_status set_interval_cursor(cui_bridge_app *app, cui_bridge_node slider) {
    return cui_bridge_set_control_cursor_v1(app, slider, CUI_BRIDGE_CURSOR_GRAB_V1);
}
```

Use `CUI_BRIDGE_CURSOR_INHERIT_V1` to restore the ordinary cursor. The override
changes pointer presentation independently of queued requests and value
acceptance. When loading an older shared provider, check the setter's return
status. [Runnable C example](../bindings/bridge/examples/slider_model.c)

## Target policy

Native C11 TLS/atomic-flag targets are supported. Default WASM and threaded/shared
WASM report versions0 and reject new operations with BACKEND_UNAVAILABLE. An
explicit trusted **unshared final module** build may opt in, following the exact
[reviewed build and final-memory verification policy](design/BRIDGE_SLIDER_MODEL_V1.md).
Compile the actual bridge TU with `-DCUI_BRIDGE_SLIDER_WASM_UNSHARED=1`, without
atomics or reentrant/thread flags. Do not distribute an opted-in archive as if
unrelated final consumers were already verified.
Every final module must pass its normal engine validation and
`python scripts/verify_slider_unshared_wasm.py FINAL.wasm` after linking and any
transformation. The script inspects memory descriptors; it is not a complete WASM
validator or automatic CMake capability negotiation. No shared-Worker TLS claim.
The final host must independently check that its actual `Memory.buffer` is not a
`SharedArrayBuffer`; repeat verification after relinking, embedding or transforming.

Actual C tests compose nested Row/Column Single/Range UIs in both orientations,
deliver pointer/keyboard events, and explicitly accept copied requests. The
internal test additionally exercises the actual Core typed SET channel; that is
not a public bridge SET-injection API or physical AT proof.

## Complete portable example

Copy [the complete C program](../bindings/bridge/examples/slider_model.c). It
composes a label and real Range UI, delivers a pointer focus and keyboard input,
prints current/requested complete pairs, and either accepts UPDATE explicitly or
rejects all proposals. It needs no desktop window, renderer or font.

With the [C11, CMake and Ninja prerequisites](DEPENDENCIES.md), from the checkout:

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_NATIVE=OFF -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_slider_model_example
./build/bridge_slider_model_example
./build/bridge_slider_model_example --reject
```

These direct executions are windowless. Other native automated checks use
`python scripts/test_local.py --build-dir build`; never substitute the desktop
display. The example demonstrates this C ABI, not an already implemented foreign
builder or native accessibility adapter.

### Binding domain validation

Python, JS/TS and Go validate the C domain contract before storing a builder
configuration: endpoints and step must be finite, the span `maximum - minimum`
must remain finite, and step must be nonnegative. Linear domains allow equal
endpoints. Logarithmic domains require `0 < minimum < maximum`. Rejected pending
configuration changes leave the prior configuration unchanged; valid domains
retain their existing behavior. Rust controlled authoring remains pending.

### Remaining copied-wire checks

The matching C producer emits canonical owned records, but malformed-provider
rejection is not yet uniform across bindings. Python still lacks some absent
input, repeat, coordinate and source-evidence checks; Go and JS/TS still lack the
inactive numeric-value check. See the [conformance audit](design/SLIDER_BINDING_WIRE_CONFORMANCE.md).
These remain explicit follow-up work; existing UI tests do not prove complete
wire conformance or native accessibility delivery.
