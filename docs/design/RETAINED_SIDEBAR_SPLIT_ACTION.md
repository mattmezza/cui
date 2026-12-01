# Split actions in retained Sidebar slots

| Surface | State and timing | Values and lifetime |
| --- | --- | --- |
| Sidebar | The owner keeps route, scroll and collapse state. Expanded and compact pinned slot trees have separate handles. | Omitted slots retain their values and leave input and accessibility traversal. Child actions do not change route selection. |
| DropdownButton | The bridge owns the live menu state and remembers the last successful Item. The Styled component reduces primary and menu input during submission. | Primary activation queues an ordinary Click. A menu command queues its applied Item and available input evidence. The retained queue copies the handle and evidence. Legacy polling continues to project the menu command as Change. |

Allow DropdownButton in the expanded header and footer and inside their
structural descendants. Keep the existing slot, sizing and Item creation
APIs. The two halves share the available lane by default. An explicit
width leaves room for siblings such as an Avatar. The menu matches the two
halves together and the footer prefers to open upward. Outside pointer
presses can still activate their own targets. Selection and Escape return
focus to the menu half. Disabled, clipped and omitted anchors retire the
popup without queuing a command.

Keep the compact rail's existing Button and Menu paths. A 32-pixel lane
provides space for one control. Adding two new account-specific callbacks
would duplicate the existing split action and menu APIs. Reuse the bounded
popup path and its ordinary typed records. High-level language slot
authoring remains outside this slice.

Verify primary activation, typed menu commands, nonmodal placement,
underlying input, route and scroll independence, Escape, and stale input
after collapse or disabling. Use the expanded account footer in the
runnable Sidebar workspace and retain the compact one-button menu there.
