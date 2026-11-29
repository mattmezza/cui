# Keyboard reorder checkpoint

| Current path | State and delivery |
| --- | --- |
| Base and Styled C | The application owns the item array and selected ID. Plain arrows navigate with optional manual activation. Pointer drag stores a result in the caller's persistent drag state. Selection observers run synchronously after reduction and before Styled panel or slots. |
| Retained C | The bridge owns Items and selected and focused handles. Drag queues one copied move request after the aggregate selection record. Owners can apply it silently between steps. Pending handles have their original generations. |
| WASM gallery | The C example accepts pointer drops in unbounded, bounded horizontal and bounded vertical layouts. Keyboard is routed through the same Core event queue. |
| Python, JavaScript, TypeScript, Go and Rust | Existing selection, callbacks and basic Tabs composition remain supported. Reorder capture and stable moves are retained C authoring APIs. |

## Proposed contract

Add opt-in Base and Styled C entry points that share the old selection
observer and return a copied move request. Add an independent retained C
switch that uses the existing typed queue and Item move operation. Maintain
the layout and drag structs and the original functions, callbacks and
pollers. Use the existing ordered reducer for both input paths.

Alt+Shift+Left or Right moves the focused tab one slot along a horizontal
strip. Alt+Shift+Up or Down does the same for a vertical strip. The chord
uses the frame's routed keyboard evidence, including the local focus reached
by earlier events. Consume an eligible initial keydown, including at the ends,
where it requests no move. Repeats, IME or character-oriented keys never
request a move. They stay available to the rest of the input path. Disabled,
inert and omitted strips never generate requests. A disabled tab cannot
initiate a request. It occupies its position in the order.

Neither a request nor applying it changes the selected panel or sends an
activation. Keep both selection and focus attached to their IDs. The copied
move includes the moved ID, insert-before ID (zero appends), source and
available frame-local index. Multiple eligible requests coalesce to the last
in event order, whether from a keyboard chord or pointer release. Selection
keeps the original aggregation and observer timing. Keep drag state dedicated
to pointer input. New immediate callers should apply the combined move
result once. Existing immediate callers may keep reading the drag result.
Consumption is local to CUI. The host owns platform default policy.

The gallery will expose reordering and describe the axis-specific shortcut
beside its runnable C. Existing C consumers must opt in. The language
builders keep their current selection interfaces and typed selection
notifications. Cross-strip transfer, pointer edge autoscroll, touch-specific
reorder initiation and dedicated platform accessibility actions remain open.

## Alternatives and checks

Plain arrows must keep their existing selection and focus behavior. Adding
a field to the by-value options struct would change its ABI. Automatically
moving the item would remove the owner's ability to reject or persist a
request. The additive entry points share the original reducer and introduce
no new retained dispatch architecture.

Verify both axes, manual activation, focus and panel identity, endpoints,
disabled and omitted tabs, mixed input order, legacy callbacks and polls,
and copied keyboard evidence. Drive the gallery with actual pointer and
keyboard events in headless Chromium. Use private Xvfb for native tests.
