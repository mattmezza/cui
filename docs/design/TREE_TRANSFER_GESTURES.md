# Retained Tree transfer gesture checkpoint

| Surface | Current ownership, timing and output | Transfer contract |
| --- | --- | --- |
| Immediate Base and Styled C | The caller owns model, selection and gesture state. One same-Tree proposal per admitted release is delivered synchronously at input reduction and included in the frame result. | Keep the same hooks and payload. Apps can continue applying their own model edits. A public cross-model gesture API remains open. |
| Retained C | The bridge keeps Tree state and queues same-Tree proposals in source interaction order. The app owns acceptance, including batch transfers between two Trees. | Enable each Tree's existing drop mode and give both the same nonzero group. A separately negotiated REQUEST targets the captured Item and holds the historical destination Tree and anchor. It proposes one subtree. |
| Python, JavaScript, TypeScript, Go, Rust | Existing retained selection and row activation APIs. | No transfer group setter or transfer record decoder in these builders. |

Keep source capture and cancellation with the existing reducer. Use actual
release coordinates and the last completed clipped geometry to admit a foreign
target. Require the target to participate in the current frame before accepting
the proposal into the existing bounded queue. Same-Tree records keep their old
queue positions and schema. Publish cross-Tree records after ordinary frame
records in release order. Older readers skip the new record. Destination
evidence stays historical, and the app can ignore or revalidate it. Input
consumption is separate from whether a request is delivered or applied.

Only enabled Trees in a matching group with compatible pointer modes participate.
A row uses Before, After, or Into as in the existing Tree. Empty viewport
space appends to the root via Into. Disabled rows, clipped or covered targets,
and Trees in inactive modal scopes are ineligible. While holding a drag,
the destination shows its placement and scrolls at the vertical edge. Touch
must opt into row dragging at both ends. Escape, host cancellation and a second
touch keep the existing source cancellation behavior.

Use an additive payload within the existing V1 union. Changing the same-Tree
payload or having the destination acquire capture would change existing
routing, queue ownership and source release behavior. New requests are
qualified from the completed frame so a target omitted during release is
skipped without consuming a queue slot. No generic drag dispatcher is needed.
The app can apply the transfer through the existing batch operation and expose
the same operation by an accessible action. Verify real examples, retained
headless input, event ordering, destination geometry, cancellation, and capacity.
