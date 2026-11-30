# Retained Command cancellation checkpoint

| Route | Ownership, action and timing | Payload and lifetime |
| --- | --- | --- |
| Immediate C | The application owns the editor, Command state and any host overlay. Empty-query Escape calls the legacy hook, then the typed observer during submission. The observer requests host dismissal. | Observers borrow their handler/userdata during submission. Cancellation carries keyboard evidence. The Command does not consume that Escape. |
| Retained C before this slice | Command owns its editor. Nonempty Escape clears it and uses the existing selection and query records. Empty-query Escape has no bridge handler. A Dialog can handle Escape on its own. | The bridge copies existing query, selection and activation records into its FIFO. A request to the Command's host is absent. |
| Opt-in retained C | The application enables or disables capture between steps. Command queues one typed request per admitted empty-query Escape. The application decides after step whether to close its host. | The wide collection poll copies source and frame-local index when present, with no text, pointers or user data. Queued requests keep their order and are skipped if the origin handle is removed. |
| Python, JavaScript, TypeScript, Go and Rust | Existing query, selection and Item confirmation APIs continue. | The language builders do not opt into retained cancel requests. |

## Contract

Use a dedicated REQUEST payload in the existing wide collection poll. It
has its own capability bit. Existing general polls skip it and the legacy
Command value category retains exactly its three reasons. The new setter
defaults off and does not change focus, query or the contents of the queue.
Disabling capture stops future requests. A full queue reports the normal
step capacity error, without closing the host or replaying the request.

Use the existing synchronous Styled cancel observer. The bridge copies its
evidence during submission, then the application reads the request after
step. Use the submitted palette as the origin. Preserve the observer's
eligibility and Escape consumption policy, including disabled, inert, absent
and authored slot scope behavior. A preceding Escape in the same frame can
clear a nonempty query. A subsequent admitted Escape sees that new empty value.

For a modal palette, configure the Dialog's existing no-Escape-dismiss flag.
A return from Command does not decide the host's outcome. The application can
keep it open, or schedule `CUI_BRIDGE_SURFACE_CANCELLED` on its Dialog. The
existing Dialog lifecycle then reports closure and restores trigger focus.

## Alternatives and verification

Putting a fourth reason in the existing Command category would surface the
new record to older clients that opted in only for known changes and Item
activation. Auto-closing a parent would couple Command to one host and remove
the application's decision point. Reuse the typed-only FIFO projection and
the current focus and input architecture.

Test admission, ordering and multiplicity, legacy projection, opt-out,
queue overflow, disabled and omitted Command, and a composed Dialog that
opens from a trigger and can reject or accept a request. Update the runnable
Reports workspace, docs and generated consumer metadata.
