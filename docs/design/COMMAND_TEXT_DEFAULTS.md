# Scoped text defaults in Command

The [pinned Command renderer](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/command/state.rs#L586-L624)
includes text style during row measurement and carries it into the virtual list.
Command already measures rows before submission in C. The search editor, built-in
result rows, group headings and empty message currently use fixed theme
proportions even inside a box that sets text defaults. Custom content can
already consult its enclosing box. This slice makes the built-in pieces follow
the same scoped font size and foreground conventions.

Use the existing public `cui_set_text_defaults` and retained
`cui_bridge_set_text_defaults_v1` setters. Keep public structures and functions
compatible. Resolve the parent defaults once for the current Command submission.
The requested logical size applies to the query, ordinary result labels,
headings and empty message. Scale the corresponding line boxes in the same
proportion as their theme defaults. Keep padding, icon sizes, scrollbar
thickness and width density independent. The search frame expands when the
requested line exceeds its normal space. Compute built-in row and heading
geometry before the virtual slice, with measured text extents as a minimum,
and keep continuous row offsets. The explicit empty viewport cap still applies.

Use the scoped foreground for the enabled query and ordinary result labels.
Preserve theme colors for selected or disabled items, headings, the placeholder,
empty state, icon marks and keycaps. Pass the resolved font to a custom measure
callback. Custom content and slots still own their render code and inherit
through their normal box ancestry. Existing labels, callback evidence, state
ownership, query policy, pointer geometry and event order remain in use.

Keep the search change private to Command's existing Input adapter. Pass the
resolved Input metrics to both the ordinary Input painter and the existing
query reducer. A local copy of the theme can supply the enabled text color.
Scaling the entire theme would change the compact and comfortable spacing and
the scrollbar. A second public style type would duplicate the existing scopes.
Adding fields to the by-value public text-defaults record would break its ABI.

Test default geometry, explicit inherited logical size and color, keyboard
selection colors, grouped and empty geometry, custom measure inputs, query caret
height and first-frame hit bounds. Exercise an actual retained Column that
changes its inherited defaults and activates a keyed result. Expose a playground
option in the WASM palette and check pointer and touch frame geometry. The
five language builders already expose the Column setter through the C provider.
Their wrappers keep the existing authoring API. Family, weight and independent
line-height authoring, and intrinsic-width measurement parity remain separate.

## Intrinsic-width evidence

The pinned source first measures at minimum content width, then discovers the
allocated width during prepaint and queues remeasurement when that width changes.
CUI also settles on a follow-up frame when a later intrinsic sibling determines
the width. Its provisional width comes from the palette fallback. Declared panes
resolve the allocation during submission and measure custom rows at that width.
[Width discovery](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/command/state.rs#L899-L930)
· [Remeasurement](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/command/state.rs#L457-L475)
