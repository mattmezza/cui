# Popover source anchors

Semantics are audited against GPUI reference commit
`87d10ae5e1299d1be18670a37570c5402f952e34`, especially component Popover,
base Popup live anchor positioning and Positioner corner clamping.

`cui_popover_begin` is an additive C API for source-style Popover positioning and
arrows. Existing `cui_surface_begin` retains its legacy side placement, 6px gap,
opposite-side overflow selection and size reduction. Existing public state and
options structs have unchanged ABI. Recompile/link against the new library to
use the added symbols. Retained builders expose a subset through their own
options. See [Retained account menu](#retained-account-menu).

```c
cui_surface_options options = {
    .viewport = {0, 0, 640, 480},
    .anchor = {120, 80, 100, 32}, /* current-frame trigger rectangle */
    .width = 240,
    .height = 160,
    .margin = 4,
    .hide_close = true,
    .popover_appearance = CUI_POPOVER_APPEARANCE_SOURCE,
};
cui_popover_position position = {
    .mode = CUI_POPOVER_POSITION_ANCHOR,
    .anchor = CUI_POPOVER_TOP_LEFT,
    .reference_rem = 16,
    .arrow = true,
};
if (cui_popover_begin(ui, theme, state, cui_string("Details"),
                      (cui_str){0}, options, position)) {
    cui_text(ui, cui_string("Popover content"), theme->font_size, theme->text);
    cui_surface_end(ui);
}
```

Read `include/cui/cui_surface.h` for the complete contract. Initialize state with
`CUI_SURFACE_POPOVER` and open it with `cui_surface_open` as for existing surfaces.
Always balance a successful begin with `cui_surface_end`; a false begin has no
caller-owned boxes to close. Supply updated trigger bounds each submitted frame.

Anchor names identify the popup's own anchor: TopLeft/Center/Right open below the
trigger, BottomLeft/Center/Right open above it. LeftCenter opens to its right;
RightCenter opens to its left. Alignment follows the named trigger edge/corner.
Anchor mode clamps without flipping or shrinking the chosen dimensions. Width/
height <=0 select 420/260; invalid active geometry is rejected before overlay state
updates. `cui_popover_surface_geometry` exposes these defaults and placement as a
pure helper with unchanged output on failure.

`reference_rem` is a logical size from app/host root sizing configuration. Zero
selects 16. Never infer it from a theme font. Default offset is reference_rem/4;
arrow depth is reference_rem*3/8 and is added to surface distance. With
`custom_offset=true`, signed offset including 0 replaces the default gap. Finite
negative gaps may overlap the trigger. Clamping may alter the apparent gap. Source
logical placement retains fractional coordinates; host pixel snapping is separate.

Arrow base inset uses the theme radius, even if the surface radius is refined.
Fill follows the effective refined background. Appearance NONE without explicit
background refinement uses theme popover for the arrow. The 1px outline uses theme
text at alpha 26/255 and is absent for NONE. Arrow triangle and ring seam patch
paint after panel contents at its layer, inherit panel opacity and clip to both
the supplied viewport and host viewport. Decoration does not enlarge the panel
hit/dismiss bounds, create semantics or receive focus. It remains visible with
an inert ancestor and while another modal owns input. A separate inert paint
portal uses local prepaint so visual painting does not require input eligibility.

Geometry and vertices are copied into context-owned frame storage; do not retain
draw-list pointers across the next begin-frame. Arrow payload/paint-command
capacity failure balances internal boxes and
suppresses the final draw list. Ordinary layout-node capacity follows Core
semantics: failure remains balanced but ordinary paint may be partial. Retry on
a later adequately sized frame.

The portable outline uses a bounded 2px miter and triangle meshes. GPUI's external
PathBuilder tessellation/raster AA is not reproduced exactly. Source fill, anchor,
tip and seam equations do not establish exact pixel parity. Software, SDL_GPU and
Sokol support Core mesh commands. SDL3 now supports bounded analytic meshes
through prepared CPU coverage textures; see `design/SDL3_MESH.md` for its limits.
The browser Canvas adapter has exact headless mesh-mask and opacity evidence at
DPR 1 and 2. The gallery additionally tests all eight anchors, signed offsets,
clamping, opacity, inert paint and modal ordering with desktop and touch input.
Physical GPU hardware checks remain separate from Xvfb/software validation.
Popover transitions remain separate work.

## Keyboard focus and the trigger

On trigger activation, explicitly move focus to an enabled, focusable child
inside a successful begin. Choose a stable ID and submit the child in the same
frame. Move focus only on the opening action so later frames respect the user's
navigation. Nonmodal Popovers keep ordinary Tab order. Subject to the decision
policy, Escape cancels the focused surface and restores its enabled trigger.
To let another control keep focus and receive its click when it dismisses a
nonmodal Popover, choose `CUI_POPOVER_OUTSIDE_FOCUS_KEEP_POINTER`.

```c
/* card is initialized with CUI_SURFACE_POPOVER and retained between frames. */
bool opening = cui_button(ui, trigger, theme, cui_string("Open account"), false);
if (opening)
    cui_surface_open(ui, card, trigger);

bool admitted = cui_popover_begin_with_outside_focus(
    ui, theme, card, cui_string("Account"), (cui_str){0}, options, position,
    CUI_POPOVER_OUTSIDE_FOCUS_KEEP_POINTER);
if (admitted) {
    if (opening)
        cui_focus(ui, profile);
    if (cui_button(ui, profile, theme, cui_string("View profile"), false))
        cui_surface_close(ui, card, CUI_SURFACE_ACCEPTED);
    cui_surface_end(ui);
}
cui_popover_link_trigger(ui, card, trigger, admitted);
```

The Base equivalent is `cui_base_surface_begin_with_outside_focus`. The policy
applies to accepted outside primary presses only. The close callback sees the
focus Core chose before submission. Use `cui_popover_begin` or explicitly pass
`CUI_POPOVER_OUTSIDE_FOCUS_RESTORE_TRIGGER` for default trigger restoration.
See [Surfaces](SURFACES.md) for close ordering and the modal behavior.

`cui_popover_link_trigger` is optional. Call it after the trigger and the
optional panel, passing the current begin result. On frames that omit the
panel pass false. An admitted open panel exposes expanded and controls on
its actual trigger. Closing from a child or omitting the panel clears both
details in the same frame. Other semantic details are preserved. The helper
uses current submissions and leaves state, input and callbacks to the existing
surface and child APIs. It works with Base or Styled composition.

Button, Link and MenuItem triggers also publish the Dialog popup marker in
both states. The browser reads it as `aria-haspopup="dialog"` and
`aria-expanded`. Linux exposes HasPopup and Expandable, plus Expanded and
ControllerFor while mounted. Headless native tests open the panel and close
it through a child action using AT-SPI. Physical screen-reader acceptance
remains open. [Dialog trigger contract](ACCESSIBILITY.md#dialog-triggers)

## Right-click trigger

After submitting an enabled trigger in its scope, call
`cui_popover_take_secondary_press` with its stable ID. It uses the same routed
target as other CUI input, including the last layout's clipping and occlusion.
Matching secondary downs are consumed and coalesced into one true for the
frame. A true result reports input only. Choose how to change your model. For
example, open a closed card and request a decision-aware close of an open one
before submitting it:

```c
/* The caller submitted trigger earlier this frame. */
if (cui_popover_take_secondary_press(ui, trigger)) {
    if (card->overlay.open)
        cui_surface_request_close(ui, card, CUI_SURFACE_CLOSED);
    else
        cui_surface_open(ui, card, trigger);
}
```

Keep keyboard and accessibility activation when changing the mouse gesture.
The gallery uses the typed Button click observer to accept those activations
and ordinary touch taps. Its accessibility button submits a CUI accessibility
activation. An open card lets its enabled trigger consume touch down so the
subsequent accepted tap can toggle it. In right-click mode a primary mouse click can still
focus the trigger and dismiss an open card through the usual outside policy.
The card stays anchored to the trigger. Explicitly focus a child on opening
and link the trigger after panel submission as in the previous example.

Host context-menu policy is independent of event consumption. The Canvas
gallery uses its existing canvas context-menu policy. Custom hosts provide
their own pointer mapping, including any secondary pen input. Touch long
press is outside this contract.

## Control open state in C

Keep a boolean with the rest of the app model and submit it with
`cui_popover_begin_controlled_v1`. Initialize the surface with
`CUI_SURFACE_POPOVER` and give its trigger a stable ID. Both placement modes
work. The trigger remains an ordinary control with its own activation.

```c
#include <cui/cui_components.h>

typedef struct {
    bool open, saving;
} account_ui;

static bool request_dismiss(void *user, const cui_popover_dismiss_request_v1 *request) {
    account_ui *account = user;
    if (account->saving)
        return false;
    account->open = request->requested_open;
    return true;
}

void account_panel(cui_context *ui, const cui_theme *theme, cui_surface_state *panel,
                   cui_surface_options options, account_ui *account) {
    cui_id trigger = cui_id_from(ui, "account-trigger");
    if (cui_button(ui, trigger, theme, cui_string("Open account"), false))
        account->open = true;
    options.anchor = cui_bounds(ui, trigger);
    cui_popover_control_result_v1 frame = cui_popover_begin_controlled_v1(
        ui, theme, panel, cui_string("Account"), (cui_str){0}, options,
        (cui_popover_position){.mode = CUI_POPOVER_POSITION_ANCHOR},
        CUI_POPOVER_OUTSIDE_FOCUS_KEEP_POINTER,
        (cui_popover_control_v1){.trigger = trigger, .open = account->open,
                                 .on_dismiss = request_dismiss, .user = account});
    if (frame.submitted) {
        cui_label(ui, theme, cui_string("Account settings"));
        cui_surface_end(ui);
    }
    (void)cui_popover_link_trigger(ui, panel, trigger, frame.submitted);
}
```

Leave `options.decide` and `options.decision_user` empty. A missing handler or
a false return vetoes the request. An accepted request closes synchronously
and invokes the existing `options.on_close` after focus and result commit.
Persist acceptance in the model during the handler, as above, or check
`frame.accepted_close` after begin. Use one path per side effect.

Changing the supplied boolean directly opens or closes the panel silently.
If focus is still inside the panel when the owner closes it, the trigger
regains focus. Background focus stays where it is. Silent close discards any queued
dismissal and leaves an unread previous result alone. A fresh open resets the
previous result through the ordinary surface open path.

Escape, the close button, outside primary press and
`cui_surface_request_close` consult the policy. The pending programmatic
slot runs first; multiple vetoed requests can precede the first acceptance.
`request_count` counts handler calls, including vetoes. Without a handler the
count is zero. Inert submissions defer pending requests and suppress user
input. Omitting the call produces no requests. There is no event consumption
or platform default prevention implied by approval.

Read `event.flags` and `event.source` before using evidence. Input requests
carry frame/index and available raw pointer, keyboard or accessibility data.
Programmatic requests have no input identity. Close button proposals carry
no accepted activation snapshot. The policy and user pointer are borrowed for
this begin call, and the pointer-free request can be copied by value.
Callbacks can update the application model. Defer surface or context teardown
until they return. The existing completion handler retains its usual lifetime.

`valid` reports preflight and `open` snapshots the actual state after begin.
Balance composition only when `submitted` is true. A valid open panel can
still fail resource or overlay admission. The owner can close it without
allocating panel resources. The existing begin functions keep the legacy
state and decision contract. The C bridge offers a separate
[queued dismissal request](#guard-dismissal-in-retained-c).

## Browser gallery

The Popover story starts with its existing legacy account card. Select **Source
anchors (opt in)** to use anchor placement and a real centered CUI trigger.
In either mode, open the card and click or tap **Show previews** to dismiss it
while making a change in the control outside it.
Choose **Right-click, tap, or keyboard** in **Trigger** to try the secondary
press toggle. The displayed C11 example follows that selection.
Choose **Owner keeps open** under **Dismissal**, then tap **Show previews** to
change the checkbox while the card stays open. **View profile** sets the
owner's open value directly. **Owner allows** demonstrates an accepted
dismissal and updates the model in the callback. Both modes have copyable C.
All eight names identify the popup's own anchor. Controls map directly to
`mode`, `anchor`, `custom_offset`, signed scalar `offset`, `arrow` and
`reference_rem`. The latter is explicit application/host root sizing: zero means
16 logical pixels; the sample also offers 16, 24 and 32. It is never inferred
from the theme font. Inactive controls are disabled in legacy mode.

Edge clamp moves the actual trigger to the lower corner. The gallery schedules
one settling frame when the newly laid-out trigger differs from the bounds used
for composition, then returns to idle. It retains popup size and anchor direction.
Opacity and inert controls wrap the real stage. Open the card first to observe
paint persisting under an inert ancestor while child semantics/input disappear.
The modal demonstration uses a separate ordinary dialog at explicit layer 200,
above the card's default layer; it does not implement automatic overlay ordering.
Closing that dialog updates its control. Route changes close both surfaces and
reset the demonstration controls. The complete C11 snippet reflects the current
positioning and stage settings.

`tests/web/test_popover_anchor_gallery.py` drives actual mouse/CDP touch input,
checks all eight source equations against real CUI bounds and mesh vertices,
compiles the displayed snippets with strict C11 warnings, and reads actual Canvas
pixels for centered arrow joins, opacity, inert persistence and modal backdrop
ordering. Fractional clamped Canvas rectangle edges can still antialias the join
differently from mesh pixel-center coverage: a dark fill value 10 can read 9 at
an adjacent join pixel. Clamped geometry is checked separately. At a fractional
physical-pixel join, the test allows one RGB level and requires exact alpha.
The arrow interior, panel interior and integer joins still require exact pixels.
Browser keyboard opening, Escape, and mouse/touch outside
dismissal cover the focus paths above. Native focus and accessibility depend on
the host.

The browser gallery keeps the preview toolbar's scrollbar controls in place
through a captured gesture. A touch press can close an overflowing Popover
before release. Deferring the toolbar reflow preserves the canvas position
so the same tap can activate the control underneath. The mobile regression
renders the closed Popover between touch-down and touch-up.

## Retained account menu

A retained Popover accepts child controls. Anchor it to a live node, and open it
from that control's activation handler. The application chooses whether and
when to open the menu. An empty options record opts into anchored placement.
Python, JavaScript and TypeScript use `popover_options`. Go uses
`Node.PopoverOptions`. Rust uses `App::popover_options`. Older providers keep the
original `anchor`, `open` and close event. Check support before opting in.
A nested retained Popover closes silently when its enclosing surface closes,
including when dismissal requests are enabled. The parent restores focus.
After the parent reopens, call `cui_bridge_set_open` or use a fresh configured
trigger input to open the Popover again.

The configured retained Popover publishes the dialog relationship while it
is mounted with an eligible anchor. The application owns the opening action
when closed. Use the immediate link helper if that trigger needs to publish
its collapsed state every frame.

```python
from cui_bridge import App, button, column, popover

account = button("account").label("Account")
close = button("close").label("Close account menu")
menu = popover("account-menu").anchor(account).children(close)

with App() as app:
    if app.supports_popover_options():
        menu.popover_options(anchor=0, width=220, height=96, margin=8,
                             hide_close=True, focus_content=True)
    account.on_click(lambda event: menu.open())
    close.on_click(lambda event: menu.open(False))
    app.mount(column().children(account, menu))
    app.step()
```

Python and JS/TS use anchor numbers 0–7 in the order TopLeft, TopCenter,
TopRight, BottomLeft, BottomCenter, BottomRight, LeftCenter and RightCenter.
They name the facing edge of the popup. A top anchor opens below the trigger
when space permits. Go and Rust provide named anchors. Options include width,
height, viewport margin, arrow, close-button visibility, and Escape and
outside-pointer dismissal. A signed custom offset replaces the default gap of
one quarter of the reference rem. An `offset` property enables the custom value
in Python and JS/TS, including zero. Set `CustomOffset` in Go or
`custom_offset` in Rust. Clear options with `None`, `null` or `nil` as
appropriate. The C bridge exposes the same subset through
`cui_bridge_popover_configure_v1` in `cui/cui_bridge.h`.

`focus_content` moves focus to the first eligible Tab stop in the body when the
open panel first appears. `keep_pointer_focus` preserves the new target's focus on
an accepted outside press. Escape and explicit close restore the trigger.
The normal queued close event still reports accepted dismissals. Removing
the node restores the trigger if the body owns focus and drops the panel
without a close event. This also works when a trapped Sheet inside the
Popover owns focus. A click that moves focus outside during removal keeps
its new target. Retained options use the Popover theme colors and link the
trigger while the panel is admitted. Arrow paint requires a compatible renderer.
[Focus after removal](DIALOG_COMPOSITION.md#restore-focus-after-removing-a-retained-surface)

Closing the panel also dismisses any child Select, Combobox, Menu,
DropdownButton, DatePicker, DateTimePicker or palette ColorPicker popup.
The child keeps its applied value. Poll the Popover's completed Close
independently of any child change or command.

Placement uses the trigger's most recently completed layout. Showing or
moving an anchor can require a follow-up frame. A hidden anchor can temporarily
leave the panel logically open with no rendered bounds. The application can
still close it explicitly. Transitions remain open.

### Dismiss a nested Popover before its parent

Submit the Popover inside its Dialog or modal Sheet and open it with its
own trigger ID. Escape targets the open Popover while focus is inside it
or still on the trigger. If it closes, focus returns to the trigger.
Another Escape on a subsequent frame can close the enclosing surface.

When one Popover opens another, submit the child during the parent's
successful begin/end. A primary press routed to a child control can fall
outside the parent's rectangle. It still counts as inside the parent, so the
child activates without closing the parent or asking it to dismiss. A press
that hits an unrelated control or empty space outside follows the parent's
ordinary outside policy. The same rule applies to retained C parent/child
nodes and to automatic and guarded parents.

This works for automatic dismissal and for synchronous or retained
dismissal guards. Declining a request or disabling Escape keeps the
keypress addressed to the Popover. Multiple events originally addressed
to it cannot dismiss its parent during that frame. Pointer dismissal,
input consumption and platform-default prevention keep their own
policies. See **Inside a dialog** in the Popover gallery for copyable C.

### Guard dismissal in retained C

Add `CUI_BRIDGE_POPOVER_DISMISS_REQUESTS_V1` to the copied placement flags.
An enabled Close, Escape, outside primary press or secondary trigger on an
open panel then queues `CUI_BRIDGE_NOTIFY_REQUEST` with
`CUI_BRIDGE_PAYLOAD_POPOVER_DISMISS`. The panel remains open. If the owner
accepts after `cui_bridge_step`, write `cui_bridge_set_open(app, panel, 0)`.
The next step applies the ordinary explicit close, restores trigger focus
and queues a separate completed `CLOSE` with `CUI_BRIDGE_SURFACE_CLOSED`.
Ignore the request to leave the panel open.

Check `cui_bridge_notification_value_payloads_v1()` for
`CUI_BRIDGE_VALUE_POPOVER_DISMISS_V1` before enabling the flag with an older
provider. Pass the bit to `cui_bridge_poll_value_notification_v1`. Legacy
polls and typed polls without the bit discard these requests. Read the
records in one application dispatch path. A pointer outside can still
activate its own control in the same step. A secondary trigger retains its
existing consumption and opens a closed panel normally.

The copied notice contains the proposed result, cause and available input
source and frame-local index. Pointer records also carry logical coordinates.
Pointer and keyboard records carry modifiers. Check the evidence flags before
reading the index or source. No request contains a retained callback, pointer
lifetime or allocation. Multiple admitted built-in requests can arrive in one
step. Secondary presses coalesce to the first admitted press. Queue exhaustion
returns `CUI_BRIDGE_CAPACITY` and leaves the panel open. Omitted panels and
blocked input produce no request. An owner close or anchor removal still
uses the ordinary lifecycle. Removing the panel invalidates its queued records.

[Run the C account panel](../bindings/bridge/examples/popover_panel.c). Its
first Escape is refused while the draft is pending. **Save changes** leaves
the panel open and allows the next dismissal. Build and run the deterministic
headless path from the repository root.

```sh
cmake -S . -B build -G Ninja
cmake --build build --target bridge_popover_panel_example
python scripts/test_local.py --build-dir build -- -R '^bridge_popover_panel_example$'
```

The language builders expose the original open/close API and omit this C
request payload and flag. Their existing dismissal policies remain available.

### Style the retained panel in C

Apply panel paint independently of [placement](#retained-account-menu).
The default appearance follows the placement choice, and an explicit
appearance can select the legacy surface, the themed panel, or a bare
panel. Presence flags let zero padding and transparent fill override the
selected defaults. The title color applies to the built-in title. Style
the separate trigger and authored child controls through their own APIs.

```c
const cui_bridge_popover_style_v1 style = {
    .flags = CUI_BRIDGE_POPOVER_FILL_V1 | CUI_BRIDGE_POPOVER_TITLE_COLOR_V1 |
             CUI_BRIDGE_POPOVER_RADIUS_V1 | CUI_BRIDGE_POPOVER_PADDING_V1,
    .fill_rgba = 0xf0f5ffff, .title_rgba = 0x172e54ff,
    .radius = 16, .padding = 20
};
require(cui_bridge_popover_set_style_v1(app, panel, sizeof style, &style));
```

Use the shared [POPUP shadow target](BRIDGE_PART_SHADOWS.md#popover-panel)
for copied drop and inset layers. The arrow uses the effective panel fill
and keeps its own outline policy. Appearance and shadows can be changed
while the panel is open. Reset appearance with a zero size and null style.
Reset shadows through the target API. Placement, appearance and shadows
have independent resets. Setters are owner-thread operations between
steps and enqueue no events.

The [complete C example](../bindings/bridge/examples/popover_panel.c)
uses an Account button, a styled panel with a CSS-style shadow and a Done
action. Enable the bridge with `-DCUI_BUILD_BRIDGE=ON`. Use the native
argument with an SDL-enabled build, or omit it to exercise the example
headlessly. [SDL build prerequisites](NATIVE_APP_STARTER.md)

```sh
cmake --build build --target bridge_popover_panel_example
./build/bridge_popover_panel_example --native third_party/inter/Inter-Regular.otf
```

The new authoring calls require matching C headers and provider. The
language builders retain their existing placement and trigger options.

### Right-click in retained builders

Enable the secondary trigger on an anchored Popover. The anchor must have
an enabled interactive semantic in the current tree and match the routed
secondary down from the last completed layout. Hidden triggers and triggers
behind a modal are ignored. The allowed press toggles once per step. If two
eligible Popovers share an anchor, the first in retained node-slot order handles
it. Use one automatic Popover per trigger for predictable results.

The bridge checks the complete tree, so the anchor can appear before or after
the Popover. An accepted press schedules a redraw. On opening, the logical
open flag becomes true at the end of that step and the next step paints the
panel. A closing press requests the usual deferred close; the next step
queues one `CLOSE` with the closed result and restores trigger focus. With
[guarded dismissal](#guard-dismissal-in-retained-c), the secondary press instead
queues a request while open. A close already being processed takes precedence. The automatic trigger does not
queue a Button click. Keep the normal trigger callback for primary input,
keyboard, accessibility activation and tap. Host context-menu policy is separate.
Touch long press is outside this API.

| Consumer | Option | Capability probe | Synthetic input |
| --- | --- | --- | --- |
| C bridge | `CUI_BRIDGE_POPOVER_SECONDARY_TRIGGER_V1` in the copied flags | `cui_bridge_queue_pointer_button_v1` present | `cui_bridge_queue_pointer_button_v1(app, phase, CUI_BRIDGE_POINTER_SECONDARY, x, y)` |
| Python | `secondary_trigger=True` | `app.supports_popover_secondary_trigger()` | `app.queue_pointer(phase, x, y, button="secondary")` |
| JavaScript / TypeScript | `secondary_trigger: true` | `app.supports_popover_secondary_trigger()` | `app.pointer(phase, x, y, 'secondary')` |
| Go | `SecondaryTrigger: true` | `app.SupportsPopoverSecondaryTrigger()` | `app.QueuePointerButton(phase, cui.PointerSecondary, x, y)` |
| Rust | `secondary_trigger: true` | `app.supports_popover_secondary_trigger()` | `app.pointer_button(phase, PointerButton::Secondary, x, y)` |

SDL already maps the right mouse button to secondary input. The private
Linux Xvfb test injects SDL right-button events into an initially hidden
software-rendered window. For synthetic tests using the bridge entry point,
send down and up at the trigger center, then run the input step and one
more step for presentation. The legacy pointer methods still send primary
input. Older providers can still use the account callback; probe before
enabling the secondary option.

The following account menu examples exercise right-click when supported and
primary activation on older providers. Both paths close with Escape. From a
repo checkout with a current bridge, run:

```sh
CUI_BRIDGE_LIBRARY="$PWD/build/libcui_bridge.so" PYTHONPATH=bindings/python python bindings/python/examples/account_menu.py
node bindings/node/examples/account-menu.cjs
node bindings/typescript/examples/account_menu.ts
(cd bindings/go && go run ./examples/account_menu)
cargo run --manifest-path bindings/rust/Cargo.toml --example account_menu
```

Use [Binding builders](BINDING_BUILDERS.md) to build the Node addon and select the
platform's bridge library. The TypeScript command uses a Node version with
built-in type stripping.
