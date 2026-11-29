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
and panel styling can be combined independently. The API is immediate C.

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
and Tab exit to **View directory**. The API is available in immediate C.
Retained builders, Escape arbitration between overlays and native
assistive-technology acceptance remain open.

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
trigger assertion uses that frozen entry value. Disabled or global Escape closes
last. Placement can subsequently close for invalid geometry. A zero or NULL
input policy uses the desktop reducer. To change placement, configure the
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
An admitted panel sets controls to its ID and expanded true; rejection/closed
sets controls zero and expanded false. This reflects composition admission, not
only `state.open`: resource rejection may leave the model open. Missing current
trigger semantics yields `relationship_applied=false`; no node is fabricated.
The card retains its GROUP role, explicit name and parent=trigger. Tooltip
description behavior stays unchanged. Omission does not patch caller semantics.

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
