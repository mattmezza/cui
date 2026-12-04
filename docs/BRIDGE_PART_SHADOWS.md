# Typed semantic part shadows

The target V1 API styles individual component surfaces. Use matching headers
and runtime libraries and query the mounted node to check its supported roles.
The legacy `box_shadows` API keeps its existing allowlist. See the
[review checkpoint](design/BRIDGE_PART_SHADOW_AUTHORING.md) for the initial contract.

| Direct bridge node | ROOT | MAIN alias | Additional roles |
| --- | --- | --- | --- |
| Row, Column, Label, Button, Badge, Input | Existing root | ROOT | None |
| Textarea and ordinary NumberInput | Full field frame, conditional | ROOT | None |
| InputGroup | Shared field and action frame, conditional | ROOT | None |
| Item immediately owned by InputGroup | Its action Button, conditional | ROOT | None |
| Alert, GroupBox | Painted frame | ROOT | None |
| Bubble | Visible bubble surface | ROOT | None |
| Toggle, including keyed DataTable cells | Control face | ROOT | None |
| Linear Progress | Unsupported | TRACK | TRACK, FILL (conditional) |
| Checkbox, individual Radio | Whole label row | INDICATOR | INDICATOR |
| Switch | Whole label row | TRACK | TRACK, THUMB |
| Slider | Framed label/control | TRACK | TRACK |
| SliderModel (retained C) | Outer control | TRACK | TRACK, FILL, START_THUMB, END_THUMB (alias of THUMB) |
| RadioGroup | Group container | Unsupported | None |
| ITEM immediately owned by RadioGroup | Item label row | INDICATOR | INDICATOR |
| Notification | Unsupported | CARD | CARD, conditional |
| Select, Combobox and Menu | Trigger or text-entry frame | ROOT | POPUP, conditional |
| DropdownButton | Outer split box | ROOT | Main POPUP, conditional |
| Keyed DataTable Select | Fitted or composed trigger | ROOT | POPUP, conditional |
| Keyed DataTable Combobox | Composed query field | ROOT | POPUP, conditional |
| Settings Select | Field trigger | ROOT | Checked menu POPUP, conditional |
| DatePicker and DateTimePicker | Calendar trigger | ROOT | POPUP, conditional |
| ColorPicker | Palette trigger, conditional | ROOT | POPUP, conditional |
| Command | Palette frame | ROOT | SEARCH, conditional |
| Command action Item | Submitted result row, conditional | ROOT | None |
| Popover | Unsupported | Unsupported | POPUP, conditional |
| Composed Dialog and AlertDialog | Unsupported | Unsupported | POPUP, conditional |

Row and Column ancestry works for the listed nodes. Notification, Popover
and Sheet also support Root View ancestry. RadioGroup Item targets use their
immediate group and Row or Column ancestors above it. Composed choice paths
are listed below. Query a node's capabilities to check which renderer owns it.

ROOT never silently selects an indicator. MAIN aliases exactly one physical slot;
setting/resetting either spelling changes that same slot. ROOT and each other
physical role are independent. Each list copies at most eight mixed DROP/INSET
layers and explicit TL/TR/BL/BR radii. Numeric colors are0xRRGGBBAA. Reuse
[typed values and canonical CSS/preset factories](BRIDGE_SHADOWS.md); sigma and
CSS blur radius retain their distinct meanings. No radii are inferred from theme
or control state.

Empty lists and preset NONE explicitly suppress both shadow kinds; reset removes
an override and restores defaults. Explicit empty indicator styles still opt into
the named C painter. Reset returns standalone Checkbox/Radio to the legacy
anonymous indicator route even when a ROOT override remains.
A successful assignment or removal requests repaint so an idle host can present
the new appearance without a separate input event.

## RadioGroup identity boundary

When any ITEM indicator has an authored override, including empty, the group uses
one `cui_radio_group_with_parts` call and names **every** current peer indicator.
Only authored targets receive overrides. Unstyled peer paint identities and
explicit-ID registration/capacity costs change in that opted-in group, while their
normal layer defaults remain intact. ROOT-only styles do not activate naming.
The last indicator reset or removal returns the group to its legacy anonymous
route. Reorder associates styles/derived IDs with stable retained item identity,
not array position. No partial-naming C API or per-item interactive Radio reducer
is introduced.

## Alert, Bubble and GroupBox frames

Query ROOT or MAIN on the retained handle before setting its shadow. Both
aliases address the Alert panel, the GroupBox frame or the visible Bubble
surface. A Bubble can occupy a wide alignment row, while its shadow follows
the smaller surface around the message. These are independent of any parent
card shadow and follow the enclosing clip. A GroupBox and its nested Alert
can each have a separate shadow in the same Notification Body. Omitting the
frame keeps its copied style for the next submission. Reset with either alias.

The runnable C Reports example applies a CSS-style drop shadow to the Checks
GroupBox in its Review details panel. [C example](../bindings/bridge/examples/notification_composition.c)

The Python, JavaScript, TypeScript and Go fluent setters keep their existing
component lists. Rust's generic target methods forward the role to the
capability of the installed C bridge.

## Command frame and result rows

Set ROOT or MAIN on the Command frame or an individual action Item. The two
handles control separate shadows. An Item retains its shadow while filtering
or scrolling omits the row. When the row is submitted, its shadow follows
the list's clip. Set SEARCH on the Command handle for the painted search
bar. The capability is conditional and authored layers survive quick-action
mode with a hidden bar. Reset SEARCH independently of the frame or any Item.
Group headings and separators have no retained shadow target. These roles also
work in composed surfaces.
[Command guide](COMMAND.md#style-the-frame-and-results)

## SliderModel track, fill and thumb faces

Retained C can style each part of a SliderModel with independent copied layers.
MAIN and TRACK address the same track. END_THUMB and THUMB address the same
painted face. A Single slider uses that face. A Range slider also offers
START_THUMB. The thumb shadow caster matches the painted face inside the
larger interaction box. Each thumb query reports CONDITIONAL_SUBMISSION.
The thumb paints only when enabled and its face has positive size. Track
and fill remain submitted when disabled, and the fill can have zero span.

Use the shared shadow query and setter with these roles. THUMB is a
compatibility probe for the end face because older shared providers already
recognize the role. Providers that predate the new role constants may reject
FILL, START_THUMB or END_THUMB. Use matching headers and runtime for those
roles. A shadow update never invalidates a queued value receipt. The same
shadow record works with legacy painting and Draw V2 gradient fills. The
language builders omit these SliderModel targets.
[Runnable C example](../bindings/bridge/examples/slider_model.c)

## Toggle faces and linear Progress

Toggle exposes ROOT and MAIN for the same control box as its normal background.
A Toggle mounted at a keyed DataTable cell keeps its shadow with the key after
the row moves or becomes visible again. Cell and viewport clipping still apply.
The setter keeps checked state, focus and activation unchanged.

Use MAIN or TRACK for the linear Progress track and FILL for its independently
shadowed progress segment. The track is the outer surface. The fill casts within
the track clip and follows the displayed segment as its size and position animate.
At zero displayed width the fill is omitted and its copied shadow is kept for
the next non-empty segment. The circle has its own raster painter.
[Progress guide](PROGRESS.md#style-a-retained-progress-shadow)

## Choice controls and their popup panels

Set ROOT to shadow the control box and POPUP to shadow the open panel of
a Select, Combobox, Menu or DropdownButton. MAIN aliases ROOT.
DropdownButton ROOT uses the box around the split control, while POPUP uses
the main menu. Individual split halves and submenu panels remain separate
paint owners.

The same calls work in Rows, Columns, Root View, Scrollable, Focus Trap,
Collapsible and GroupBox, and in the content of Dialog, AlertDialog, Popover,
HoverCard and Sheet. Item panels in Tabs, Accordion, Form, Toolbar, Dock,
Resizable and VirtualList also forward ordinary choice controls. A keyed
DataTable Select and a Settings-owned Select use their field handles for
both parts. The same API applies to Select and Combobox alongside sibling
controls in a keyed DataTable cell.

This function sets the popup style before the panel opens. The capability
query also works with an older C bridge that implements the target API.

```c
#include "cui/cui_bridge.h"

cui_bridge_status shadow_choice_panel(cui_bridge_app *app, cui_bridge_node choice) {
    const cui_bridge_shadow_target_v1 panel = {sizeof panel, 1, CUI_BRIDGE_SHADOW_POPUP, 0};
    cui_bridge_shadow_target_info_v1 capability;
    cui_bridge_status status = cui_bridge_shadow_target_query_v1(
        app, choice, sizeof panel, &panel, sizeof capability, &capability);
    if (status != CUI_BRIDGE_OK || !(capability.flags & CUI_BRIDGE_SHADOW_SUPPORTED))
        return status;
    const cui_bridge_box_shadows_v1 style = {
        .struct_size = sizeof style,
        .schema_version = 1,
        .count = 1,
        .top_left = 6,
        .top_right = 6,
        .bottom_left = 6,
        .bottom_right = 6,
        .layers = {{.offset_y = 6, .sigma = 8, .spread = -2, .rgba = 0x00000060}},
    };
    return cui_bridge_set_target_box_shadows_v1(app, choice, sizeof panel, &panel,
                                                  sizeof style, &style);
}
```

The shadow caster radius is independent of the control or panel corner
style. Shadows apply to boxes submitted in the current frame. Authored
values survive hiding a panel, switching tabs, filtering a Settings field,
or scrolling a virtual row out of view. Reset either role with
`cui_bridge_reset_target_box_shadows_v1`. Opening, focus return and choice
notifications follow the usual control contract.

Run the [C preferences example](SETTINGS.md#add-a-dropdown-to-retained-settings)
or the [C inbox](BRIDGE_COMPONENTS.md#choose-a-value-in-a-keyed-datatable-cell)
to see the options panel styling. Headless checks cover the dialog and its
scrolling body, Tabs, Settings navigation and virtualization, and the keyed
Select. Language-builder authoring and renderer-specific visual acceptance
remain open for these targets.

## Calendar and color picker shadows

Use ROOT or MAIN for the trigger and POPUP for the panel on a retained
DatePicker, DateTimePicker or ColorPicker. The same calls work in Table and
keyed DataTable cells that mount live pickers. The DatePicker trigger can
share a row with Clear or a numeric DateEntry. Those controls have their
own paint boxes. POPUP follows the outer panel and keeps the same caster
when its contents need to scroll.

The ColorPicker reports both targets as conditional. You can assign or reset
them before enabling the palette. Switching an ordinary node to inline HSV
hides both shadows and keeps the copied lists. Enabling the palette again
reuses the styles on the same retained handle.

Use the [popup style function above](#choice-controls-and-their-popup-panels) with a picker
handle, or run the [appointment example](DATE_TIME_PICKER.md#schedule-an-appointment-in-retained-c).
Python, JS/TS and Go keep their existing fluent component lists. The Rust
generic target setter forwards ROOT and MAIN for DatePicker. Its typed role
list omits POPUP. Palette configuration and DateTime authoring remain C-only.

## Editing frames and inline actions

Textarea, ordinary NumberInput and InputGroup use the same copied ROOT target.
`MAIN` aliases it. On NumberInput the shadow follows the outer frame that
includes the step Buttons. On InputGroup it follows the shared frame. Each
InputGroup Item has a separate ROOT on its action Button. Its shadow clips
to the group, so an inset is useful for giving an inline action emphasis.

```c
const cui_bridge_shadow_target_v1 target = {sizeof target, 1, CUI_BRIDGE_SHADOW_ROOT, 0};
cui_bridge_box_shadows_v1 shadow;
cui_bridge_status status = cui_bridge_shadow_preset_v1(
    CUI_SHADOW_SM, 4, 4, 4, 4, sizeof shadow, &shadow);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_target_box_shadows_v1(
        app, draft_title, sizeof target, &target, sizeof shadow, &shadow);
```

Query each mounted node before using a provider of uncertain revision.
Layers stay authored while a responsive pane or Notification omits the
control, then follow its current bounds when it returns. Settings-owned
NumberInput fields use a separate presenter whose frame stays outside
this target API.
[Runnable Projects workspace](../bindings/bridge/examples/responsive_workspace.c)

## Popover panel

Retained C accepts POPUP for the painted panel. The panel portal
can be absent while the retained node is closed or its anchor is hidden.
Query reports the conditional capability in either case. MAIN retains its
previous unsupported response for older callers. The shadow
descriptor is copied and applied when the panel is submitted. Its radii
describe the shadow caster. Set panel corners through the panel style
record. An empty list clears the appearance's default shadows. Reset
restores those defaults. Neither the trigger nor the arrow casts a
shadow from this target. Older providers may reject POPUP. See the
[styled account panel](POPOVER_ANCHORS.md#style-the-retained-panel-in-c).

## Dialog and AlertDialog panels

A Dialog or AlertDialog configured for composed layout supports the same
POPUP role on its painted modal panel across its retained mount paths.
The query uses configuration and remains supported while closed. The
backdrop is independent of this target. Shadow radii describe the caster.
Separate panel corners and slot appearance belong to
`cui_bridge_dialog_set_style_v1`. Assigned layers survive close and reopen.
An empty list suppresses panel shadows. Reset restores the current default
of zero layers. Clearing the composition discards the authored layers.
Older providers and implicit modals report the role unsupported.
[Retained modal styling](DIALOG_COMPOSITION.md#style-the-panel-and-slots-in-retained-c)

## Notification card

In the C bridge and all five language bindings, `MAIN` and `CARD` both
target the in-app Notification card.
The shared stack paints the card separately from the retained tree, so
Notification has no `ROOT` target. The card supports the same copied layers
with an empty value suppressing its default. Reset restores the default
shadow. Layers remain authored across dismissal and reopening and follow
the card's transition opacity and stack visibility. The query reports
`CONDITIONAL_SUBMISSION` for either spelling. It works before the first open
and while the card is closed. Use `MAIN` for compatibility probes because an
older provider predating `CARD` can still decode `MAIN`. On a provider with
part shadows and without card support, this query succeeds with support
and conditional flags clear. Older providers predating the target functions
follow the existing binding availability rules. [Reports examples](NOTIFICATION_COMPOSITION.md#style-the-card-shadow-in-the-language-builders)

Read the conditional flag via `conditional_submission` in Python,
`conditionalSubmission` in JavaScript and TypeScript, `ConditionalSubmission()`
in Go, or `conditional_submission()` in Rust. JavaScript exposes the new
property directly while preserving the existing enumerable keys. Update
exhaustive Rust matches on `ShadowPart` with `Card` and exhaustive
TypeScript checks with `ShadowPart.CARD`.

## C bridge record

With a live bridge node handle in the documented topology, query capability
before requesting an indicator override. Values are copied; keep ordinary status
handling and check the later frame result independently:

```c
cui_bridge_shadow_target_v1 target = {sizeof(target), 1,
    CUI_BRIDGE_SHADOW_INDICATOR, 0};
cui_bridge_shadow_target_info_v1 info;
cui_bridge_status status = cui_bridge_shadow_target_query_v1(
    app, node, sizeof(target), &target, sizeof(info), &info);
if (status == CUI_BRIDGE_OK && (info.flags & CUI_BRIDGE_SHADOW_SUPPORTED)) {
    cui_bridge_box_shadows_v1 style;
    status = cui_bridge_shadow_preset_v1(4 /* MD */, 3, 3, 3, 3,
        sizeof(style), &style);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_target_box_shadows_v1(app, node,
            sizeof(target), &target, sizeof(style), &style);
}
```

A successful query with flags0 is declared unsupported, not a temporarily
missing indicator. Reset uses `cui_bridge_reset_target_box_shadows_v1` with the
same descriptor. Style count0 is explicit suppression rather than reset.

## Python

```python
from cui_bridge import (App, BoxShadow, ShadowPart, ShadowPreset,
                        checkbox, column, radio_group, item)
check = checkbox('check', 'Check').part_shadows(
    ShadowPart.MAIN, [BoxShadow.css(0, 1, 8, rgba=0x00000060)])
choice = item('a', 'Choice').part_shadows(ShadowPart.INDICATOR, [])
with App() as app:
    app.mount(column().children(check, radio_group('g').children(choice)))
    info = check.shadow_target(ShadowPart.MAIN)  # capability, before first paint
    assert info.supported and info.canonical_part == ShadowPart.INDICATOR
    app.step()
    check.part_shadow_preset(ShadowPart.ROOT, ShadowPreset.SM)
    check.reset_part_shadows(ShadowPart.MAIN)
    app.step()
```

Python immutable CSS/preset requests normalize through the owning App's selected
library during mount/update, preserving the existing provider/revision contract.
An unmounted generic ITEM can store a request, but a wrong owner fails mounting
with the existing rollback rules. Query requires a mounted node; no implicit App
or globally loaded library is created.

## JavaScript and TypeScript

```javascript
const {App, ShadowPart: P, BoxShadow, checkbox, slider, column,
       radio_group, radio_item} = require('@cui/native');
const check = checkbox('check', 'Check').part_shadows(P.INDICATOR, [new BoxShadow(0,1,2)]);
const choice = radio_item('a', 'Choice').part_shadows(P.MAIN, []);
const app = new App();
try {
  app.mount(column().children(check, slider('value'), radio_group('g').children(choice)));
  if (check.shadow_target(P.INDICATOR).supported) app.step();
  check.part_shadows(P.INDICATOR, []).reset_part_shadows(P.MAIN); app.step();
} finally { app.dispose(); }
```

TypeScript constructor results restrict roles, so Slider THUMB and RadioGroup
MAIN fail type checking. `radio_item` is an ITEM authoring convenience requiring
RadioGroup ownership at mount; generic `item` makes no typed indicator promise.
Runtime ownership validation still applies. JS retains its existing failed-mount
App disposal behavior.

## Go

```go
layer, err := app.ShadowCSS(0, 1, 8, 0, 0x00000060, cui.ShadowDrop)
if err != nil { return err }
check := cui.Checkbox("check").Text("Check").PartShadows(cui.ShadowMain,
    cui.ShadowStyle{Layers: []cui.BoxShadow{layer}})
if err := app.Mount(cui.Column("root").Children(check)); err != nil { return err }
info, err := check.ShadowTarget(cui.ShadowIndicator)
if err != nil { return err }
if !info.Supported() { return fmt.Errorf("unsupported target") }
check.PartShadowPreset(cui.ShadowRoot, cui.ShadowSM, cui.CornerRadii{}).
    ResetPartShadows(cui.ShadowMain)
if err := check.Err(); err != nil { return err }
return app.Step(.016)
```

Go copies the supplied slice. CSS/preset factories use the owning App;
`PartShadowPreset` requires a mounted node. For an unmounted value use
`app.ShadowPreset`, then `PartShadows`. New symbols remain optional for default
older-library loads; feature use fails explicitly. Go methods retain fluent
sticky-error and existing owner-thread rules.

## Rust

```rust
let style = ShadowStyle::new(&[BoxShadow::css(0.,1.,8.,0.,0x00000060,
    ShadowKind::Drop)?], CornerRadii::default())?;
app.part_box_shadows(check, ShadowPart::Main, &style)?;
assert!(app.shadow_target(check, ShadowPart::Indicator)?.supported());
app.part_shadow_preset(check, ShadowPart::Root, ShadowPreset::SM,
    CornerRadii::default())?;
app.reset_part_box_shadows(check, ShadowPart::Indicator)?;
app.step(0.016)?;
```

Rust typed enums/owned styles and fluent Builder methods use the same wire call;
app identity, stale handle and Result errors retain their current rules.

## Capability, errors and lifetime

The exact C authority is `include/cui/cui_bridge.h`: target/info records are16
bytes with four uint32 fields; layers/styles remain24/224 bytes. Query reports
SUPPORTED and NAMED_INDICATOR flags and a canonical role. Unsupported known roles
return supported=false; malformed descriptors or stale handles are errors.
Query neither allocates nor reports current paint presence. CARD, POPUP,
SEARCH, Command action Items, editing frames and SliderModel thumb faces
are conditional.

Unvisited owners and measurement/layout-only work retain values without applying
styles or reporting missing paint. Inert ancestry still paints. A mandatory part
missing during actual owner submission, identity collision or renderer/layout
capacity failure remains a frame failure. It is not silently treated as normal
omission. Such late failure may follow Base input reduction/owner callbacks and
does not roll back accepted interaction state. No old bounds or semantic lookup
is used to decide admission.

Each setter validates and acquires storage before committing its one target;
invalid or out-of-memory replacement preserves old C/local state. Separate calls
are separate transactions. Node/subtree removal frees storage; slot reuse begins
with no part overrides. A nullable extension adds8 idle bytes/node on the measured
Linux x86-64 ABI: total73,136 versus73,128 previously. Active payloads are232
bytes for one indicator/track, 456 for Switch's two parts and 904 for
SliderModel's four parts, excluding allocator metadata. ROOT reuses the
existing 224-byte inline field. Aliases use no extra slot.

The matching typed modules are `bindings/python/cui_bridge/shadows.py`,
`bindings/node/shadows.cjs`, `bindings/go/cui/part_shadows.go` and
`bindings/rust/src/part_shadows.rs` plus the shared style modules. Match source,
facade and runtime revisions; installed-skill resources do not upgrade an older
app. Existing Core clipping, opacity and renderer budgets remain in
[ELEMENT_SHADOWS.md](ELEMENT_SHADOWS.md). Browser/GPU, other compound parts and
remaining78-family coverage are separate pending work.


## Validation boundaries

The focused C fixture checks actual software part-only paint/reset, unchanged
root geometry/semantic counts and queued activation, all64 group peer identities,
ROOT-only legacy anonymity, last reset/removal, unsupported topology with old
six-root behavior preserved, no-allocation query, failed initial allocation,
invalid replacement, reuse/destruction, inert/measurement/layout-only/omission and
unexpected mandatory-part failure/recovery. It compares fontless box paint only;
text/glyph rendering, browser and GPU proof are not added here.

Python, JS, Go and Rust runtime regressions cover owned values, aliases,
capability/geometry, callbacks and lifetime/rollback. Python optional-symbol
proxies and actual older Go/Rust libraries exercise feature failure without
breaking default loads. Strict TypeScript checks cover role restrictions.
Reproduce with the same focused build and private display wrapper:

```sh
nice -n 19 taskset -c 0 cmake --build "$BUILD" --parallel 1 --target test_bridge_part_shadows cui_bridge
nice -n 19 taskset -c 0 python scripts/test_local.py --build-dir "$BUILD" -R '^bridge_(part_shadows|python_part_shadows)$' -j1
nice -n 19 taskset -c 0 python scripts/test_shadow_runtimes.py --build-dir "$BUILD" --parts --old-library "$OLD_BRIDGE"
```

The helper reuses the existing shared bridge and build directory, compiles only
the N-API adapter and required Go/Rust facade tests, uses Go `cui_dynamic`, and
runs offline/single-job via private-Xvfb CTest entries. Static source-package
closure and other platforms remain CI checks rather than extra local CUI builds.
The retained C Notification fixture checks real card command identity and paint
order, custom fade, both defaults and their suppression, hidden cards, resize,
alias/reset and copied ownership. [Notification fixture](../tests/unit/test_bridge_notification_action.c)
The binding fixtures check mounted and closed capability, shared aliases,
default fallback on an older bridge with part targets, and unchanged
geometry. The TypeScript check covers role restrictions, and the
compiled Reports example runs through Node. Go and Rust also run their
fixtures and Reports examples against the bundled bridge.
