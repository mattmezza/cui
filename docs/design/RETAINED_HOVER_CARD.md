# Retained HoverCard presentation

Retained HoverCard already mounts ordinary children and queues one legacy
Change when its final open state differs from the state at submission. The
bridge uses the legacy panel and supplies a fixed frame interval. Its focus
retention tests the focused rectangle against the previous card rectangle.
The immediate C presentation and focus APIs already offer placement, panel
refinements, focus ownership and trigger relationships.

Add a copied, optional `cui_bridge_hover_card_config_v1` to a live HoverCard.
Keep `cui_bridge_set_anchor` and require the anchor to be submitted before the
card when using focus ownership or a semantic relationship. The record stores
dimensions, placement, delays and a shared Popup-style record. The configured
path gets elapsed time from the current frame. A null reset restores the
legacy path. Setters preserve model state, ordinary event order and queued
events. Each configured card owns one small record. Neither trigger callbacks
nor options pointers are retained. Invalid configuration preserves the prior
record.

Focus scopes retain the card while an admitted child has focus. Tab can leave
in either direction. A model close restores the eligible trigger before the
bridge queues Change. On explicit removal, restore the eligible trigger and
leave the event queue unchanged. Removing the anchor clears the association
and model as in the legacy path. Closing and removal use the existing focus
scope and handle checks. Configuration is independent of ordinary child Click.

A shared configuration for Popover and HoverCard was considered. Popover
controls its own opening and has different focus entry, outside dismissal,
margin and edge options. Reuse its compatible scalar paint record and palette
conversion while keeping behavior-specific fields. A new bridge event kind
would duplicate the existing applied Change. Trigger admission continues to
use the immediate C layout policy and desktop Escape reducer. Existing tap
release policies require an assertion from an accepted trigger activation.
This checkpoint exposes those policies in immediate C. [The retained tap
checkpoint](RETAINED_HOVER_CARD_TAP.md) adds Button-based activation.

Validate placement, wrapped content and copied style, partial-delay stepping,
Tab entry and exit, child Click delivery, Escape ordering and restoration,
invalid updates, reset and omission. Keep the already passing legacy bridge,
common content, HoverCard event and Popover checks. Shared library and static
SDK packaging follow the usual generated header and source workflow.
