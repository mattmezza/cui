# Command active option

Command uses one keyboard focus owner. It is the textbox in a searchable
palette and the palette Group in a quick-action palette. Options remain
separately selectable and activatable. Publish the final submitted highlight as
the focus owner's active option. The relation changes accessibility focus while
the CUI owner continues to receive keys and editing input.

Use a versioned Core setter and finalized-snapshot accessor. The existing
`controls` relationship identifies a ListBox. The target must be an enabled,
visible Option in that ListBox. A Group must contain its ListBox. The snapshot
reports the active option only while the owner has focus and all participants
are present and in the active focus scope. Frame-local IDs are cleared on
submission and compacted with semantics. Optional lazy storage uses the
context's resource budget. If the storage is unavailable, the palette and its
ordinary selection remain usable.

Publish the relation after the existing input reduction and callbacks. Reuse
the reported selected row's immediate source path or retained Item ID. Filtered,
disabled, omitted, clipped and not-yet-revealed options cannot be active. A
pending reveal can publish the relation when its row is laid out. There is no
new activation, input routing or callback. No by-value public struct changes.

Use the native AccessKit active-descendant property. The pinned consumer
already derives the accessibility focus from that property. Keep the keyboard
focus ID submitted to AccessKit unchanged. In the searchable WASM demo apply
the textbox relation to the actual focused browser input proxy and the mirror
node. Suppress the duplicate mirror textbox while that proxy is active. The
proxy continues to own transient browser input. It never writes the committed
query into its DOM value. Quick-action C palettes retain a Group owner, which
can expose the relation in a host with a corresponding DOM focus target.

Using selection alone leaves assistive technology without the focus relation.
Moving CUI focus onto individual options would change editing, key delivery and
the Tab sequence. A live-region echo would report duplicate speech for some
users and would leave the accessibility focus in the wrong place. Extending
`cui_semantic_details` would change the layout of public by-value records.

Verify Core source and target validation, clipping, focus and omission. Verify
keyboard and pointer movement, filtered and virtual results, and focus in the
immediate Command and retained C fixtures. Check the browser's focused proxy
and real accessibility tree, and the private Linux AT-SPI selection and focused
states. Physical screen-reader qualification remains separate.
