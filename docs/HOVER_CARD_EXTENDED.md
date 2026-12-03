# HoverCard desktop and tap policy

## Style the panel in C

`cui_begin_hover_card_present_v1` applies the shared popup appearance from
`cui_surface.h`. Choose LEGACY for the original surface, SOURCE for the
theme's popup fill, foreground, radius, 12px padding and three shadow layers,
or NONE for a bare panel. Set `panel.flags` to override individual properties,
including explicit zero padding and a zero-length shadow list. The panel
keeps clipping its contents in each mode.

```c
#include <cui/cui_components.h>
#include <cui/cui_hover_card_extended.h>

/* Retain a zero-initialized state per card. Call in a viewport-sized box. */
void draw_team_card(cui_context *ui, const cui_theme *theme, cui_hover_state *state,
                    cui_rect viewport, float elapsed) {
    cui_id trigger = cui_id_from(ui, "team-trigger");
    cui_id card = cui_id_from(ui, "team-card");
    cui_button(ui, trigger, theme, cui_string("Team details"), false);
    const cui_hover_card_presentation_v1 presentation = {
        .appearance = CUI_POPOVER_APPEARANCE_SOURCE,
        .anchored = true, .anchor = CUI_POPOVER_TOP_CENTER,
        .panel = {.flags = CUI_POPOVER_REFINE_PADDING | CUI_POPOVER_REFINE_RADIUS,
                  .padding = 16, .radius = 12}};
    cui_hover_card_extended_result result = cui_begin_hover_card_present_v1(
        ui, card, theme, state, cui_string("Team profile"),
        (cui_hover_options){.trigger = trigger, .viewport = viewport, .width = 240,
                            .gap = 8, .dt = elapsed,
                            .open_delay = .6f, .close_delay = .3f},
        &presentation, NULL, (cui_hover_handler){0});
    if (result.lifecycle.control_result) {
        cui_label(ui, theme, cui_string("Infrastructure"));
        cui_label(ui, theme, cui_string("Owns deployments and reliability."));
        cui_end_hover_card(ui);
    }
}
```

Padding contributes to the intrinsic height and wrapping width. SOURCE and
an explicit foreground override set the scoped default used by `cui_label`
and other controls that read text defaults. Explicit child colors still
work. The default scope ends at `cui_end_hover_card`.

To use the tap policies below, fill `presentation.input` and
`presentation.release` and supply the same optional contact workspace.
Changing paint while a card is open leaves its lifecycle callback count
alone. Values are copied during submission. NULL and an empty record retain
the existing desktop path. The gallery's **Panel style** selector demonstrates
the legacy, themed, bare and mixed-shadow profiles with copyable C.

## Anchor the panel

Set `presentation.anchored = true` and choose an edge of the panel with
`presentation.anchor`. For example, `CUI_POPOVER_TOP_CENTER` puts the top
center of the panel below the trigger's bottom center. The enum
`cui_popover_anchor` offers four corners and four side centers. The gallery's
**Panel anchor** selector demonstrates all eight with copyable C.

In anchor mode, `options.gap` sets a signed offset in logical pixels. Zero joins
the edges. Negative values overlap them. `options.side` applies only to the
legacy auto-flipping mode. Anchor mode clamps the panel to an 8px viewport
margin, reduced to a quarter of the shorter dimension in smaller viewports.
The panel dimensions fit that inner area. Intrinsic sizing also respects a
positive `options.max_height`.

Submit the named trigger in the viewport. Opening needs its preceding layout.
An open card observes trigger movement and omission after layout and requests
a follow-up if needed. For one frame the panel can still use the previous
position. Painting and interaction use the same submitted geometry. Anchors
and panel styling can be combined independently.

## Put interactive content in the card

Use `cui_begin_hover_card_focus_v1` with real controls inside the panel.
This variant keeps the desktop card open while focus belongs to a child,
including children in nested portals. It follows ordinary Tab order in both
directions. Once the open card's children have been laid out, Tab can reach
them in submission order and then continue to the rest of the app.

```c
#include <cui/cui_components.h>
#include <cui/cui_hover_card_extended.h>

/* Retain a zero-initialized state per card. Call inside a viewport-sized box. */
bool draw_profile_actions(cui_context *ui, const cui_theme *theme, cui_hover_state *state,
                          cui_rect viewport, float elapsed) {
    cui_id trigger = cui_id_from(ui, "profile-trigger");
    cui_button(ui, trigger, theme, cui_string("Team profile"), false);
    const cui_hover_card_presentation_v1 presentation = {
        .input = {.relationship = true},
        .appearance = CUI_POPOVER_APPEARANCE_SOURCE};
    cui_hover_card_extended_result result = cui_begin_hover_card_focus_v1(
        ui, cui_id_from(ui, "profile-card"), theme, state, cui_string("Profile actions"),
        (cui_hover_options){.trigger = trigger, .viewport = viewport, .width = 240,
                            .gap = 8, .dt = elapsed, .open_delay = .25f, .close_delay = .15f},
        &presentation, NULL, (cui_hover_handler){0});
    bool view_profile = false;
    if (result.lifecycle.control_result) {
        cui_label(ui, theme, cui_string("Alex Morgan"));
        view_profile = cui_button(ui, cui_id_from(ui, "view-profile"), theme,
                                  cui_string("View profile"), false);
        cui_end_hover_card_focus_v1(ui);
    }
    return view_profile;
}
```

Submit the trigger first with its own ID. End this variant with
`cui_end_hover_card_focus_v1` exactly once for a true
`result.lifecycle.control_result`. It uses Core's bounded focus scopes.
When the model closes with a focused child, focus returns to the submitted,
enabled trigger if it is eligible, or clears. This happens before the lifecycle
observer runs. External focus stays where it is. If you omit the entire card,
Core performs its normal focus cleanup and no observer runs.

The existing delay, tap policies and global Escape behavior also apply here.
In the gallery, choose **Profile action** to try Tab entry, Escape return
and Tab exit to **View directory**.

### Dismiss a card before its parent dialog

Use `cui_begin_hover_card_routed_focus_v1` with the same arguments and
`cui_end_hover_card_focus_v1` on admission. Submit the card and its trigger
inside the dialog. The open card receives Escape while focus is in the card
or on its trigger. The next Escape can reach the enclosing dialog after the
card closes and the new frame is submitted. Keys in the same batch use the
previous scope snapshot. With focus outside all scopes, Core can route
Escape to the last eligible owner.

The routed presenter ignores consumed keys, repeats, IME composition and
character-input keys. It keeps the usual tap and outside dismissal policies.
Escape observation leaves consumption unchanged. The applied lifecycle
observer runs synchronously with the existing frame-level payload.

In retained C, add `CUI_BRIDGE_HOVER_CARD_ROUTED_ESCAPE_V1` to the
configuration flags together with `CUI_BRIDGE_HOVER_CARD_FOCUS_SCOPE_V1`.
The retained queue still emits Change for the applied open state. The
gallery’s **Profile in a dialog** preview includes copyable C and both
desktop hover and tap-to-toggle. Native screen-reader testing of the routed
Escape and focus path remains open.

## Compose an interactive card in retained C

Create the trigger before the HoverCard, attach it with
`cui_bridge_set_anchor`, and add ordinary child nodes to the card. Apply this
configuration after creation or between steps.

```c
/* app, card and trigger are existing retained C handles. */
const cui_bridge_hover_card_config_v1 profile_card = {
    .flags = CUI_BRIDGE_HOVER_CARD_ANCHORED_V1 |
             CUI_BRIDGE_HOVER_CARD_FOCUS_SCOPE_V1 |
             CUI_BRIDGE_HOVER_CARD_RELATIONSHIP_V1,
    .anchor = CUI_BRIDGE_POPOVER_TOP_LEFT_V1,
    .width = 260,
    .max_height = 180,
    .gap = 6,
    .open_delay = .25f,
    .close_delay = .2f,
    .panel = {.appearance = CUI_BRIDGE_POPOVER_STYLE_THEMED_V1,
              .flags = CUI_BRIDGE_POPOVER_PADDING_V1,
              .padding = 14},
};
cui_bridge_status status = cui_bridge_set_anchor(app, card, trigger);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_hover_card_configure_v1(app, card, sizeof profile_card, &profile_card);
```

The bridge copies the record. It uses each step's elapsed time for delays,
where zero seconds makes the transition immediate. A zero height fits content.
Choose the legacy, themed or bare panel preset and override individual fields.
An explicit title color supplies the default text color inside the card.

Tab reaches the card's buttons and can continue to the rest of the window.
Closing with a child focused returns focus to an eligible trigger. The
relationship flag associates an admitted card with its trigger in CUI's
semantic snapshot. Read the existing bridge Change event for the final open
model and Click for the child's activation. Resetting the configuration with
size zero and NULL restores the legacy path while preserving the open model.
When an enclosing retained surface closes, the card clears its open state
and pending input without queuing a Change. The enclosing surface owns focus
restoration. A tap-to-toggle card needs a fresh trigger activation after
the surface reopens.

Build and run the [complete example](../bindings/bridge/examples/hover_card.c)
from a checkout with the [native prerequisites](NATIVE_APP_STARTER.md#prerequisites).

```sh
cmake -S . -B build -G Ninja
cmake --build build --target bridge_hover_card_example
./build/bridge_hover_card_example
./build/bridge_hover_card_example --tap
# Optional interactive window with an SDL-enabled bridge and a local TTF font.
./build/bridge_hover_card_example --native /path/to/font.ttf
```

Both invocations test keyboard activation and dismissal headlessly.

### Enable tap-to-toggle in retained C

Use a Button anchor and submit it before the card. Add
`CUI_BRIDGE_HOVER_CARD_TAP_TOGGLE_V1` to the configuration flags.
Pointer and keyboard activation and supported accessibility activation
use the Button's normal acceptance rules. Hover and focus alone leave the
model alone. Multiple accepted activations in the same step each deliver
their normal Click and toggle the card once from its starting state. The
card queues Change only for the final applied transition. Poll each event
for its own purpose and use `cui_bridge_get_open` to read the current state.

Add `CUI_BRIDGE_HOVER_CARD_RELATIONSHIP_V1` to expose the Button's tap-to-toggle
state to assistive technology. The Button reports collapsed while the card is
closed and expanded while the panel is admitted. The mounted panel is the
Button's controlled group. [Native verification](NATIVE_ACCESSIBILITY.md#disclosure-controls)

Add one optional outside policy.

- `CUI_BRIDGE_HOVER_CARD_OUTSIDE_TAP_V1` closes on a matched primary press
  and release outside both trigger and panel. Moving eight logical pixels or
  more, changing contacts or cancelling the gesture can prevent dismissal.
- `CUI_BRIDGE_HOVER_CARD_RAW_RELEASE_V1` closes on an unconsumed primary
  release outside the prior panel when that release reaches the reducer.
  It permits dragging out of the panel. Use the conservative policy for
  ordinary touch interactions.

With neither flag, outside input leaves the card open. Submit the card
after other controls that need to consume outside input. Escape or disabling
the card or its trigger closes the model. Tap mode ignores delay settings.
Configuration or anchor changes clear pending outside contact.

`./build/bridge_hover_card_example --tap --native /path/to/font.ttf` runs
the example with a touch-capable SDL window. Older C providers may reject
the added flags with `CUI_BRIDGE_INVALID_ARGUMENT`. Python, JavaScript,
TypeScript, Go and Rust builders still expose the legacy subset.

## Input and lifecycle

Include `cui/cui_hover_card_extended.h`. This additive C API combines explicit
tap-toggle policy, bounded outside taps and optional semantic relationships.
Existing HoverCard/Tooltip functions retain their behavior, including global
Escape dismissal for consumed, repeated and modified Escape. There is no new
input dispatcher, Core schema, AT adapter or foreign binding API.

Submit the trigger first. Pass its actual Button return value as
`accepted_trigger_activation`; the extension trusts this application assertion
and does not rescan consumed trigger events. A false assertion means no toggle.
Do not substitute pointer-up coordinates, raw focus or a queued activation request.
Keyboard/accessibility activation accepted by that trigger can toggle too.

Choose `CUI_HOVER_CARD_TAP_TOGGLE` explicitly for touch/mobile behavior. Hover,
focus and delays do not open or close this mode. One accepted trigger assertion
sets open to the inverse of entry open; outside release is applied first and the
trigger assertion uses that frozen entry value. Disabled or an Escape accepted
by the chosen presenter closes last. Placement can subsequently close for
invalid geometry. A zero or NULL input policy uses the desktop reducer. To
change placement, configure the
separate anchor fields in the presentation record.

Keep a zero-initialized `cui_hover_card_contact` next to the caller-owned
`cui_hover_state`. Submit at most once each frame. Reset the workspace when the
context is recreated; neither structure owns callbacks or input pointers. Mode
change, frame omission, closed model and protected/frame-zero work discard a
pending contact. Do not share one workspace across simultaneous cards.

When `outside_tap` is enabled, the workspace must be provided. A primary down
outside both previous valid card and trigger bounds arms one contact identified
by type, device and contact ID. A matching unconsumed primary up outside both
regions closes only when movement stayed below eight logical pixels. Movement
at the threshold, even followed by a return to origin, cancels the pending tap.
Include displacement at release. Consumed matching input, cancellation, scroll
or gesture takeover cancels it. Unknown bounds, unmatched release and secondary
buttons never close. Ambiguous simultaneous contacts disable outside dismissal
until explicit workspace reset, card close or matching/global cancellation.
No event is consumed and no outside pointer capture is installed.

A child click retains the card. A press inside followed by a drag outside also
retains it. This is intentionally stricter than the frozen upstream mouse-up-out
handler, which does not require an outside press or a movement threshold. It
supports ordinary outside taps without claiming every host gesture or full
mobile parity. Modal permission uses existing Core policy; geometry and modal
checks do not establish exclusive ownership among unrelated overlays. Call the
helper after relevant leaf consumers; later consumption cannot undo an already
applied decision.

For raw release dismissal, call `cui_begin_hover_card_with_release` with the
same arguments plus `CUI_HOVER_CARD_RELEASE_RAW_PRIMARY` before the handler.
This requires TAP_TOGGLE and overrides `outside_tap`; no contact workspace is
needed, and a supplied contact is cleared. Any finite, unconsumed primary
POINTER_UP outside previous valid **content-only** bounds may close, including
over the trigger. It needs no matching down or movement threshold. Accepted
trigger activation then wins using frozen entry-open. Invalid enum/mode fails
before mutation. Missing/invalid prior bounds and modal denial prevent release
dismissal. CANCEL/SCROLL/GESTURE alone do not dismiss or veto a later release;
the host must cancel or consume a suppressed release. Submit after leaf consumers.
Multiple releases aggregate one final lifecycle transition. LEGACY=0 preserves
the original conservative path and validation, including its contact requirement.

Enable `relationship` only when this card owns the submitted trigger's
`controls`/`expanded` fields. The extension copies all other semantic details.
An admitted panel sets controls to its ID and expanded true. A closed or
rejected panel clears controls and reports expanded false. Use composition
admission to read the visible state because resource rejection may leave the
model open. Missing trigger semantics yields `relationship_applied=false`.
The card retains its Group role, explicit name and trigger parent.

With `CUI_HOVER_CARD_TAP_TOGGLE`, the trigger also gets the shared disclosure
marker in both states. The browser reads it as `aria-expanded` and the optional
Linux adapter reads it as Expandable with Expanded while open. Desktop hover
retains its mounted relationship and omits the disclosure marker. The
independent Linux client verifies open, close and ControllerFor on a real
tap-toggle HoverCard. The browser also verifies that a desktop card with a
focus scope retains its mounted relationship. [Disclosure API](ACCESSIBILITY.md#disclosure-controls)

Only `result.lifecycle.control_result` determines whether to compose children
and call the matching end function, exactly once. The lifecycle result
uses existing observer meaning: changed is a final model transition independent
of handler; change_count counts actual callbacks. Callback runs after final
relationship work and before arbitrary children, with UNKNOWN source and genuine
eligible frame only. No input index, activation evidence, dismiss cause, veto,
completed visibility or physical AT announcement is claimed. Copy the payload
to retain it. Do not mutate/reenter the active model or input/options from its
callback; handlers are borrowed only for the call. Inert/layout-only work keeps
maintenance but emits no callback or relationship patch.

Core semantic snapshots can prove controls/expanded and preserved details. The
current AccessKit adapter emits expanded false for TREEITEM, but not ordinary
buttons, so explicit collapsed AT state remains unsupported by this slice.
Live screen-reader announcements, arbitrary overlay ownership and
Python/Node/TypeScript/Go/Rust exposure remain separate.

The compiling headless example is
[`examples/hover_card_extended/main.c`](../examples/hover_card_extended/main.c).
