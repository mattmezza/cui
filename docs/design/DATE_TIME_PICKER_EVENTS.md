# DateTime applied change observer

The [shared event contract](COMPONENT_EVENTS_CONTRACT.md) governs this additive
immediate C API. The [picker reducer](../../src/base/cui_date_time_picker.c) applies
owner synchronization and configuration before reducing the Calendar, TimeField,
and actions. Its existing result separates entry-to-return storage changes,
accepted source changes, action activation, and same-day confirmation.

| Existing result | Meaning | New callback behavior |
| --- | --- | --- |
| `value_changed` | Final storage differs from the value supplied at entry | Configuration changes and time retained without a date stay silent. |
| `source_change` | At least one accepted source change survived the component's phase rules | Same-value actions and net-zero batches stay silent. |
| `confirmed` | Calendar accepted the same date again and closed | Confirmation remains available through the result. |

`cui_base_date_time_picker_events` and `cui_date_time_picker_events` append a
borrowed handler and return the original result plus a callback count. The shared
reducer copies the baseline after assignment, default and precision maintenance,
before input processing. Notify once when an accepted source change leaves a
different civil selection. Two absent dates mean no selection even when retained
time differs. A transition from/to an absent date carries the actual retained time
in its copied snapshot so the payload matches `cui_date_time_value`.

Comparing only the entry and final times would report a default update as user
input when an identical preset is accepted in the same submission. Using only
`source_change` would report repeated presets and clear on an empty picker.
Replaying reduction would change event consumption, navigation and focus order.
Capture the post-maintenance baseline in the existing reduction instead.

The handler runs synchronously after Base trigger semantics or Styled popup
composition. Its pointer-free CHANGE record reports the trigger and local frame.
The aggregate has UNKNOWN origin, with no event index, cause or activation
evidence. The original APIs and their mutation, result and input-routing behavior
keep the same code paths. The observer consumes no input and retains no resources.
Base callers still lay out and submit their popup after the function returns.
Handlers can update separate owner state and copy the payload. Active picker
state, labels and context remain borrowed and teardown follows frame consumption.

Acceptance covers pointer/keyboard/accessibility-driven edits, actual mixed
normalization and input, identical presets, batched net-zero, empty retained
time, clear, confirmation, owner sync, disabled and omitted work, synchronous
semantics and copy lifetime. Validate old and new C paths and the WASM DateTime
story. The retained C and foreign builders retain their existing single-date
notifications. Confirmation, popup lifecycle and date-time ranges remain
separate contracts.

## Verification

- The isolated Linux runner passed 14 focused checks, including legacy pickers,
  standalone and umbrella DateTime distributions, and generated resource checks.
- WASI ran both picker suites with 706 Base and 760 Styled assertions.
- Headless Chromium verified DateTime and date-only actions with mouse and touch
  emulation. Both gallery examples were copied and built as C11.
- All 20 agent skill tests passed. Physical input and assistive technology
  remain outside this slice's verification.
