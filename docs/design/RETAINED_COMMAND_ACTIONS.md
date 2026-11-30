# Retained Command actions checkpoint

## Existing coverage

| Path | Identity and lifetime |
| --- | --- |
| Immediate C | The optional app adapter borrows identity and keymap hooks for one call and dispatches a copyable action ID at the old synchronous action boundary. The default row resolves palette focus before the global binding. |
| Retained C | A grouped or flat Item has a stable generational handle. Its selection path can change with grouping or search. The bridge queues one legacy Click with an optional typed Command activation. Existing queue checks cover input causes, order, capacity, and removed Items. |
| Language builders | Python, JS, TS, Go and Rust currently expose the same Item activation through the standard Command poll and callbacks; they author flat items. |

## Proposed additive contract

An opt-in retained action setter copies a nonzero app action ID and an optional
single, already-resolved, strictly valid Kbd stroke into the Item. The owner
updates these snapshots between steps, using the same keymap as the rest of the
application. The bridge borrows caller input only during the setter. No callback
or key storage survives the call. Clearing the configuration restores the
ordinary legacy Item contract. Disablement and busy behavior remain unchanged.
Custom result content keeps its own hint presentation. Removing a node or
destroying the bridge releases the optional copied configuration.

The current Click is still the only queued record. When given a stable action
ID the record additionally captures it at confirmation time. A negotiated V2
collection payload exposes the snapshot with the original typed confirmation
evidence. The old typed Command value poll and unnegotiated polls keep their
original views. Updating or clearing the item's action after a step cannot
rewrite pending events. Removed Item handles and queue-capacity failure keep
existing FIFO semantics. Applications should run each effect through one poll
or callback path. The app owns actual shortcut registration, keymap precedence
and dispatch. There is no synchronous app code in the retained bridge step.

An in-step keymap callback could reuse the immediate API directly but would
introduce retained userdata lifetime and reentrant teardown in a bridge built
around post-step calls. Querying an action ID from live Item state after polling
would allow a rebind to rewrite an older activation. Keeping the ID on the
queued legacy Click preserves the existing ordering and allows the owner's
effect to run safely after the step. The existing Kbd presenter will render the
copied stroke, preserving its UTF-8 and formatting contract.

## Acceptance

Check default and custom rows, Unicode and failed transactional updates, owner
copies, later rebinding, grouped and flat source identities, disabled/omitted
Items, data attached to pointer, keyboard and accessibility activation,
capacity retry, stale-handle filtering and old poll projections. Exercise the
C workspace example from the headless bridge. The five language authoring APIs
remain separate, with existing command notification behavior preserved.
