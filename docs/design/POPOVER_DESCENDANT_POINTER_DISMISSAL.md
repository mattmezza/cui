# Pointer dismissal with nested Popovers

| API | State and dispatch | Values and lifetime |
| --- | --- | --- |
| Base and Styled surfaces | The caller stores the surface state. Outside dismissal is decided synchronously during begin, before the parent registers its scope for the new frame. A decision policy can accept or reject. | Dismissal evidence is borrowed for the callback. The existing result reports the completed close. |
| Controlled immediate Popover | The owner supplies the open value. The reducer can request dismissal synchronously and the owner accepts or rejects it. | Keep the existing typed dismissal evidence and the same borrowing rules. |
| Retained Popover | The bridge submits the tree and can enqueue a typed request for owner acceptance. Automatic dismissal closes during the same step. | Queued records own their evidence. An accepted owner close still generates its separate completed-close record. Language builders keep their existing coverage of placement, focus and closing. |

A primary press in a descendant portal may be outside its ancestor's panel.
Use the press's previous-frame logical target to determine ownership before
treating that press as outside an open nonmodal Popover. An unrelated hit or
a press with no target still follows the existing outside policy. Keep
Escape, focus restoration, request evidence, result ordering and input
consumption unchanged. Apply the same rule to all current C entry points.

A union of visible rectangles would treat holes and obscured children as
owners. Deferring the parent reducer would change callback timing. The core
already records previous-frame scope ownership for interaction, so the
surface can query it without new platform types, public APIs or general event
propagation.

Reproduce an outlying child Button press in Base and Styled C and verify
its activation, Escape focus return and a genuine outside dismissal. In
retained C cover automatic and guarded parents and verify the latter
queues only the genuine outside request with its original pointer evidence.
