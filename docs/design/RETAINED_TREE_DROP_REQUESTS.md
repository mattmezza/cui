# Retained Tree drop requests

| API | Owner and event | Timing and payload lifetime |
| --- | --- | --- |
| Immediate single selection | The app owns the hierarchy and drag workspace. Drop is an optional synchronous pointer request with a copyable press/release record and a frame result. | Existing selection/expansion writes and activation remain in input order, before semantic submission. The callback borrows its record and userdata. |
| Immediate multiple selection | The app owns a bounded set. A row invocation toggles membership and can report both the change and activation. | The membership callback sees the write before activation. Reading a frame result has no side effects. |
| Retained C | The bridge owns Item handles, hierarchy and optional selection set. An explicit move operation applies a subtree move between steps. Capture of context requests and row invocation is optional. | Net selection and expansion changes precede ordered membership, context and invocation records. Polling copies independent values from the bounded FIFO. |
| Foreign builders and older providers | Published owners keep the currently supported notification types and selection modes. | Older polls skip unrequested additive records. The language builders do not expose drop capture or decoding. |

Extend the immediate multiple-selection entry point with the same optional
drag workspace and request callback as single-selection Tree. The captured
Item identifies one subtree, including when selected. Dragging leaves the
membership set alone. Dragging a batch of selected Items is a separate
operation with different placement semantics. Existing functions and
by-value result layouts stay compatible.

Retained C gets a default-off Tree setter with mouse/pen and explicit touch
modes. Use one optional, Tree-owned drag workspace. Queue exact requests
after any net Tree changes, ordered with membership, context and Click
records. Extend the existing Tree scratch buffers with an ordinal so Tree
can publish that sequence without replaying input. One app scratch buffer
bounded by max_events is allocated at first drop capture. Overflow retains
the available FIFO prefix and reports capacity. Selection writes remain
applied. A disabled opt-in leaves already queued records readable.

The wide collection poll reports an Item REQUEST. Its enclosing handle is
the source, and the copied payload carries the owner Tree, anchor Item,
move placement, release pointer type and optional frame-local index.
Handle snapshots can become stale. A removed source is skipped by the
existing poll. The anchor is historical, and applying the validated move
after Step is the owner's decision. A request consumes the drag release
and suppresses row activation independently of acceptance. Context-menu
capture stays independently configurable. The synchronous Base provider
retains a full pointer record. The retained V1-layout envelope has no room
for two coordinate samples, low-level contact and device IDs or modifiers.
The request uses the existing 20-byte union member budget, including on
32-bit providers. No allocation or live pointer belongs to a queued record.

Storing a larger complete activation packet would require a new envelope
or separately owned serialization. A drop has no activation to serialize.
Automatically applying the move during reduction would change ownership,
paint timing and callback behavior. Publishing independent per-category
batches would reorder requests relative to Click and membership. Reusing
the optional ordered queue keeps the accepted behavior and the existing
portable provider ABI.

Verify in separate slices. First extend immediate multiple-selection C and
prove independent membership and drop ordering. Then wire retained C and
verify old and wide polls, historical handles, capacity, multiple Trees
and the file explorer's reusable subtree move. Binding and cross-Tree
moves, batch dragging and edge auto-scroll remain separate.
