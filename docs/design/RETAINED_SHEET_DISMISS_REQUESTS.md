# Retained Sheet dismissal checkpoint

Audited at `2e90788e`. A retained Sheet is useful for editing application
settings in place. A Sheet with a draft can currently disable Escape,
outside dismissal and the built-in Close, but it cannot intercept these
actions and ask the owner what to do with the draft.

| Surface | State, input and results | Callbacks, timing and ownership |
| --- | --- | --- |
| Immediate Base Sheet | The application owns the surface. The reducer offers synchronous result-only `decide` for eligible Close, Escape and modal outside press. A no-motion close completes immediately. An animated close retains an exit state until a later frame. | The application-provided decision is called before mutation. The existing completion hook runs after closing and restoring focus. The surface records completion until it is read. Its existing callback lifetime stays intact. |
| Styled Sheet and Styled Root | The same model and reducer support styled and inset panels, a custom Header, and modal or nonmodal input. Root owns its mounted surface and borrows its composition descriptors for submission. | Composed Header and Footer child controls retain their independent typing and activation. The legacy decision and completion calls keep Base timing. |
| Retained C Sheet | The bridge owns the model. The built-in Close, Escape and modal outside press can close it. `set_open(sheet, 0)` schedules an owner close. Reopening can reverse an animation. | An ordinary SURFACE Close is copied after completion into the shared bounded FIFO. It contains the result and completion frame. Header and Footer Buttons report their own ordinary Clicks. |
| Adjacent retained surfaces | Dialog, AlertDialog and Popover can opt into dismissal proposals without applying them. | The owner reads the shared queue after step and explicitly decides whether to close. No retained app callback runs in the reducer. |

## Proposed contract

- Add a dismissal-request bit to the existing copied retained Sheet config.
  Keep configuration restricted to a closed Sheet. Route the opt-in through
  the shared surface reducer before mutation, with a private submission-local
  observer. For admitted built-in Close, Escape and modal outside press,
  queue one typed-only request per eligible input in reducer order and keep
  the Sheet open. The private observer borrows only the live bridge node
  while reducing. Disabled contexts and rejected inputs produce no request.
- Use a new Sheet-only wide capability and payload tag on the same FIFO.
  Snapshot the proposed result, cause, frame and owner handle. Use the existing
  source and frame-local index presence flags. Include pointer, keyboard or
  accessibility source when the reducer has the corresponding event.
  Ordinary, narrow and unnegotiated polls consume and skip requests.
  Allocation stays bounded by the original queue. Overflow keeps its prefix
  and leaves the Sheet open. Removal withdraws unread requests.
- Provide `cui_bridge_sheet_close_v1` for an explicit result on an open Sheet,
  configured or legacy. Schedule at most one pending result, with the last
  scheduling call winning. A closing or closed Sheet rejects this setter.
  The existing `set_open(sheet, 0)` behavior stays available. Owner closes
  bypass the guard. An ordinary Close still reports completion after any
  exit motion, with no inferred input evidence. Reversal continues to
  cancel pending exit completion under the existing Sheet behavior.
- Preserve the current routing and consumption policy, including backdrop
  blocking for modal Sheets and workspace pointer input for nonmodal ones.
  Focus remains where existing input rules leave it until a close completes.
  Rejection does not imply consumption or prevention of platform defaults.
  Named Footer Buttons remain ordinary child controls. Use their Clicks to
  save or discard and schedule the result; the bridge does not infer policies
  from labels or auto-close after a Click.
- The app polls synchronously on the owner thread between steps. Reading the
  record does not dispatch callbacks or change the Sheet. Requests are plain
  copied values. Applications correlate deferred decisions with the current
  draft. There are no new reentrant operations, subscriptions, retained
  userdata, synthetic removal events, or context destruction contracts.

## Alternatives and delivery

A completion hook is too late to preserve the draft. The existing result-only
immediate decision hook cannot distinguish an Escape from outside input or
preserve the real input index. Forward the existing private typed evidence
through Styled Sheet composition instead. A dedicated queue would split the
order of Sheet requests and existing child Clicks. Reusing the Dialog tag
would violate its documented owner allowlist. The new Sheet category shares
the existing record layout and FIFO without changing default behavior.

1. Commit this checkpoint before production changes.
2. Implement the retained C guard and explicit setter. Verify modal and
   nonmodal admission, source evidence, repeated requests, queue capacity,
   focus, owner animation completion and cancellation, and legacy traces.
3. Extend the runnable drawer example, C and agent guides, and generated SDKs.
   Python, JS/TS, Go and Rust still use existing Sheet controls and completed
   Close. Their guard builders and explicit result setters are outside this C
   slice. Physical assistive-technology and hardware acceptance remain open.
