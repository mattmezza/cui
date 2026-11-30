# Retained Tree context requests

Checkpoint at `dae9b9b6`. See [immediate Tree context requests](TREE_CONTEXT_EVENTS_SLICE.md)
and [retained Tree notifications](RETAINED_TREE_NOTIFICATIONS.md) for the
contracts this slice extends.

| Interaction | State and result | Timing and payload ownership |
| --- | --- | --- |
| Secondary press, Menu, Shift+F10 | Immediate Tree consumes the eligible input and identifies the row. The app owns its menu. A request leaves selection, expansion and focus alone. | The synchronous callback receives a borrowed, pointer-free record. Immediate callers can copy it or use the frame result. |
| Selection and expansion | The retained builder owns the final selected and expanded Items. | Selection is queued first, followed by net expansion in Item preorder. Their typed snapshots and legacy Change views share the same FIFO. |
| Invocation | Optional repeated activation, including on the selected Item. | Item Clicks follow those net changes in observation order. Copyable metadata identifies the Tree and available input evidence. |
| Current retained context behavior | The retained builder uses `cui_tree_events` and has no context producer. | No retained Request or legacy Click results from the shortcuts. |

## Proposed compatible slice

- Add an opt-in retained Tree setter. On enable, reuse the immediate Tree
  reducer and context admission. Supply Menu and F10 through the bridge's
  existing portable input injection API with additive key values.
- Deliver a typed-only Request via the existing wide collection FIFO. The live
  Item is the origin. The copied payload identifies the owner Tree and input
  source, with the frame-local index, actual keyboard key or pointer type,
  modifiers, and optional anchor point. The keyboard anchor is the left edge
  of the row's lower boundary. Preserve the notification ABI on platforms
  where the existing union is only 20 bytes. Use the existing low four
  modifier bits plus high presence/source flags in the context record.
  Immediate C remains the route for a complete rectangle, pointer IDs and
  click count.
- Preserve retained notification ordering. Net changes lead, and queued
  Requests and Item Clicks follow in reducer observation order. Bounded scratch
  for Requests is lazy, per app, and reused between Tree submissions. Old
  consumers skip the Request records. Capacity retains the admitted prefix
  and returns the existing Step error. That error leaves input consumption and
  applied state intact. Setup errors leave the previous setting intact.
- Copy scalar evidence during reduction. No foreign handler runs in Step, and
  delivery uses the existing owner-thread, removal and shutdown rules. Removing
  the origin Item prunes the unread record. Disabling capture preserves already
  queued records. Snapshot handles can become stale after polling. Use one
  consumer for the shared queue and act only after Step returns.

Separate hit-testing or a second scan would diverge from ordered Tree input and
focus. A separate queue would lose ordering with Item Clicks. A retained popup
would impose menu state on applications that need only the row request. The
wide poll keeps this additive without changing the existing ABI or routing.

## Coverage and verification

Implement retained C and keep the immediate C and WASM gallery entry points.
Existing Python, JS/TS, Go and Rust Tree change and invocation support stays
available. This C slice adds no foreign-language wrapper for Requests. Long
press and a dedicated accessibility action remain open. App-owned controls can
provide an explicit accessible and touch alternative.

Exercise actual routed secondary and keyboard input, same-step mixed ordering,
default-off and disabled behavior, bounded prefix, stale/reused handles, legacy
polls, copies and repeated requests. Check the frozen notification layout and
retain the existing Tree transition, invocation and accessibility regressions.
