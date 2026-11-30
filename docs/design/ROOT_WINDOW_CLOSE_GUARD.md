# Native window-close guard checkpoint

The SDL_Renderer host currently handles a window manager close and SDL process
quit by terminating its poll or callback loop. Its portable window action
does the same for a client-supplied close control. Applications can intercept
a Dock tab's close proposal or a Dialog's dismissal, but an OS request ends
the workspace before it can show an unsaved-work confirmation.

## Existing boundaries

| Source | Current owner and result | Timing and lifetime |
| --- | --- | --- |
| SDL window manager close or process quit | SDL_Renderer adapter sets its terminal bit | During native event processing. There is no CUI component target or frame result. |
| CUI window host Close action | Adapter admits the synchronous action and sets that bit | The borrowed interface is valid while its adapter exists. Action success reports dispatch, not OS state. |
| Retained Dock close request | App owns tab removal. Opt-in request carries a copied panel handle | The retained queue is read after composition. The panel handle can become stale. |
| Retained Dialog close | App owns the confirmation decision. The Dialog reports its completed outcome | The app reads its completed result between steps. The window remains independently owned by its host. |

## Contract

Add an opt-in close guard on the owning SDL_Renderer host thread. Expose it
through portable, additive SDL adapter declarations and through the retained
C bridge. A Root node is optional. An accepted request remains synchronous
host state, independent of any widget event callback. The application may
open a composed Dialog and resolve the request from its normal run callback
or between manually stepped frames.

One window owns one pending request. A copy records a nonzero, monotonically
increasing window-local ID and the first cause (window manager, SDL quit,
or portable host Close). Reading is repeatable. Further close attempts are
coalesced while a decision is pending. Decline clears the request and leaves
the window live. Approve requests terminal shutdown. A stale ID leaves
state intact. Disabling is rejected while a request is pending. Exhausted
IDs leave the gate closed to further guarded close attempts. Enabling may
allocate one bounded record owned by the SDL window, preserving the default
constructor's allocation count and size. SDL frees the record with the window.
Recording, reading and resolving a request allocate no CUI storage and borrow
no data. The sequence remains valid across off/on cycles for that window.

A native event invalidates the UI when it first records a proposal. A
synchronous portable Close action runs on the owner and needs no extra event
queue. Its caller may inspect the slot in the same iteration. The SDL callback
loop exits after the current callback returns when a request has been approved.
The retained app leaves composition before resolution and the run loop releases
the native window through its ordinary quit path. Manual apps close on approval
and retain normal ownership of destroy. Teardown discards pending requests.
This records only inputs the adapter receives. It does not promise interception
of forced termination or coordination across windows for process-global quit.

The passive record is a typed request, distinct from approval, input
consumption, completed surface notifications, and default handling for any
other events. Native causes supply no component ID, frame index, input-device
metadata, or pointer evidence. Neither the per-frame result nor the retained
component queue changes. The feature defaults off. Headless bridge providers
report backend unavailable. Existing foreign builders, portable window host
ABI, and other platform adapters remain unchanged.

## Alternatives and implementation slices

- A synchronous veto callback would make an asynchronous user decision hard
  to express and add native callback ownership and reentry. The adapter can
  keep one request without invoking app code in the SDL event dispatcher.
- The existing component queue has bounded capacity and a live node target.
  A per-window slot remains inspectable even if the ordinary queue fills or
  the app uses a different root layout. A sticky record is sufficient since
  every unresolved close attempt asks for the same decision.
- A new generalized lifecycle dispatcher would change input and host
  architecture for a single window operation. This slice fits the existing
  SDL polling and callback loops.

Commit this checkpoint first. Implement the SDL guard and retained C facade
in a compatible slice. Exercise the unguarded path, request coalescing,
decline and retry, stale IDs, ordinary queue isolation, and both run modes.
Update the retained workspace example, Root guide, generated SDK source and
agent skill. Leave foreign wrappers, platform-specific application quit
policy, and physical hardware verification for separate slices.
