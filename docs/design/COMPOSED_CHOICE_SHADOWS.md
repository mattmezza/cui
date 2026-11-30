# Choice shadows in composed retained views

The existing ROOT, MAIN and POPUP roles follow the renderer that owns the
choice. Structural containers, surface bodies and the documented Item panel
types forward their children through the ordinary retained renderer. Inspect
the full ancestry so an Item used as an option or a structural node inside a
non-rendering option cannot advertise a shadow target. Keep existing capability
rules for other control families.

Settings owns a different Select painter. Resolve its trigger from the same
field coordinates as the Settings bounds API. Resolve its popup from the
field's existing menu state. Apply after Settings submission using the same
current-frame paint check as other choices. Query works before first layout
because field ownership follows the Settings page and group descriptors.
Virtualized, filtered and unselected fields keep their authored values while
their paint boxes are absent.

Reuse the existing copied shadow records and legacy root compatibility rules.
No focus, event, popup placement or structure policy changes. Keep styles
independent across close, reveal and reset. Verify the normal bridge step with
a composed dialog and a scrolling body, a selected Item panel, Settings page
changes and selection, and unsupported option ancestry.
