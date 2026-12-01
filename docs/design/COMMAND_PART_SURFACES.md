# Command frame, search and result surfaces

The palette, query bar and result rows are separate boxes. Reuse those boxes
and their current draw paths. Expose partial solid fill, physical border
widths and four corner radii for each part. Unspecified fields retain the
theme and presentation defaults. An authored frame border reserves its four
edges as insets, even for an otherwise borderless palette. Search and result
borders paint within their existing boxes. Their dimensions and hit targets
keep the existing input and virtual-row contracts. A solid result fill keeps
the theme highlight paint on the selected row.

Give the Search bar its own stable paint ID, distinct from the editor's
focus ID. A searchless palette submits neither box. The search owner gains
normal, focused and disabled Draw V2 brushes. A missing phase falls back to
that part's solid or theme paint. Disabled takes precedence. Frame and
result brushes retain their existing contract, including V1 fallback.

The additive immediate entry point snapshots scalar paint and gradients
before model, measurement or input callbacks. Reject malformed scalar
patches by part and malformed brushes by phase while keeping valid sibling
parts. Retained C copies a palette's defaults and optional action Item
overrides. An Item replaces only the specified fields. Retained setters
operate between steps and share the existing stale-handle and invalidation
rules. No public by-value records already in use change layout.

Wrapping the palette would permit a separate outer border but leave the
internal search and row geometry inaccessible. Changing the theme would
also affect unrelated children. Arbitrary box replacement would invalidate
first-frame sizing and the virtual list. Keep the existing frame, Search and
action row box contracts, including the typed event ordering and identity.

Verify authored paint, explicit zero, asymmetric frame insets on first layout,
zero-width layouts, search omission, state precedence, retained Item overrides
and earlier API behavior. The WASM example should preview and copy the new
style with mouse and touch acceptance.
