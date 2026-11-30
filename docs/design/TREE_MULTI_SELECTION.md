# Opt-in Tree multi-selection

The frozen example keeps an application-owned set of stable keys and toggles
membership when a row is invoked. It paints a checkbox in each row.
[Pinned Tree example](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/website/component/tree.md#multi-select-tree)

Add a bounded set backed by caller-supplied storage. Store unique nonzero keys
in numeric order for membership queries. Programmatic changes are silent.
Membership survives expansion, filtering and snapshot replacement, including
temporarily absent and disabled rows. The application can explicitly remove
obsolete keys. The context never owns the set or the array.

Use additive Base reduction and submission and a Styled presenter. Reuse the
existing Tree event loop so expansion, scrolling, context requests and
activation keep their normal timing. In multi-selection mode arrows and
typeahead move focus, and admitted mouse, touch, keyboard and accessibility
row invocations toggle that row. Branch controls continue to expand. Publish
each applied membership delta before its activation, with the same genuine
input evidence. A full set can reject an insertion while the row invocation
still occurs. Context requests leave the set alone. The result reports
applied membership changes, even if later input undoes them in the same
frame, alongside the existing expansion, activation and context results.

Publish multi-selectable Tree semantics and selected state on each row.
Styled rows draw a passive checkbox indicator. Focus and the accessible
action remain on the row. Base clients can use the same state to paint
their rows. Existing single-selection signatures, structs and results keep
their meanings.

A checkbox component embedded in every row would introduce competing
focus and input owners. A model-index bitset would tie selection to a
particular snapshot. A key set carries the same selection across filtering
and lazy updates without a second dispatch path.

Qualify pointer, touch, keyboard and accessibility, event ordering and
net-zero sequences, capacity, disabled and omitted rows, filtering,
snapshot changes, and compatibility with legacy tests. Expose a gallery
mode with visible indicators and a selected count. Retained C and language
builders continue to use their single-selection APIs in this slice.
