# Escape ownership for interactive HoverCard

Desktop HoverCard observes every Escape key-down in the frame to close or
suppress the card. Tap-to-toggle makes the same observation after reading
the previous open model and accepted Button activation. Both paths include
consumed and repeated Escape. The focus presenter adds nonmodal scope
membership and focus return for children. It still uses the global key
observation. Inside a Dialog that can close both surfaces with one key.

Add an opt-in C presenter with the existing presentation descriptor and
focus presenter end function. It publishes the existing opener-anchored
focus scope, with the trigger as the opener. An unconsumed, nonrepeated
Escape that Core addressed to the card may dismiss it. IME and
character-input keys stay with the editor. Core chooses one owner from the
previous completed snapshot, using existing focus scope rules including
the last eligible owner fallback when focus is outside all scopes. Closing
the card does not retarget pending keys. The enclosing surface can receive
Escape after the next completed snapshot.

Escape remains an observation for HoverCard. No new consumption or
platform-default contract is introduced. Keep the existing ordering,
state suppression on close, accepted tap and outside policies, semantic
relationship, and trigger focus restoration. The observer still reports
at most one applied model transition during submission, after focus
restoration and before any children, with the existing frame-level
evidence and borrowed lifetime.

Changing the existing focus presenter would change its documented global
behavior. Changing Core dispatch or adding a second arbitration mechanism
would duplicate the shared Popover and ComboBox scope rules. Use a new
presenter and a retained C flag requiring the existing focus-scope flag.
Keep the configuration record size, previous flags and queue unchanged.
Foreign builders keep their existing options. The new flag is supported
through the retained C configuration API.

Verify child and opener focus, desktop and tap modes, consumed, repeated
and IME-owned keys, and multiple Escape keys in the same frame. Keep the
legacy tests for global dismissal. Exercise the retained queue and use a
nested Dialog in the WASM gallery for a browser interaction check.
