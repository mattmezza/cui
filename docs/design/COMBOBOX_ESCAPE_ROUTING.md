# ComboBox Escape inside a modal

The Styled single- and multi-selection presenters submit a scope for the
suggestion list. The query stays outside that scope so Up, Down, Enter and
text edits continue to target its existing input reducer. Escape currently
addresses the query's enclosing Dialog or Sheet ahead of the list. The
parent can close while the open list never sees its dismissal key.

Declare the existing opener-anchored focus scope on each Styled list. Keep
the query as the opener and the original list ID as the Escape owner.
The shared Base reducer already processes Escape addressed to that scope,
including the caller's dismissal setting. When Base is used with a custom
panel, the caller can declare the same scope after the query is submitted.
Use no new callback, popup model, public type or input-dispatch mechanism.

The routed Escape stays with the list even when it is declined or several
Escape events share the last completed snapshot. A subsequent snapshot with
the list closed routes Escape to the parent. No selection changes or
notifications result from dismissing the list. Preserve the existing query
and selection phases and keyboard navigation. Continue to permit a plain
Escape addressed directly to an unscoped Base query. Its legacy fallback
must ignore IME-owned key events, which Core leaves with the editor.

The retained C ComboBox uses the Styled single-selection presenter. The
existing language builders inherit its routing with a matching provider.
Add tests for native composed modal behavior and the corresponding WASM
gallery case. Keep standalone ComboBox and dialog regressions in the gate.
