# Retained Tree multi-selection

Retained Tree Items are direct children with preorder depth. Their stable
handles include a slot and generation, and each Item also has a Core key.
The Tree owns a scalar selected slot. Items use their independent checked
value for expansion. Rendering rebuilds a borrowed model and optional filter
projection, then the existing reducer applies input. Today the FIFO stores
net selection and expansion first, followed by opted-in Item invocations and
context requests. Single selection, ordinary Change, Item Click, and the
existing notification ABI stay compatible.

Add an atomic set/get pair taking a mode and a list of live Item handles.
Default to single selection. The single mode of the new pair reads and
writes the existing scalar. Reject scalar selection access on a Tree whose
owner explicitly configures multiple selection. App-owned storage is
bounded by the existing 64 Items and is allocated only in multiple mode.
Copy incoming handles into Core keys and return live members in authored
order. A filter or collapse can hide a member without clearing it. Removal
clears membership silently before a slot can be reused. Expansion still
uses the Item's checked value. Defer mutation during step under the existing
bridge rules.

Use the immediate multi-selection reducer and its synchronous observations.
Opting into retained multiple selection enables an exact queued membership
CHANGE for each applied user toggle. It names the Tree and copies the
historical Item, before and after bits, and available input evidence. Queue
net expansion first as before. Then retain input order across membership,
Item Click and context records. The membership change precedes its matching
Click. Click and context capture keep their own switches. Legacy and
unnegotiated readers skip membership. The wide collection poll adds a
capability bit and an ABI-sized union member. Reading or setting the set
does not enqueue or replay a mutation.

Store observations in bounded app scratch. A full queue keeps its prefix,
reports capacity, and leaves any applied membership intact. Removing the
Tree drops its unread records under the existing origin check. Removing a
member leaves its copied historical handle in unread membership CHANGE
records while the Tree lives.

A separate event queue would introduce ordering and poll ownership decisions.
Net state alone would discard pairs that cancel within one frame. Reusing
Item checked state would couple selection to expansion. Retained C uses the
existing shared FIFO and distinguishes expansion, membership, invocation
and context. Foreign-language builders keep their current single-selection
contract until they expose the new set and typed poll.
