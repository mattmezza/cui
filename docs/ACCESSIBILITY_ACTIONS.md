# Targeted accessibility actions (Core prerequisite)

Portable Core now queues `CUI_ACCESSIBILITY_FOCUS` and
`CUI_ACCESSIBILITY_ACTIVATE` by stable `cui_id`, without pointer coordinates or
synthetic keyboard input. This is an action-routing prerequisite; it does not
register a native accessibility tree or provide an OS/screen-reader bridge.

```c
if (cui_accessibility_action_supported(ui, button_id, CUI_ACCESSIBILITY_ACTIVATE)) {
    bool admitted = cui_queue_accessibility_action(ui, button_id, CUI_ACCESSIBILITY_ACTIVATE);
    /* Check admitted and cui_last_error(ui); admission is not execution. */
}
```

Call both APIs between frames on the context's owning thread. The query reads
only the last completed semantic snapshot and returns false during an open frame.
Queueing during a frame reports `CUI_ERROR_LIFECYCLE`. Invalid action enums, zero,
missing, disabled, modal-blocked or unsupported targets report appended
`CUI_ERROR_INVALID_ACTION`. The shared input queue holds 256 events; a valid action
when full reports `CUI_ERROR_CAPACITY`. Failure appends nothing and changes no
focus, activation, pointer or capture state. Errors follow the existing sticky
Core error contract; `cui_clear_error` permits callers to acknowledge rejected
external requests without poisoning later work. No platform/Clay types or
borrowed payload are needed. Existing enum ordinals and zero event initializers
remain intact.

The new event type is `CUI_EVENT_ACCESSIBILITY_ACTION`; its appended
`accessibility_target` and `accessibility_action` fields provide distinct source
provenance. Direct `cui_queue_event` submission of that event uses identical
validation, and unrelated pointer/key/text fields are discarded. No OS callback
may call these APIs concurrently; a future native adapter must copy requests and
drain them on the main thread.

Numeric value requests use a typed payload. An enabled scrollbar using the
shared reducer accepts these requests without moving focus or simulating wheel
input. [C numeric input](CORE_NUMERIC_ACCESSIBILITY.md) ·
[Scrollbar behavior](SCROLL.md#adjust-a-scrollbar-with-assistive-technology)

The focused public editor uses a separate typed selection request. It copies the
committed value and leaves document mutation and activation separate.
[C text selection requests](ACCESSIBILITY.md#request-a-selection-from-a-c-host)

## Supported targets and delivery

Focus uses Core's normal focusability rules, including explicit `focusable`
containers and programmatic-only (`tab_index == -1`) controls. `no_focus` and
disabled IDs are rejected. It makes focus visible, preserving pointer and Space
captures, and respects the published modal scope. Passive label focus proxies
are not silently redirected; submit their actual eligible target ID.

Default Activate roles are Button, Link, Checkbox, Switch, Radio, MenuItem,
MenuItemCheckbox and MenuItemRadio. An explicit `pointer_activatable` semantic
also opts in, including `no_focus` pointer-only controls. Activate does not move
focus, pointer position or capture. Textbox, Slider, Scrollbar, Tab, Option,
TreeItem, table headers/grid cells and passive containers have no default
Activate capability in this first increment. Focus remains available where
eligible. Consumers that opt into a custom activation capability must implement
that action rather than rely on keyboard-only handlers.

Dispatch revalidates the completed target and produces normal
`cui_event_target`/`cui_event_activation` metadata and pending activation slots.
Widget submission checks current disabled state, semantic role and active modal
scope. Current inert/layout-only or removed targets cannot retain a pending
action into another frame; completion withdraws their metadata. A removed or
newly disabled Focus target restores the prior surviving focus where possible,
without overriding a subsequent explicit focus change. Removal of multiple queued
Focus targets unwinds in reverse order. Accepted queue admission therefore does
not guarantee the widget will still be eligible or submitted in that frame.

Stable IDs represent stable logical widgets: use a new ID for a new widget
identity. Core cannot distinguish replacement with an identical ID/role and no
intervening completed removal. Capability details are declared in semantic
submission after `cui_interact`; admission follows their published snapshot.
Current disabled/role/scope checks are immediate, while final semantic withdrawal
occurs at frame completion. Applications should keep published action capability
consistent with their current reducer and must not perform speculative external
side effects during layout-only passes.

## Consumption and existing activation semantics

Simple controls consume pending activation through their normal `cui_interact`
path; actual styled button and checkbox tests verify callback/value changes.
No request is replayed on an idle frame. Multiple same-ID pending activations
coalesce into one `activated` boolean in a frame, exactly as existing pointer/key
activations do. Individual event-aware reducers can inspect each event. Queue
requests across frames if separate callbacks are required from a boolean API.

A deferred/capture-phase owner may handle the event and call `cui_consume_event`.
For the new accessibility event, consumption also cancels its pending activation
and clears activation metadata, so a subsequently submitted widget cannot replay
that callback. Ordinary input consumption behavior is unchanged.
`cui_cancel_event_activation` suppresses activation alone while retaining the
event target, matching its existing capture-phase contract. Deferred handlers
must check consumption and validated activation, not event type alone.

## Scroll into view

`CUI_ACCESSIBILITY_SCROLL_INTO_VIEW` targets a mounted semantic descendant of
a styled Scrollable, VirtualList, Tree, Sidebar scrolling body, bounded Tabs strip,
styled DataTable viewport, styled Sheet body, composed Dialog or AlertDialog
Body, Command results viewport, MessageScroller conversation, or scrolling Settings pane.
`cui_queue_accessibility_action` uses nearest placement.
`cui_queue_accessibility_scroll_into_view_v1` also accepts edge and corner
placements. The perpendicular axis uses nearest for a single-edge placement.
Movement is clamped to each enclosing pane's current extents. Bounds use
logical units. Focus, pointer position, capture and activation are independent.

Delivery revalidates the target ID, role, nearest pane and modal scope using
the completed action frame. Disabled, inert, omitted and reparented targets
are dropped. A custom reducer may consume the request earlier to cancel
default reveal. The last valid request for each pane wins within a frame.
Core retains only owned numeric offsets. The lazy sidecar uses about 10 KiB
of `resource_bytes`, supports up to 256 queued requests and 256 pane moves,
and schedules the resulting moves once for the next submission. It retains
no caller pointers. On that submission, a disabled or omitted pane cannot
apply a move, and an application offset changed between frames takes
precedence on its axis. Scroll reactions follow the existing final-offset
aggregation rules. Reopening a Sheet, Dialog or AlertDialog retires queued
requests and staged moves from that scope's previous open lifetime.

The Linux adapter handles AT-SPI Component ScrollTo for these descendants.
ScrollToPoint, virtual rows outside the published tree, document text-range
scrolling and other scrolling component families require their own contracts.
Bounded List and choice popups mount a window of whole options. Their keyboard
navigation can page to options outside that window.
Bindings that run against the Linux provider inherit the adapter behavior.
The host queue and placement API are exposed directly in C.
[Scrollable usage](SCROLL.md#reveal-a-child-with-assistive-technology) ·
[VirtualList usage](VIRTUAL_LIST.md#reveal-a-mounted-row-with-assistive-technology) ·
[Tree usage](TREE.md#reveal-a-mounted-item-with-assistive-technology) ·
[Sidebar usage](SIDEBAR.md#sidebar) ·
[Tabs usage](CHOICE.md#tabs-and-toggle-groups) ·
[DataTable usage](TABLE_EVENTS.md#reveal-a-mounted-cell-without-focusing-it) ·
[Sheet usage](SURFACES.md#scroll-to-a-sheet-control-without-focusing-it) ·
[Dialog usage](DIALOG_COMPOSITION.md#scroll-the-body) ·
[Command usage](COMMAND.md#reveal-a-result-without-changing-the-highlight) ·
[MessageScroller usage](MESSAGE.md#reveal-a-mounted-message-with-assistive-technology) ·
[Settings usage](SETTINGS.md#reveal-a-mounted-preference-with-assistive-technology)

## Compound reducer audit and verification

List, Select and styled Combobox opt eligible options into targeted Activate.
Focus moves the active row without committing a selection. Tabs separately
supports targeted focus and selection in both activation modes. Menus activate
the requested enabled row, and the Link variant of DropdownButton registers
its final role before accepting input. The optional Linux adapter has an
independent AT-SPI client test for Select, flat Menu, DropdownButton and Tabs.
Tree opts in enabled rows and keeps Focus separate from selection and
invocation. Its branch buttons accept a separate expansion action. DataTable
targets eligible column headers, row headers and cells. Focus reveals the
requested item without changing selection or sort. [Choice behavior](CHOICE.md) ·
[Tree behavior](TREE_EVENTS.md#targeted-accessibility-actions) ·
[DataTable behavior](TABLE_EVENTS.md#targeted-accessibility-actions) ·
[Native validation](NATIVE_ACCESSIBILITY.md#validation)

Headless Core tests exercise actual styled button/checkbox scenes, separate target
and focus, same-ID coalescing, consumed/deferred/cancelled activations, invalid
enums, queue capacity, programmatic-only stops, Tab and pointer-only eligibility,
removed/reintroduced/changed-role targets, current-frame disabled/modal/inert
rejection, ordered Focus plus keyboard events, focus rollback, and preserved
pointer/Space capture. Full warning build and CTest run: 90/91 pass; only expected
stale generated distribution fails. Four focused sanitizer checks (Core, base,
components, choice) pass. Native transport/screen-reader validation
belongs to the optional bridge implementation, not this prerequisite.
