# Shared styling for retained ButtonGroup segments

Group-wide style makes it possible to author a segmented view selector once
and keep local refinements on exceptional Buttons. The immediate Styled
group already supports shared size, variant, compact and outline options.
The retained group supports axis and focus paint plus independent styles on
each Button.

| Existing surface | State and input | Paint and lifetime |
| --- | --- | --- |
| Immediate group | Caller-owned selection; synchronous controlled requests with request-scoped typed values. The caller may accept each request by updating its array. | The frame copies options and per-segment style callbacks for submission. The caller owns storage through the call. |
| Retained group | The group owns the live selection. A child Click precedes its applied group Change in the shared FIFO. The app polls owning copies after step. | Group axis and focus are copied scalars. Ordinary child variant, size, rounding, paint and shadows stay with the child. |
| Retained Button phase paint | Presentation has no event or value acceptance effect. | One bounded copied record per phase. NULL or an empty mask clears the phase. No callback userdata is retained. |

Add an optional, versioned retained C style record for a shared design size,
variant, compact and outline. A nonzero named size and explicitly enabled
variant override the child defaults during rendering. Compact and outline
combine with the existing Styled options. NULL restores each child's own
layout and variant. The existing axis and focus settings remain independent.

Add a group setter for the existing copied Button phase paint record.
For a phase, start with the group record and apply the child's authored
fields over it. Radius and corner values form one shape choice for
precedence. A child radius clears inherited explicit corners for that phase.
A child shadow field replaces the list, including an explicit empty list.
Use the existing phase order, instance replay, join masking and disabled
behavior. Any separate child root shadow override keeps its existing
precedence. The group setter affects each segment, including future children,
and leaves the group container semantics and slots alone.

Store one record per configured phase on the group and borrow both paint
records during synchronous composition. Do not clone all the records into
each child. Configure or clear between steps on the app owner thread. Errors
preserve prior configuration. Removal frees the retained style along with
the group. No change to selection, event evidence, timing or queue shape.
Presentation setters cause no events.

Applying the style by writing to every child would erase child authoring
and fail for children inserted after configuration. A per-phase palette
with different fields would duplicate the existing Button vocabulary.
Reusing the underlying joined group painter keeps immediate and retained
geometry and handling aligned. Group-shell decoration, wrapping, and
Button slots are independent of shared segment paint.

Existing C and language callers without the new configuration keep their
current behavior. The provider advertises a distinct capability bit. Python,
JavaScript, TypeScript, Go and Rust continue to expose their existing group
and child styling subsets. The shared configuration and group phase setter
are exposed in C in this slice. Add an example and headless coverage for
shared geometry, joins, phase and field precedence, reset, and the ordinary
Click/Change sequence.
