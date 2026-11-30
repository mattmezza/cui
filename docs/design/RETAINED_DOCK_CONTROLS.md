# Retained Dock panel controls

| Surface | Owner and timing | Results and lifetime |
| --- | --- | --- |
| Styled Dock | Caller borrows panel descriptions during render. The view places Maximize per panel and can hide the actions menu for the whole workspace. | The view applies approved model mutations during submission and returns aggregate results. Existing immediate close, bulk close and callbacks keep their order. |
| Retained Dock | The app owns each Item. Dock owns the view and split model. An opted-in live Item can offer a tab Close button and focused Ctrl/Command+W. | Close proposes removal. The queue owns the copied historical handle and available input evidence. The app decides whether to remove the still-live Item between steps. |
| Retained placement | The app configures an Item between steps. The choice persists on that Item through reorder, moves and splits. Panel descriptions borrow the Item during synchronous submission. | Placement itself is silent. A menu Close uses the same typed queue and adds a cause. Base Menu input evidence is observed synchronously and copied before its borrowed data expires. |

Add a C setter for one direct Item in either a fixed or live roster. Default
Maximize remains in the toolbar. The app can place it in the actions menu,
both places, or hide it. The app can display the actions menu independently.
A menu-only Close hides this Item's tab Close button and implies an actions
menu. The existing closable opt-in, keyboard shortcut, and group rules still
govern admission. Maximize and Restore share the selected locations. If the
app changes to hidden while maximized, keep Restore available in the toolbar.
Retire an open menu when its trigger is withdrawn or changes owner.

The existing Dock close record and poll retain their size, order and lifetime.
Add a menu cause and borrow Base Menu's action observer to carry actual
pointer, keyboard and accessibility evidence. Keep close admission, input
consumption and removal separate. Programmatic placement changes and stale
actions on withdrawn controls do not propose removal. Existing default
immediate and retained behavior is preserved. The packet still stores layout
only. Rebuilt apps can reapply Item policies after recreating their keys.

A global menu switch cannot express per-Item placement. A separate retained
Menu would duplicate Dock's built-in restore, split and balance behaviors.
Reuse the existing menu with private presentation policy. Retained bulk close
needs an app-owned transaction over several Items and remains a separate API
decision. The retained menu offers individual close and leaves immediate
Styled bulk close behavior intact.

Implement the C option with default-compatible Styled rendering, then verify
all placements, stale menu retirement, input evidence and app-owned removal
against the legacy tests. The runnable retained workspace demonstrates
placement and confirmation. The language builders keep their existing Dock
support and omit these configuration and close APIs.
