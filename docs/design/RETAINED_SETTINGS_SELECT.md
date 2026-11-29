# Retained Settings dropdown checkpoint

Audited at `3562e3d0`. Retained Settings currently supports Boolean, text and
numeric fields. A workspace preference such as a color scheme or tab width
also needs a single choice that participates in normal Settings reset.

| Route | Ownership and dispatch | Values and lifetime |
| --- | --- | --- |
| Immediate Settings dropdown | The caller owns the model, choices and bounded Menu workspace. The built-in reducer applies the selected ID. The synchronous legacy hook runs on Change and on a successful reset. The additive immediate handler observes applied edits or reset changes. | The immediate observer carries a typed choice ID plus the existing source evidence. Caller storage remains live throughout rendering. Reset callbacks and frame results keep their current order. |
| Ordinary retained Select | The node owns its selected Item handle, with silent owner setters. The Styled Select reducer applies selection and the bridge enqueues one aggregate Change. | The optional SELECTION view copies the final slot and generation. No separate Click is synthesized on an Item. Legacy polling copies the same selected handle. |
| Retained Settings | The node owns topology and built-in field models. The first successful submission freezes descriptors and captures defaults. The Settings callback queues field Change. | UI and explicit page resets retain existing descriptor order. An explicit reset preflights queue space and can publish a record for each field, even if a field was already at its default. |
| Language builders | Python, JS/TS, Go and Rust keep their supported Settings field and generic Select APIs. | The C dropdown composition needs its own builder schema and verification before wrappers can claim support. |

## Proposed contract

- Allow a Select as a direct Settings field and up to 64 leaf Item choices.
  Reuse its stable handles and `cui_bridge_set_selected` /
  `cui_bridge_get_selected`. The empty handle clears selection. The
  selected label and title follow the existing Settings checked Menu style.
  Owner selection can still point to a disabled Item, while a user action
  cannot select it. Use the existing Settings field-bounds query for the
  trigger. Existing topology, title and label freezing applies.
- Store the selected Item ID and bounded Menu workspace beside the existing
  copied Settings descriptors. Allocate only for mounted Select fields.
  The working choice resolves back to an existing child handle. Capture
  the initial selected Item or empty value alongside the other defaults.
  Keep the parent Settings state responsible for search, page selection and
  reset. A popup closes when its field or Settings owner is omitted, so it
  starts closed when that field next appears.
- Publish the existing retained SELECTION Change from the Select handle
  after an applied edit or on successful reset. The result is the selected
  Item or empty handle. Legacy and masked-out polls still get Change.
  The record is copied and follows the existing frame and capacity rules.
  No new reason, index, callback, activation, veto or platform policy is
  inferred from an aggregate field notification. Silent owner writes and
  observation of the selected handle leave the queue alone.
- Retain the Styled Settings reducer and current reset callback timing. The
  new adapter maps its synchronous callback to the existing FIFO. Removing
  the Settings owner frees its workspace and suppresses stale records.
  A topology edit under an initialized Settings stays rejected. No borrowed
  app userdata or reentrant teardown is added.

## Alternatives and delivery

A standalone Select in a sibling panel would miss search, page scope and
Reset. Rendering each branch with an ad hoc callback would implement
selection twice and diverge from the existing Settings Menu. Reuse the
built-in Settings descriptor and the retained Select event path. This does
not need a new public function or record, and ordinary Select and previously
allowed Settings fields keep their contracts.

1. Commit this checkpoint before production work.
2. Add the C adapter and a headless workspace example with keyboard and
   pointer selection and an explicit reset. Verify existing field behavior,
   copied handles, frozen topology, capacity, omission and teardown.
3. Update human docs, source metadata and generated skill and SDK resources
   for the C route. Record the binding and physical-platform boundaries.
