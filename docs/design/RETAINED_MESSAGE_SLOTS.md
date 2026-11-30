# Retained Message composition

A retained Message currently renders one filled text Bubble and an optional
detail heading. A retained MessageScroller renders Item children through a
separate text-only path. The immediate C component already provides avatar,
header, body and footer composition, start/end alignment, limited metadata
insets and compact body width. Message is passive and its children own their
interactions.

Expose four named retained slots through a single factory. Each role owns
one ordinary Column with a generation-checked handle. Its children use their
normal APIs and state. Keep avatar, header, body and footer placement in the
immediate Message presenter. The slot renderer applies its resolved font size
and foreground as inherited text defaults, so local child styling still works.
Child positions use the existing slots' internal geometry, and node identity
stays stable while a row is mounted. Removing a slot releases its subtree.
An empty or removed header/body restores the existing text fallback. Avatar
and footer are optional. The bridge borrows slot bindings only during submission.

Use an opt-in copied style record for alignment, Bubble variant or plain
body, optional avatar reserve and compact body cap, metadata insets, and
an optional passive ListItem name from the Message text or key. Reuse the
existing visual width setter for a standalone Message. A Message in a scroller
uses the current inner row width and can cap its body independently. Invalid
configuration preserves the record. A null reset preserves authored slots
and restores the default style. Owners and the event queue gain no new
interaction behavior. Footer actions queue ordinary Clicks.

Allow Message alongside existing Item rows in MessageScroller, with the same
64-child bound. Item rendering and the scroller's existing offset snapshot,
measurement and append/reset behavior stay compatible. Keep exact splice
anchor preservation for arbitrary retained list edits as a separate slice.
This design composes the existing immediate renderer and avoids duplicating
the virtual row model or creating special Image/Attachment/TextView wrappers.
Legacy language builders keep their current text-only subset.

Validate a compact outgoing row, an incoming avatar and metadata, scoped
paint, ordinary pointer and keyboard child activation, reset and removal,
and coexistence with legacy text rows. Test the mixed capacity bound and
invalid style and slot operations. Demonstrate the two row types and a
working action in a runnable retained C conversation.
