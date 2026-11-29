# TextView link event checkpoint

The existing [component event contract](COMPONENT_EVENTS_CONTRACT.md) and
[coverage matrix](COMPONENT_EVENTS_REMAINING.md) apply. This checkpoint covers
immediate C TextView links, including linked images and wrapped fragments.

| Interaction | Ownership and current delivery | Payload and lifetime |
| --- | --- | --- |
| Link activation | A rendered fragment accepts Core activation. The immediate view runs the per-fragment callback in submission order. The raw secondary route matches press and release against the fragment. The callback precedes consumption. | Decoded URI and original frame event are borrowed for the call. Link userdata is borrowed for submission. |
| Host navigation | The fallback host service runs only when no legacy link callback is registered and the activation uses the existing primary route. It consumes the input even when the host returns false. | URI and userdata follow the same borrowing rules. A return value describes the host call. |
| Selection | Caller-owned document state keeps range and selection. The shared manager can own a range across several documents. Legacy selection and copy results remain the supported read APIs. | Ranges are values. Selected text refers to the document workspace. |
| Reveal | Explicit requests persist in the caller-owned state. A scrolling view updates its offset. Fit calls the host hook before clearing the request, including inert and layout-only submissions. | Window rectangle is passed by value. Host userdata is borrowed for submission. |

## Proposed contract

Add `cui_text_view_with_link_events` with a typed observer and userdata
borrowed during submission. The convenience entry point and all existing
public layouts stay intact. The observation is activation, with a mount ID,
fragment ID, source URI byte range, and decoded URI. Byte ranges are tied to
the document revision. The URI and callback record are borrowed for the
call. A deferred consumer copies metadata by value and uses the checked UTF-8
copy helper with its own fixed-capacity storage. The view keeps its existing
bounded URI decode buffer.

Run the legacy hook or host service and its existing consumption before the
observer. Build accepted Core evidence before running application hooks.
Preserve the supplied raw event address, callback timing and routing for
existing consumers. Keyboard, pointer and accessibility observations carry the
accepted Core snapshot where available. Raw secondary activation carries the
release sample, frame and index. It provides no Core activation snapshot or
cross-device capture guarantee. An observer by itself leaves consumption to
the application. Activation offers no value request, veto or host navigation
guarantee. Bool submission results stay independent from dispatch and
navigation.

Keep existing per-fragment order. Multiple accepted events for one fragment
are delivered in input order. Reduce secondary events against the submitted
fragment from the same initial capture state for each link, so another
secondary down, an unmatched up or cancellation invalidates an earlier press.
A capture is carried into the next submission only for a surviving link.
Document changes clear it. Disabled, inert, layout-only and modal-blocked
submissions dispatch no activation. Omission breaks capture when the view
returns. Owner state updates are synchronous. Schedule document replacement,
omission, teardown and recursive UI operations beyond the active submission.

## Alternatives and delivery

Extending the options struct changes its public by-value ABI. A separate
entry point preserves that ABI. A generic raw input callback would lose the
link identity and require consumers to reconstruct activation. A retained
queue would require owned variable-length data and change callback timing.
Selection and reveal retain their typed, independent ownership rules.

The implementation slice pairs the C observer and secondary cancellation
with native and gallery regressions, exact header metadata, guides and
generated resources. The WASM gallery can demonstrate the C entry point.
This slice defines no retained bridge, Python, JavaScript, TypeScript, Go or
Rust observer. Existing binding allowlists remain authoritative.
