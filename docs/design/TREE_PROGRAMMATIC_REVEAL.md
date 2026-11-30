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

## Retained C and the gallery

Retained C queues one reveal per Tree. Accept a live handle for an Item
authored by that Tree and store its generation. A later valid request
replaces it. Apply the request once after rebuilding a valid snapshot and
applying the current filter, before input reduction. If the Tree is absent
from the frame or snapshot preparation fails, keep the request pending. If
the Item was removed or the active projection cannot show it, consume the
request silently. Success here means the request was accepted for later
application. No notification or asynchronous completion record is added.

Reuse the immediate alignment and expansion logic against the Tree's actual
submission metrics. Copy any programmatic ancestor flags back to the authored
Items before reducing input so the observer baseline reflects the mutation.
User expansion and activation retain their existing order and evidence.
The request owns no external data and adds one fixed-size record per bridge
node. The five language builders omit this retained C extension.

The gallery offers a jump to a file deep in the local docs fixture. The
example owns the load request and waits for its matching snapshot, then calls
the same immediate API. Search and selection remain under their usual
application controls. Desktop and touch tests qualify the centered row,
selection preservation, lazy loading, and the filtered-out outcome.
