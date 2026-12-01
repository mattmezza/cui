# Command frame and result backgrounds

The pinned Command renderer applies the palette's style after setting its
popover fill and optional border. The selected result uses a distinct paint.
CUI already owns the same frame and row boxes, so use their existing Draw V2
background and mixed shadow machinery. No overlay or new input owner is needed.
[Reference frame](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/command/state.rs#L3737-L3772)
· [Reference result](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/command/state.rs#L3553-L3622)

Immediate C can author fills using the Draw V2 element setter on the palette
and submitted result boxes. Add a submission helper for normal, selected and
disabled brushes with existing typed events and optional hosted V2 actions.
Snapshot validated brushes before any query, action or content callback. An
invalid brush sets its phase bit and keeps that phase's ordinary theme paint.
A missing phase also keeps its own theme paint, so a normal result fill does
not erase the theme highlight. Preserve the existing foreground colors, clip
order, row geometry, and event sequence. V1 and nonpainting submissions keep
their existing paint path. Existing entry points and by-value records keep
their ABI and behavior.

Retained C copies backgrounds on a Command and each action Item through its
existing per-node state store. Render the Item's brush at the selected or
disabled phase of the actual submitted row. Groups, separators and unrelated
Items are rejected. Keep Item identity, filters and virtualization independent
of styles. Use the existing shadow capability and target setters for Command
and action Item ROOT (and MAIN alias), including Items inside groups. Item
shadows follow actual row submission and its existing clip. Retained setters
remain owner-thread operations between steps. No foreign authoring wrapper
is added in this slice.

Verify exact brush values, theme fallback, disabled and selected precedence,
callback-time mutation isolation, and unchanged activation and hit bounds in
headless C. Exercise retained copying, resets, filtered and omitted Items and
shadows with the draw-list sink. Exercise the same immediate API from the WASM
preview with pointer and touch, and compile the displayed example. The frame
corner/border refinement, named search surface and broader typography remain
separate parity work.
