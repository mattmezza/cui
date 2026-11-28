# Retained Tabs and List viewports

| Path | State and input | Results and lifetimes |
| --- | --- | --- |
| Immediate Tabs | Caller owns selected ID, optional strip scroll state and optional overflow state. Focus, manual activation, reveal and both axes use the existing reducers. | The legacy result compares entry and final selection. The typed entry point reports the existing aggregate change. Render callbacks and overflow descriptors are synchronous and borrowed. |
| Retained Tabs | The node owns its selected Item and renders a horizontal unbounded strip. Only the selected Item's children render as its panel. | One existing selection record on a change, with the final Item handle copied after reduction. Readback does not dispatch. |
| Immediate List | Caller owns selected ID and List cursor. A borrowed array plus visible begin and count drives windowed rows. Focus and selection are independent. | Reducers borrow items, callbacks and userdata for the call. The legacy result reports activation. The typed callback can observe individual applied changes. |
| Retained List | The node owns its selection and cursor. Every Item is submitted. | Activation uses the existing selection queue, including its legacy same-item behavior. The polled Item handle and frame are copied. |
| Language builders | Continue to use the shipped unbounded paths. | No new wrappers or changed polling contracts. |

Give retained Tabs a copied layout record with a positive logical-pixel strip
extent, orientation, manual activation and optional All tabs menu. The extent is
the strip width on a horizontal layout and height on a vertical one. It excludes
the All tabs button and the selected panel. The retained state owns offset and
popup state. Menu entries use the bridge's existing per-submission group
scratch. Use existing stable Item IDs and reveal geometry. On a retained
focus transition, reveal the focused tab before painting with a private
styled path. Immediate C keeps its existing explicit and selected reveal.
Resetting the layout restores the existing path and
closes any overflow popup. Changing axes resets the previous axis offset.

Give retained List a maximum visible row count with zero restoring the existing
unbounded behavior. The bridge feeds the current cursor window back to the
existing styled List reducer each frame. The row limit applies before item paint
and accessibility submission. Wheel, touch and focus can move the window
without committing a new selection. A bounded List and a bounded tab strip
display a scrollbar on overflow by default. The existing per-node C scrollbar
style can hide or customize it. Changing the geometry or the scrollbar
ownership generates no selection event.

Keep input consumption, focus and selection separate. Reuse existing reducers
and queue timing. These geometry options add no callbacks, userdata, new events
or dispatch layers. Configuration is copied and uses normal bridge lifetime
rules. Invalid arguments and allocation failures preserve the existing
configuration. Legacy unbounded configuration, item limits, node kinds and
language binding behavior stay compatible.

An outer generic Scrollable would scroll the selected panel with the tabs and
would not share Tabs reveal or List roving focus. A new data model and callback
path would duplicate the existing Item and selection contract. Reuse the
immediate components and keep existing retained identity and polling.

1. Add the opt-in geometry and route the existing reducers and scrollbar style.
2. Exercise bounded and restored layouts, events, overflow, keyboard, pointer
   and touch with a real retained frame. Keep legacy cases in the suite.
3. Document runnable C usage, support limits and binding coverage.
