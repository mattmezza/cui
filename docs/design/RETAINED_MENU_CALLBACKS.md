# Retained Menu callback checkpoint

Audited at `eb27cd08`. This extends the existing typed, copied command record
to opt-in builder dispatch on Menu and DropdownButton. The retained producers,
bounded queue, state model and C ABI stay as documented in
[Retained Menu command notifications](RETAINED_MENU_COMMAND_NOTIFICATIONS.md).

| Surface | State, result and current payload | Timing and lifetime |
| --- | --- | --- |
| Simple Menu in immediate C | The application owns its command result and popup state. A command observer receives an activation for each eligible command. The legacy result retains the aggregate outcome. | The observer runs at the existing reducer seam with submission-borrowed handler/user and a pointer-free payload. |
| DropdownButton in immediate C | Primary button activation and menu command activation are distinct. Its legacy result reports both fields. The caller supplies the command output and owns the retained popup and button state. | Existing synchronous observers and results preserve primary and menu ordering and the reducer's close policy. |
| Menu and DropdownButton in retained C | The bridge owns control and popup state. An activating step enqueues one aggregate command on the Menu or DropdownButton, with the last matching Item and available input evidence. The command's legacy snapshot is CHANGE. DropdownButton's primary Click has its own record when present. | The step copies identities and evidence. The shared FIFO can project the command to typed ACTIVATE or legacy CHANGE without changing its position. Removing the owner invalidates pending records; removing an Item preserves its historical handle. |
| Python, JS/TS, Go and Rust at the checkpoint | All five language builders offer manual typed polls and ordinary native-backed change handlers. The command snapshot contains the control, Item handle, frame, optional live Item and available evidence. | Manual polls consume one shared queue and invoke no handlers. Legacy callbacks run after step. Binding-owned copies can outlive dispatch; live references can become stale. |

## Proposed callback contract

Register on the Menu or DropdownButton owner. Use `on_menu_command` in
Python and JS/TS, `OnMenuCommand` in Go and `on_menu_command` in Rust.
Keep each binding's callback registration, clear and error conventions.
Dispatch the same typed Menu command payload as its manual poll. A matching
typed handler has priority over the owner's legacy `on_change` for that
command record. Detached registration is checked during mount before nodes
are created. Mounted or Rust registration checks the exact capability
before mutating handler storage. Legacy delivery remains available on
older providers.

Keep the existing aggregate multiplicity. Reopening and running the same
command in a later step can produce another record. Navigation, programmatic
selection, disabled interaction and unrelated changes do not invoke command
handlers. The primary DropdownButton action uses its existing Click handler.
The command is a notification of accepted activation. Handler returns do not
affect acceptance, input consumption, propagation, platform defaults or the
already-applied close policy. The API has no new input phase or context-level
dispatch.

Select negotiated categories at the start of the existing drain. The current
handler is consulted for each queued record in those categories. A category
enabled inside a callback starts on the next drain. If a negotiated command
has no typed handler, use its copied legacy CHANGE. Leave existing manual
poll results and dispatch counts intact. The app should choose one drain
path for each side effect. Preserve the ordinary text capacity on the
Menu-only dispatch path and any existing bounds for other enabled paths.

Builders retain handlers and their captures until cleared, the origin is
removed or the app shuts down. Snapshot lifetimes match each binding's
existing Dialog and manual Menu conventions. Rust handlers borrow snapshots
for the duration of the call and can clone them. Python, JS/TS and Go can
apply an independent UI change within their existing post-step callback
contract. Rust uses captured state and its existing after-frame App access.
No new recursive dispatch or destruction during native submission is
supported. Retained C keeps manual polling and the native runner's existing
after-frame hook.

## Alternatives and delivery

Changing the legacy event to Click would reroute existing applications.
Invoking two handlers for a record would repeat application side effects.
A second queue would change FIFO order and the overflow policy. Installing
a synchronous binding callback in the reducers would change lifetime and
reentrancy. The proposed opt-in dispatch preserves queue production and
reuses the existing typed decoder and capability probes.

1. **Implemented.** Python registers typed Menu handlers and provides a runnable Export
   workspace. Verify keyboard and pointer commands, legacy primary Click,
   repeated activation and silent programmatic/disabled paths, manual drains,
   callback replacement and shutdown, and an older provider. Run alongside
   Dialog, Input Submit and ButtonGroup dispatch tests.
2. **Implemented.** JS/TS adds the same behavior and typed declarations.
   Headless tests verify negotiated masks, callback counts, both DropdownButton
   records, removal and disposal, and older providers. The Menu-only view
   preserves the ordinary text-buffer limit.
3. **Implemented.** Go and Rust use the existing typed poll in the same
   post-step dispatch. Headless tests exercise bundled, current shared and
   older providers. The split-button examples use callbacks in both modes.

[Python](../BRIDGE_VALUE_NOTIFICATIONS.md#handle-commands-in-python) and
[JavaScript/TypeScript](../BRIDGE_VALUE_NOTIFICATIONS.md#handle-commands-in-javascript-or-typescript),
[Go and Rust](../BRIDGE_VALUE_NOTIFICATIONS.md#handle-commands-in-go-or-rust)
support manual polling and post-step typed callbacks. Retained C supports
manual polling. Immediate C provides synchronous per-invocation observers.
Native accessibility and physical host acceptance retain their existing
verification scopes.
