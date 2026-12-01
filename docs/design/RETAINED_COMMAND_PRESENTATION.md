# Retained Command presentation checkpoint

## Current coverage

| C path | Query and selection | Handlers and timing | Presentation |
| --- | --- | --- | --- |
| Immediate Styled | The app owns the edit model, rows and entry descriptors. Command rebuilds the visible result set and tracks selection. | Legacy and typed handlers run synchronously. Typed payloads are borrowed for the call. A confirm can dispatch an app action and then run confirmation observers. Empty-query Escape can request cancellation. | Search, local filtering and the border are independently configurable. |
| Retained builder | The app owns the Item roster and may write the Command query between steps. The bridge owns a bounded edit model, result workspace and selection. | The existing queue copies applicable query data, handles, action IDs and input evidence during composition. The app polls after step. Cancellation is an optional dismissal request. | Search, local filtering and the border are always on. Named slots can compose ordinary controls. |

The tests in `tests/unit/test_command.c`, `tests/unit/test_command_events.c`
and `tests/unit/test_bridge_command_notifications.c` exercise legacy and typed
ordering, keyboard navigation, result activation, copied action records, and
owner-managed dismissal. They cover default presentation and immediate C
options. The source reference also separates search, filtering and the frame.
[Reference options](https://raw.githubusercontent.com/longbridge/gpui-kit/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/command/command.rs#L103)

## Proposed slice

Add an owner-thread retained C setter for flags to hide search, disable local
filtering or remove the frame. Zero restores the existing defaults. Unknown
flags and non-Command nodes fail without changing state. An app can keep the
editor and provide its own results in response to the existing query record,
or use an editor-free list of quick actions. A hidden query remains readable
and writable. It has no effect on the list and emits no query or selection
record. A result that remains eligible keeps its selection across presentation
changes. A reconciliation caused by configuration is silent.

App-filtered result refreshes also need stable identity when a flat Item
changes position. On first opt-in, flat action rows start using the same
handle-derived identity as grouped rows. This persists after local filtering
returns. Apps that never opt in keep the legacy flat row IDs. Item removal
cannot redirect a previously targeted activation to the row that takes its place.

Search visibility swaps the input route between the textbox and the Command
group. Focus is handed over when the outgoing route owns focus and the new
route is enabled. Focus in a header/footer control or elsewhere is unaffected.
Keys addressed to the previous palette route cannot trigger the newly configured
palette. Hiding withdraws the textbox and its transient input state. Up/Down
and Enter continue to operate through the current route. Escape in a quick list
follows the existing empty-query dismissal policy, even if the hidden query
contains text. Capture still does not consume Escape or close the host.

Keep the query, selection, cancel and action payloads, ordering, and lifetime
rules. Configuration changes neither event acceptance nor propagation rules.
No new queue, callback or public type is needed. A private render policy can
synchronize retained presentation and focus without changing immediate callers.

Document the new C symbol with runnable workspace modes. Cover mode changes,
legacy defaults, silent owner updates, rejected settings, stale input, keyboard
and pointer actions, and slot focus headlessly. Keep the existing action-ID
dispatch and queue compatibility checks alongside them.

## Alternatives and binding coverage

A settings struct can carry more fields but these options are independent
Boolean flags. An app-side substitute using a List and an independent Input
would lose the existing Command result and cancellation contracts. A new action
dispatcher is unnecessary for this slice. Immediate synchronous dispatch and
retained after-step polling already support their respective ownership models.

C supplies the new setter in matching source, headers and rebuilt distributions.
Existing Python, JavaScript, TypeScript, Go and Rust builders retain their
default presentation and typed query and confirmation support. They omit the
new authoring flags for this slice. Shared-library consumers that load multiple
provider versions can probe the additive symbol.
