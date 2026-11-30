# Retained Tree item content

The file Tree can show a file icon, a type badge or secondary text beside
the name. The existing Styled presentation already clips passive row content
and supplies the selected, disabled and focused state. Retained Tree needs
that presentation for individual Items, alongside plain rows.

| Route | State ownership and value | Input and timing | Content lifetime |
| --- | --- | --- | --- |
| Base C | The owner provides the model, expansion storage, state and selection | Reducers update the supplied state and call synchronous typed observers before semantic submission | The caller owns all model arrays and borrowed labels |
| Styled C | Same state as Base C | The same reducers run before painting. The existing presentation is called for each submitted row, including overscan | Row info, callback and userdata are borrowed during submission |
| Existing retained Tree | The bridge owns authored Items, the derived model, expansion and selection | The step records net selection and expansion, exact membership changes when applicable, and opted-in context requests and activations. The owner drains the existing queue after step | Generation-checked Item handles and copied records retain their current lifetimes |
| Retained Tree with content | The Item owns one passive Row of ordinary bridge nodes. Original Item text remains its accessible name and search and typeahead input | The same reducers, semantics, expansion toggle, focus and event queue apply. Decorations handle no input and publish no accessible targets | Create and remove on the owner thread between steps. The bridge owns the Row and descendants. Remove the Row to restore the built-in label |
| Python, JavaScript, TypeScript, Go and Rust | Existing native provider and builder support | Existing typed records retain their wire layouts and behavior | The language builders omit custom Tree row authoring |

Tree uses a flat retained list for logical branch structure. The decorative Row
uses bridge node capacity independently of the Item limit and never joins that
list. Logical child insertion and depth validation remain unchanged. Removing
an Item frees its decoration. Filtering, branch collapse and viewport clipping
apply to the Item and its content together. Painting follows the existing row
height, order, indentation and scrollbar geometry. The slot inherits the row
foreground for Labels unless the owner supplies a text color. Tree still
publishes busy state for an expanded loading branch. A custom row owns its
visible loading presentation.

A global callback that redraws every plain label would also change the geometry
of plain rows and duplicate Tree's existing loading paint. Extending the
public by-value presentation struct would change its C ABI. Instead, the
shared Styled painter takes an internal per-row predicate for the retained
path and preserves the exact default branch. The bridge reuses the existing
Base reducers and queues, with the shared Styled painter after reduction.
This adds no dispatch phase and makes no change to value acceptance, input
consumption, propagation, defaults or reentrancy.

Implement the C factory and its generation-checked lifetime first. Use the
file explorer to show a branch beside a decorated file, and verify plain and
decorated rows in a mixed Tree. Check pointer, keyboard and accessibility
actions, context and multiple selection, loading, filtering, clipping and
removal. Keep the public guide, binding omissions and generated consumers in
the same production slice.
