# Escape ownership for Select and flat Menu

Styled Select, multi-select and flat Menu submit their popup with the
overlay's modal policy. The default modal popup moves focus to an item
and already handles Escape there. When a C app makes the popup nonmodal
inside a Dialog, focus can leave the list and return to its trigger while
the popup remains open. In that state the current unanchored popup scope
lets Escape reach the enclosing Dialog first.

Give the two shared Styled popup presenters the existing anchored focus
scope and keep the overlay's modal option. Use the submitted trigger as
the Escape opener. The existing Base overlay reducer still owns dismissal,
focus restoration and dismissal settings. The popup takes Escape on its
trigger or from one of its own controls. An unrelated focus target inside
the parent stays with the parent scope. With the previous popup snapshot
still live, a batch of Escape keys does not dismiss both surfaces.

Keep selection and command results, observer ordering, ownership and
payload lifetimes. Popup dismissal alone emits no value or command
event. Existing detached Base presentations still choose how they
declare their own scope. Apps composing a custom Base popup can use
the same anchored scope. Retained Select and flat Menu use the Styled
presenter and keep their current modal defaults. No new binding knob or
public structure is needed.

Changing global Overlay or Core Escape policy would affect unrelated
surfaces. Making the choice popup modal would remove supported focus
behavior. Styled hierarchical Menu and DropdownButton keep their
existing modal root and submenu scopes.

The shared hierarchical reducer has a second Escape branch for submenu
navigation. That branch can close the root after Overlay declined its
configured dismissal. It can also collapse a submenu or root on repeat.
Apply the same nonrepeated, editor-safe key rule and honor the root's
`dismiss_on_escape` setting in its fallback. A plain Escape may still
return from a submenu to its parent when the root's dismissal is disabled.
Keep consumed input ignored and retain the existing separate scroll
gesture cancellation. This corrects the fallback without changing
per-command events, directional navigation or root modal policy.

Check keyboard focus on the opener in the nonmodal variants, default
modal focus, repeated and consumed Escape, selection and command
silence, and focus restoration. Verify that a focused submenu, root
menu and parent dialog close separately. Demonstrate the nonmodal
Select within a dialog in the WASM gallery with copyable C.
