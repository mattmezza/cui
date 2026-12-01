# Root

`cui_root` is a caller-owned, per-window content and overlay host. Zero-initialize it before `cui_root_init`, and call `cui_root_dispose` before reinitializing. Base owns the root and its ordered plugin registry. Applications register plugins during initialization, then create one root and a separate plugin-instance array for each window. Registration uses an application-defined numeric key: registering the key again replaces its factory in place for future roots, while existing roots keep their snapshot and state. Factories receive a per-window pointer and return caller-owned state that must outlive the root.

Each frame runs plugin `prepare` callbacks in registration order, then `style` callbacks, then applies an optional instance style refinement. Set the corresponding flag for each override field so unspecified plugin defaults remain intact. `decorate_begin` callbacks wrap the root in reverse registration order and matching `decorate_end` callbacks close the wrappers in registration order: the last plugin is outermost. Application content renders once; plugin overlays render once in registration order inside an absolute, full-root overlay host above it. Ordinary plugin children do not consume application layout space; they start at the root origin independently of root padding and follow outer decorators. Plugins may still open viewport portals for floating content. All callbacks run synchronously. Root requires a viewport starting at `(0, 0)` with positive finite dimensions. The plugin registry and root arrays have caller-specified capacities; invalid root capacity is rejected before any factory executes. If a later factory fails, Root calls each earlier plugin's optional `destroy` hook in reverse order and leaves the root uninitialized. `cui_root_dispose` calls those hooks for a completed root; factories that allocate resources must provide a matching hook.

For a styled window, initialize and bind caller-owned Dialog slots and an initialized Notification state once with `cui_root_bind_facilities`. Pass a `cui_surface_state` initialized as a Dialog or Alert to `cui_root_dialog_open`, or a Sheet to `cui_root_sheet_open`; both accept a content callback. `cui_root_render` mounts the active Sheet, Dialog stack and Notifications after application content on every frame. The app content callback never needs to mount those layers. Dialogs keep their own focus scopes and Escape handling; nested dialogs paint above their parents. At most eight dialogs can be bound so all Dialog layers remain below the Notification layer. Notifications are laid out in the remaining window area outside the active Sheet, using its current size and edge. Closed legacy Dialog slots are reclaimed on the next open. The root does not own the surfaces, notification entries, plugin state, strings or callbacks.


## Mount a composed Dialog or AlertDialog

Use the same stack to mount a six-slot Dialog or AlertDialog. Prepare
`cui_dialog_layout_v1` and `cui_dialog_composition_v1` using the
[Dialog composition guide](DIALOG_COMPOSITION.md). Keep this descriptor with
the layout and its state:

```c
/* root has been initialized and bound to caller-owned stack storage.
   layout and content were initialized for the dialog's lifetime. */
cui_root_composed_dialog_v1 profile_dialog = {
    .layout = &layout,
    .options = {.margin = 16},
    .composition = &content,
};

/* From the open button's activation handler: */
bool opened = cui_root_dialog_open_composed_v1(&root, ui, &profile_dialog, trigger);
```

Render the window with `cui_root_render` or `cui_root_render_with_options`.
Root submits the slots and gives them the current viewport and stack layer.
For custom sizing, `refine_sizing` receives fresh defaults and the viewport
once per submission. A dialog opened by application or Sheet content mounts
in that frame. One opened by another dialog's slot mounts on the next Root
frame. The shared capacity includes legacy surfaces.

Call `cui_root_dialog_close_top` to request that the top open dialog close.
The next submission runs the normal decision callback, so it can veto the
request. Accepted closure restores focus under the normal modal policy.
The owning component can still inspect its ordinary surface result.
The [headless Root test](../tests/unit/test_root_dialog_composition.c) demonstrates
a settings dialog with a scrollable Body, a fixed Footer and a nested AlertDialog.
The Body can also mount a [Sidebar with an explicit height or one that fills a fixed-height Row](SIDEBAR.md#put-a-sidebar-inside-a-composed-dialog)
and its own scroll area.

Root borrows the descriptor, surface, layout, slot data and their contents. Use
one Root and one owner per mounted dialog. Keep storage alive until a Root
frame observes closure and ends, or dispose Root outside a frame after its last
render. Do not dispose Root, replace a mounted layout, or free any borrowed
storage inside a callback. A composed entry is reclaimed during the Root frame
that observes closure. Keep checking the end-frame diagnostic to detect delayed
layout failures. This authoring API is available in styled C.

## Mount a composed Sheet

Use `cui_root_sheet_open_composed_v2` to mount a styled Sheet with a fixed
header and footer around its scrolling body. Root supplies the current
viewport and layer. Set the input policy with `composition.input`.
This example keeps keyboard focus inside while allowing workspace pointer
actions. Root reserves space for notifications using the panel's visible
bounds, including its insets, current size and motion.

```c
/* Store this descriptor with the inspector and its initialized Sheet state. */
cui_root_composed_sheet_v2 inspector = {
    .sheet = {
        .surface = &inspector_state,
        .title = cui_string("Workspace inspector"),
        .options = {.edge = CUI_SHEET_BOTTOM, .height = 200, .sheet_animation_seconds = .2f},
        .content = draw_inspector_body,
        .user = app,
    },
    .composition = {
        .presentation.insets = {.bottom = 12, .left = 8, .right = 8},
        .header = draw_inspector_header,
        .header_user = app,
        .input = CUI_SHEET_INPUT_TRAPPED_FOCUS_V1,
    },
    .footer = draw_inspector_actions,
    .footer_user = app,
};

/* From the inspector trigger's activation in application content. */
bool opened = cui_root_sheet_open_composed_v2(&root, ui, &inspector, trigger);
```

Set `draw_inspector_header` to a `cui_sheet_header_fn` and the Body and Footer
to `cui_root_content_fn` callbacks. The footer callback submits controls directly.
Root opens the footer region for you. The Body can open a dialog in the same
frame through the existing Root stack. The Title supplies the panel's
accessible name. [Sheet composition](SURFACES.md#compose-a-fixed-sheet-header)

Use `CUI_SHEET_INPUT_NONMODAL_V1` when Tab should follow the workspace's
normal order. The zero policy is modal. The existing
`cui_root_sheet_open_composed_v1` entry point still accepts its original
descriptor and `nonmodal` flag. [Sheet input guide](SURFACES.md#keep-keyboard-focus-in-an-inspector)

Request close with `cui_surface_request_close`. Existing decisions and close
observers run through the Sheet, and `cui_surface_take_result` reads its result.
Keep the descriptor fixed and its referenced storage live until the Root frame
that observes completed close ends. Root keeps one Sheet slot, so wait for
that frame before opening another Sheet with either open API. Use the replacement
API below to switch panels in one frame. The close observer is
installed at open, including for a direct close in an active frame before the
first submission. Root releases the observer when it reclaims the registration.
Disposing Root outside a frame releases the registration and observer without
emitting a close. Keep the Sheet state alive through disposal. This composition
is available in styled C.
The gallery source demonstrates the inspector. The headless C fixture covers
mounting, veto, exit and focus restoration. [Gallery source](../web/gallery.c)
· [Headless fixture](../tests/unit/test_root.c)

## Replace a mounted Sheet

To switch directly from a workspace inspector to an activity panel, prepare a
second `cui_root_composed_sheet_v2` with its own closed `cui_surface_state` and
distinct Sheet ID. Give the app both descriptors and a place to store the
requested panel.

```c
typedef struct {
    cui_root *root;
    cui_root_composed_sheet_v2 *requested_sheet;
} workspace_sheet_navigation;

/* When a Sheet Footer button activates, store the app-owned descriptor. */
static void request_sheet(workspace_sheet_navigation *nav,
                          cui_root_composed_sheet_v2 *next) {
    nav->requested_sheet = next;
}

/* At the start of the next Root application-content callback. */
static bool apply_sheet_request(cui_context *ui, workspace_sheet_navigation *nav) {
    cui_root_composed_sheet_v2 *next = nav->requested_sheet;
    nav->requested_sheet = NULL;
    return next && cui_root_sheet_replace_composed_v2(nav->root, ui, next);
}
```

Ask the host to render another frame after recording the request if it only
renders on demand. Call the replacement before Root submits its facilities.
The outgoing Sheet must have been mounted in an earlier frame. It can have
been opened with V1 or V2. A rejected call keeps the registrations intact.

The swap cancels undelivered input owned by the outgoing Sheet and preserves
the original workspace opener for focus return. A modal or trapped-focus
replacement can take focus on entry. The replacement uses its own entrance
animation and Root measures notification space from the new panel. Independently
registered Root dialogs keep their existing lifecycle.

Root registers the replacement before synchronously calling the old close
observer. An accepted close already animating completes with its accepted
result. An undecided close request is retired with a completed `CLOSED` result.
The application can read that result with `cui_surface_take_result`. Keep both
descriptors and their referenced state alive through the handoff frame. Keep the
replacement alive under the same rules as an ordinary open. Inside the close
observer, update application data and record future intent. Recursive Root
composition, changing or releasing either participating Sheet or Root,
finishing the frame and destroying the context are outside the callback
contract. The API is available in styled C. The live Root View example switches
between two panels and returns focus to the workspace opener on close.
[Gallery source](../web/gallery.c)

## Responsive notifications

Use `cui_root_render_with_options` to wrap notification text on narrow windows
and make Close reachable by keyboard and touch before hover. Root mounts the
bound stack once, using the space outside the active Sheet. The regular
`cui_root_render` entry point keeps its original presentation.

```c
/* Inside an open frame, after binding the stack with cui_root_bind_facilities. */
cui_notification_advance advance = {0};
bool rendered = cui_root_render_with_options(
    ui, root_id, &root, &theme, viewport, NULL, render_app, app, now_seconds,
    (cui_root_render_options){
        .responsive_notifications = true,
        .notification_advance = &advance,
    });
/* After a successful frame, schedule a wake for a positive
   advance.next_wake_seconds using the same clock as now_seconds. */
```

The optional output reports transitions and the next wake for either
presentation. Zero means the stack has no pending timed work. Root only writes
the output when it renders successfully and the bound stack accepts submission. Initialize
it per frame, and check `rendered` and the result of ending the frame before
using it. These options are available in immediate C. See the
[Notification guide](STATUS_COMPONENTS.md#notification) for card sizing, action
callbacks and delivery.

For per-toast completed-close records, call
`cui_root_render_observe_notifications` with the same options and a borrowed
`cui_notification_close_handler`. It uses the notification stack's ID as the
event target. `notification_advance` still reports the wake deadline.
Use `cui_root_render_with_notification_events` to add the typed activation
observer alongside completed close.
[Notification event examples](STATUS_COMPONENTS.md#observe-activations-in-c)

## Confirm before closing a native window

In an SDL_Renderer app, enable the guard once on the owning UI thread before
calling `cui_bridge_run` or starting your `cui_bridge_step` loop.

```c
cui_bridge_status status = cui_bridge_set_window_close_guard_v1(app, 1);
/* Handle a setup error before entering the loop. */
```

In the after-frame callback or between manual steps, check for a request.
Remember its ID when you open your confirmation Dialog. Check again only
after the Dialog has finished, or while no decision is in progress.

```c
if (pending_close_id == 0) {
    cui_bridge_window_close_request_v1 request;
    status = cui_bridge_get_window_close_request_v1(app, sizeof request, &request);
    if (status == CUI_BRIDGE_OK) {
        status = cui_bridge_set_open(app, confirm_dialog, 1);
        if (status == CUI_BRIDGE_OK)
            pending_close_id = request.request_id;
    }
    /* EMPTY means there is no pending decision. Handle other errors. */
}
```

On the Dialog's completed Close notification, pass its outcome to the host.
A cancel button or Escape keeps the window open.

```c
uint32_t discard = event.payload.surface_result == CUI_BRIDGE_SURFACE_ACCEPTED;
status = cui_bridge_resolve_window_close_request_v1(app, pending_close_id, discard);
if (status == CUI_BRIDGE_OK) {
    pending_close_id = 0;
    if (discard)
        return CUI_BRIDGE_CLOSED; /* In an after-frame callback. */
}
```

The record is copied, with its ID scoped to that window. Repeated requests
keep the first cause and ID until resolution. `NATIVE` identifies a window
manager close, `PLATFORM_QUIT` identifies an SDL quit event, and
`HOST_ACTION` identifies the portable window host's Close action. This state
has its own slot even when the component queue is full. Decline keeps the
app live and lets the next attempt obtain a new ID. A stale ID or trying
to disable the guard with a pending decision returns `INVALID_STATE`.
The first enable may allocate one small record. The SDL window owns it and
releases it on destruction. The ID sequence persists if the guard is
disabled and enabled again.
After approval, a manual step returns `CLOSED` and the app still owns
destruction. The callback loop releases its native window in the ordinary
quit path after the callback returns.

With an immediate C SDL host, use `cui_sdl3_set_close_guard_v1`,
`cui_sdl3_get_close_request_v1` and `cui_sdl3_resolve_close_request_v1`
on the owning thread. A Root or other specific top-level node is optional
in either API. By default a close still exits directly. The guard covers
requests delivered to the SDL_Renderer host. Other adapters, foreign-language
builders, forced termination and multi-window quit coordination are outside
this contract.

The [Dock workspace](../bindings/bridge/examples/dock_workspace.c) uses a
single confirmation Dialog for both panel and window close requests. From
the repository root, build and launch it with an installed font.

```sh
cmake -S . -B build -G Ninja -DCUI_REQUIRE_NATIVE=ON -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_dock_workspace_example
./build/bridge_dock_workspace_example --native third_party/inter/Inter-Regular.otf
```

## Base-only composition

For Base-only composition, call `cui_base_root_render` with application content and optional facility callback. It has no dependency on a styled plugin. A host can install `cui_root_set_copy_hook` to copy its current selection on an unconsumed Ctrl/Cmd-C event. The callback retrieves selected text and writes to the host clipboard; Root does not infer selection from widgets. Input and Textarea consume their own copy events before this fallback runs.

This covers the source Root's per-window state, registry snapshots, render
stages, instance style precedence and automatic Sheet/Dialog/Notification
mounting. The optional SDL_Renderer close guard lets an app decide when to
honor a quit request. Broader window creation and chrome, entity observation,
deferred notifications, shared text selection and copy, tooltip coordination,
native menus and touch-selection hosts remain open.
