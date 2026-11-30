# Live retained Settings descriptions

## Coverage at the design checkpoint

| Route | State and events | Timing and ownership |
| --- | --- | --- |
| Immediate C description callback | The application composes controls and owns their values. The Settings context supplies the field's disabled flag and row width. | The borrowed callback runs before the standard field, during submission of a matching item. Its children use their normal component event paths. |
| Retained C description | A field owns one passive node or a fitted Markdown TextView. Plain detail supplies search text and fallback. | The bridge owns the nodes and copied strings. Settings mounts the description before the field. No action or value record originates from passive content. |
| Retained standard field | Settings captures defaults for reset and emits the standard field's existing value events. | Filtering, selection of another page and virtualization can omit a row. The bridge queues events during submission and the application polls them after a step. |

## Proposed contract

Add `cui_bridge_settings_live_description_create_v1` to create a description on
a retained standard field. The slot accepts the same passive layout and visual
kinds as before, plus Button, Checkbox, Switch and Toggle. Use ordinary Rows and
Columns to compose them. One slot per field is shared by both factories. Use the
passive factory for the fitted Markdown TextView. The initial live set consists
of actions and Boolean controls with no popup or editing session to retire.

While mounted, each interactive child has its own stable handle, semantics,
state and queue origin. Buttons emit ordinary Clicks. Boolean changes carry the
existing typed Boolean notification. Owner writes to child values are silent.
Search and reset operate on the standard field model; the application's use of a
description action is independent. A disabled field disables its live children.
Rows omitted by search, page selection or virtualization submit no description
controls. Fully clipped children leave the completed focus and semantic snapshot,
including when a virtualized group is mounted for overscan. Input uses the
existing completed snapshot and normal child reduction. Clipping follows the
current layout at frame completion, including scroll changes made during a frame.

Creation, mutation, removal and polling use the existing owner-thread bridge
lifecycle. The description uses ordinary node capacity and slot generations.
Removal retires its descendants and their queued records through the same rules
as other retained nodes. Use the existing focus and clipping machinery, component
semantics and FIFO. Immediate C and the passive factory keep their existing
entrypoints. Language builders support the immediate predecessor's feature set;
the new live description factory is C-only in this slice.

## Alternatives and verification

Changing the existing factory to admit actions would widen its existing passive
contract and make input eligibility depend on descendant kinds. A distinct factory
makes that choice explicit at the same field. Allowing an unrestricted subtree
would require ownership rules for portals and suspended editors, which warrant
their own designs and tests.

Commit this checkpoint ahead of production work. The implementation slice should
test ordinary children beside a standard field, source-independent activation by
pointer, keyboard and accessibility, child state and parent reset, suspension and
return after filtering and viewport changes, disabled state, removal and stale
input, and the passive factory's compatibility. Extend the runnable preferences
example and regenerate the SDK and agent resources.
