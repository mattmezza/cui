# Programmatic Tree reveal

The pinned Tree has a keyed reveal operation that opens ancestors before
requesting scroll alignment. CUI currently reveals the focused row during
keyboard and accessibility navigation. Applications that jump to an entry
after finding it elsewhere need a separate operation.
[Pinned Tree implementation](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/base/src/tree.rs#L246-L296)

Add an immediate C operation that accepts the existing model and state, a
stable row key and the same options passed to the Tree. Align the row to the
nearest edge as needed, the top, the center or the bottom. Clamp to the actual
scroll range. The operation accepts a disabled row because revealing only
controls the viewport. For nearest alignment of an oversized row, keep the
offset if the viewport is already inside that row.

Opt in to opening collapsed ancestors. A missing key, a filtered-out row or
a collapsed path without this opt-in fails with the viewport and expansion
unchanged. A filter may already project some ancestors open. Leave their
stored expansion alone. A reveal of a loaded row writes the minimum necessary
stored expansion, projects once and allocates no storage. A successful call
can leave scroll unchanged. Applications load missing children before revealing
them.

Apply the mutation on the UI thread before Tree submission. Programmatic
reveal is silent, like the immediate selection and expansion setters. No
focus, selection, typeahead or input routing changes. Frame results and
typed callbacks remain driven by actual input and do not replay the reveal.
Existing types and signatures stay valid.

Accepting a visible ordinal would expose filtering and expansion order at
the call site. Assigning scroll directly makes callers reproduce the Tree's
metrics and projection. Dispatching synthetic row input would move focus
or selection and misreport the source. A keyed operation reuses the model
and keeps the programmatic mutation explicit.

Qualify immediate C first with headless model tests and existing platform-free
Base and Styled Tree regression tests. Retained C needs a separate handle-based
entry point that resolves after snapshot preparation. The five language
builders have no reveal setter in this slice.
