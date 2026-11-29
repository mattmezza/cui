# Retained DataTable Select cell checkpoint

| Existing path | Ownership, events and lifetime |
| --- | --- |
| Direct Styled Select | Caller retains the selected ID and popup state. The observer runs synchronously after each applied option selection. The legacy result reports the net selection at return. Item descriptors are borrowed during submission. |
| Retained Select | The bridge owns the option Items and selected handle. Pointer, keyboard and accessibility use native Select. The bridge copies the final change to the shared FIFO during submission. Opt-in SELECTION reports the selected handle. No per-option callback is retained. |
| Retained keyed DataTable cells | A cell address owns one passive slot or live Button, Boolean or Input. Row keys and source columns survive sorting. Controls suspend in clipped or unavailable cells and keep owned values. An embedded control has its own events, independent of table selection. |
| Language builders and gallery | Existing Select and DataTable are supported. The new keyed cell authoring API will be retained C only. The WASM gallery currently uses direct C for its examples. |

## Proposed contract

An additive checked factory reserves an existing keyed body cell and
returns an ordinary retained Select, initially XS. It accepts only direct
leaf Item options. These share the existing option limit. The cell key is
the accessible name. Use the usual text/placeholder, disabled and selected
setters. The current and prior option identities are stable CUI IDs. Owner
writes are silent, and choosing an option uses the existing copied Select
CHANGE and opt-in SELECTION payload. The event origin is the Select;
applications can resolve the live row key and source column through the
existing cell-address API. No extra table CHANGE is synthesized.

The trigger fills the padded region and submits when it fits within the
visible body pane. The native popup is a detached portal constrained to the
window, and it can extend beyond the pane. Keep focus on native Select
targets and keep the matrix's accessible cell label. Apply disabled state
from the table, column, row and field. An omitted trigger loses its popup,
including on clipping, loading, removal of the row from the model, or
omission of the table. Preserve the selection. Do not restore focus to an
omitted trigger. Reappearance stays closed. A removed node and its options
use existing stale-handle and queue rules.

Reuse Styled Select and the existing retained queue. Keep the sized
trigger seam private and preserve immediate and ordinary retained Select
behavior. We considered drawing options inside the cell and pairing a
cell Button with a caller-owned popup. A native portal better preserves
existing Select keyboard, selection and accessibility behavior without
duplicating the option model or introducing a new dispatcher.

Verify keyed refresh, geometry and portal hit testing, exact selection
origin and address, unchanged table selection, keyboard and accessibility
input, disable and suspension, reopening, invalid topology and capacity.
Extend the runnable retained C inbox. Use the repository's private-display
test runner.
