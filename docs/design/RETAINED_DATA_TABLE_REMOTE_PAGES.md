# Retained DataTable page transactions

The existing retained DataTable publishes a copied near-end observation.
The legacy paging example then owns request identity and supplies an entire
combined keyed matrix on completion. Keep that path available. Add an opt-in
transaction for app-owned remote or local page sources.

- Configure the existing load-more threshold on a bound keyed table. Claim
  its next observation on the owner thread after a successful step. Return the
  viewport observation with a nonzero process-unique request ID. A claimed
  request suppresses additional demand on that table until it is settled.
  An unsuccessful claim leaves its output unchanged.
- On the owner thread, append a successful page with its request ID, current
  column count, new keys and row-major cells. CUI validates and copies the
  page. It preserves existing headers, cells, layout, keyed selection, scroll
  anchor and sort indicators. New keys must be distinct from every live key
  and from one another. Normal limits and app-wide capacity rules apply.
  A failed append preserves the model, paging policy and claim.
- A response with zero rows can finish pagination. A non-final page must
  include at least one new row. Final success disables paging. Non-final
  success rearms the viewport check with the existing threshold.
- Cancellation consumes the matching ID. Choose whether to rearm for a retry
  or disable demand. A successful data replacement, changed load-more policy
  or node removal invalidates the claim. A temporary loading or disabled
  state only suppresses demand. The app owns transport cancellation and any
  server cursor or sort key. Apply distinct query/sort results by replacing
  the keyed matrix, which also invalidates outstanding work.
- The existing poll and the new claim both consume the same viewport edge.
  Keep one application dispatch path. No implicit callbacks, network calls or
  event consumption occur. Requests and completions can be copied by value.
  Worker-owned input must stay valid through the owner-thread completion call.
  Claimed requests emit no new event and do not block selection during fetches.

Use a monotonic 64-bit ID shared by bridge instances, reserved only at claim
time. Exhaustion leaves the observation intact and returns CAPACITY. A claim
lives in the existing retained table allocation. Reuse the transactional keyed
replacement builder to copy old owned rows and pack the new page directly.
This keeps peak allocation equivalent to the existing snapshot replacement,
without constructing caller-style arrays for the old rows.

A callback during composition would introduce reentrancy and thread-lifetime
requirements. Passing a service cursor through the component would bind paging
to one transport. App-side tickets remain suitable when using the legacy poll.
This API provides one bounded claim and transactional append in retained C.
Higher-level binding helpers and a sparse remote row cache are separate work.

Verify foreign and stale receipts, failed append rollback, retry, final empty
page, existing keyed selection and viewport state, and coexistence with the
legacy observation. Keep app transports out of core and exercise the authored
example with deterministic offline responses.
