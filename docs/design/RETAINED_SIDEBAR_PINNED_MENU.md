# Retained Sidebar account menu checkpoint

The native starter can compose arbitrary pinned content in immediate C.
The retained Sidebar admits layout, visual nodes and Buttons in those
regions. An account Button can switch pages, but its pinned slot cannot
own the same Menu used elsewhere in a retained app.

| API | Ownership | Events and lifetime |
| --- | --- | --- |
| Immediate Sidebar | The application supplies Header and Footer render functions and owns the Menu state when using them. | The Menu and Sidebar each use their existing event contract. |
| Retained Sidebar today | Expanded and compact Header and Footer Columns have stable handles. Only the current pair is mounted. | A pinned Button queues an ordinary Click. Navigation Items remain owned by the Sidebar body. |
| Retained pinned Menu | Create a regular Menu under a pinned Column or nested Row/Column. Its direct Item children count against the normal Menu limit and own their existing handles. | Open and Escape emit no action. Confirmation queues the ordinary Menu Change with the selected Item and available input evidence. Opening or using the Menu does not set the selected navigation Item. |
| Language builders | Continue to use their shipped flat Sidebar routes and standalone Menu coverage. | The dedicated pinned region and the example using it are C authoring APIs. |

## Placement and lifecycle

Prefer above the trigger in either Footer and below it in either Header.
Use the existing viewport clamping and side fallback. The popup uses the
ordinary portal in nonmodal mode, so it can overlay the scrolling body
while wheel input outside it still reaches that body. Its anchor is the
pinned trigger. An item or Escape closes it through the existing reducer and
returns focus to the mounted trigger. The trigger itself can toggle the popup.
An outside press closes it and keeps the pointer's focus target. Disable and
omission retire the popup using the existing bridge rules for bounded choices. An inactive
slot keeps its handles and last confirmed Item, and its Menu opens only
on fresh activation when mounted again. Disabling, omitting or removing
the region never confirms an option.

The admission change uses existing node types, size and capacity limits.
Item leaves cannot contain nested controls. No new queue category or
callback timing is needed. Retain Menu's current aggregate bridge
notification, including its projection through legacy polls. A special
account-menu node or a new account event would duplicate Menu ownership
and require another bridge contract. A separate application-owned portal
can compose more content, but it requires manual anchor and focus wiring
for a standard list of commands.

## Delivery

Update the C workspace to offer account actions in both rail modes.
Verify placement, scrolling, click, touch, keyboard and accessibility
input, event identity, disabled and omitted states, and removal in the
headless tests. Document the C usage and regenerate consumer resources.
