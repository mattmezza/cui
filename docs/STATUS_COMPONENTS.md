# Status components

Tag follows the frozen 0.7.1 Tag implementation: `cui_tag_options_default()` is
secondary, medium, filled. Primary/danger/success/warning/info use semantic theme
colors and readable foregrounds. Outline uses a transparent background and intent
foreground. Secondary uses independent secondary/secondary_foreground theme tokens and muted outline text.
Custom colors preserve all three application colors. Palette tags accept the exact
50/200/300/600/800/950 scale colors and explicit dark mode, so applications can
supply their named palette without silently substituting a different palette.
`cui_tag_named_palette` supplies all 21 named frozen palettes, including white
and black, from the pinned default-colors.json six required scale colors.

Small and extra-small use 10px text, 6px horizontal/2px vertical padding, and half
theme radius; medium uses 12px text and 10px/4px padding; large uses 14px text.
Typography scales with the theme font size (14px corresponds to a 16px root).
Explicit radius zero is supported; pill rounding takes priority. Hover reduces
paint alpha to 90 percent. Tags have no built-in click or keyboard action.

`cui_tag` submits a passive label semantic and text. For arbitrary rich children,
call `cui_begin_tag`, submit children using its returned style, then call
`cui_end_tag` with the same ID/style. The style is a plain value owned by the caller;
no callbacks or strings are retained. Begin failure must not be paired with end.
The component style resolver allocates nothing and has no theme implementation
function link dependency. Styled tags require core and status base defaults.

`cui_tag` inherits the enclosing font family, weight, italic, monospace,
tracking and line height. The scoped font size applies at the default medium
size. Other control sizes and named design sizes set their own text size.
The variant still supplies the foreground. Retained Tag text inherits the same
defaults from its ancestors. For composed tags, use the returned style and
choose the typography when you submit your own children.
In a [definite retained Row](RESPONSIVE_LAYOUT.md#fill-the-remaining-width-beside-a-fixed-pane),
a standalone Tag contributes its current text width and insets before growing
siblings wrap.

Tag and Marker are implemented in this checkpoint.

In retained C, set the text on a `CUI_BRIDGE_TAG` node and size its text and
insets with `cui_bridge_set_design_size`.
[Runnable preferences example](DESIGN_SIZES.md#build-a-form-with-an-adjustable-size)

Marker accepts up to 32 ordered children: typed icon, typed text, rich content,
and direct custom children. Callback IDs are reserved child IDs, not the enclosing
slot ID. Callback/user/string lifetimes last through the render call. The retained
`cui_marker_state` must remain alive through `cui_end_frame`, because tracked text
bounds update after layout. Initialize it to zero. Explicit widths for custom
children let separator/alignment geometry reserve their space; callback layouts
remain application owned. Default width is 480; set it to the host container width.

Plain and Border start-align by default; Separator centers. Explicit start/end
alignment leaves only the divider on the opposite side. Border adds an 8px bottom
inset and a single bottom edge. Typed icon slots suppress automatically inserted
spinner loading; direct children do not. Typed text uses scoped font size, face,
line height and tint. Shimmer draws its twelve-layer feathered band inside the
current text box, with the same glyph origin and ancestor clips as the base text.
Relative spread defaults to 0.3 and clamps to 0.05–1; absolute spread clamps to at
least 1px. Duration defaults to two seconds, with a minimum 1ms. Reverse and once
are supported. The default highlight mixes 20% muted text with 80% of the light/dark theme endpoint in alpha-premultiplied Oklab. If the endpoint has similar HSL lightness, it switches to the opposite endpoint. Applications can override the highlight color. Rich-only content receives
its 0.6–1 opacity pulse in the callback; apply it to that content's paint alpha.
Direct children and icon slots receive opacity 1. Reduced motion paints static text
and provides no animation wake deadline. The base plan returns the next absolute
60Hz host wake while animation runs; the host schedules and invalidates at that
deadline. Passive Marker emits no semantic node by default; an explicit role/name
creates a stable-ID node (for example Status).

Status base now owns only theme-independent defaults/motion validation. Tag style
resolution and palette choices live in components. Marker styled rendering adds
existing `cui_content` spinner dependencies. The base links only math.
The Notification manager and both card presenters are described below.


## Keep a status caption beside a growing document

In retained C, place a `CUI_BRIDGE_MARKER` or `CUI_BRIDGE_SHIMMER` beside a
TextView in a definite Row, or above or below it in a definite Column. Set
TextView's width and height to `-1` to fill the remaining space. The Row
reserves the built-in caption width and the Column reserves its measured
height before submitting the document. A window resize or a change to scoped
font size and line height takes effect on that frame.

```c
/* app has no root yet. A root Column uses the window extent. */
cui_bridge_node page, status, preview;
cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "page", &page);
cui_bridge_node_create(app, page, CUI_BRIDGE_SHIMMER, "sync-status", &status);
cui_bridge_set_text(app, status, "Synchronizing workspace");
cui_bridge_node_create(app, page, CUI_BRIDGE_TEXT_VIEW, "preview", &preview);
cui_bridge_set_text(app, preview, "## Project notes\n\nYou can read while the sync runs.");
cui_bridge_set_visual_size(app, preview, -1, -1);
```

Marker uses its ordinary width of 480 logical units. Shimmer uses the
caption's natural text width. If the caption and document only fit when
stacked, use a [pane breakpoint](RESPONSIVE_LAYOUT.md). Use a regular wrapping
Label when the caption itself needs to fit narrower widths.

## Notification

Retained C applications can place inline controls in named Body and Actions
columns. The slots keep the existing stack and control events.
[Retained composition guide](NOTIFICATION_COMPOSITION.md)

Initialize `cui_notification_state` with application-owned entry storage (1–128
entries), settings, and optional host hooks. Initialize each descriptor with
`cui_notification_default`, assign a nonzero `{type,key}` ID, then push it with
monotonic host seconds. Distinct keys can share an application type; exact-ID
close and type-wide close are separate operations. Anonymous IDs are generated
by the application. A repeated ID replaces its entry, moves it to newest, and
restarts enter and timeout; replacement does not fire the old close callback.
Capacity rejection and rejected host delivery leave the manager unchanged.

Descriptors, strings, callback code, and callback users are borrowed. They remain
valid while an entry is mounted, and while its system registry record remains
registered. An auto-hidden in-app toast can still have an OS record, so its close
callback does not by itself end these borrowed lifetimes. An explicit dismiss,
clear, replacement, or registry aging ends the corresponding registry borrow.
Do not initialize, push, or advance the same manager from a render callback;
queue structural changes until `cui_end_frame` completes, so tracked retained
bounds still refer to the same entries. Callbacks may request
`cui_notification_dismiss`; action callbacks choose whether to dismiss.
Custom rendering receives a reserved ID, font/color, and opacity; multiply custom
paint alpha by that opacity. No callback or label is retained by core beyond its
ordinary frame semantics.

The pure base manager matches frozen lifecycle rules: 400ms enter, five seconds
present for autohide, then 200ms exit. Each advance crosses at most one phase;
excess time at a phase boundary is discarded. Present timers pause together when
any stack is hovered or contains keyboard focus, including arbitrary custom
children through core focus-scope ancestry. Enter/exit continue while paused.
Window activity is not a pause input. Persistent-only settled stacks have no
wake deadline. Close callbacks fire after exit removal, once. Manual dismissals
remain mounted while ending; visible selection is the newest global
`max_visible` active entries plus every ending entry. It is then grouped into
separate stable stacks for all eight supported anchors.

Render once per frame after application content with `cui_notifications`, a
stable overlay ID, explicit viewport, and host seconds. Schedule the returned
absolute wake deadline and invalidate at that deadline. Per-card placement
can override global settings. Defaults are top right, width 382, ten visible
active entries, margins 16, and top margin 48 (16 plus the reference 32px title
bar); hosts without a title bar can set top margin 16. Auto height is measured
through retained bounds and schedules a follow-up frame when it changes; fixed
height is optional. Entry arrays and state must remain alive through frame end.

Collapsed stacks show three layers, 14px peeks, and 5 percent width reduction
per layer; expanded stacks use actual heights and 14px gaps. A taller rear card
contributes to collapsed stack height. Stack height, item offset, width, and
visibility use bounded critically damped springs with reference 400ms response,
0.1px geometry settling and 0.001 visibility settling. Enter/exit use the
reference cubic Bezier curve and 16px directional slide. Reduced motion uses
settled geometry and static transition paint while retaining lifecycle deadlines.
Body clicks dismiss before calling the click handler. Close buttons appear on
hover or expanded keyboard focus. Middle clicks require matching down/up inside
the card; cancelled captures do not dismiss. Built-in action buttons keep their
own focus and do not automatically dismiss. Titles, messages, custom content,
custom action controls, typed intent icons and custom icon text compose together.
A typed intent selects its corresponding decorative SVG and theme color.
An untyped notice can use the borrowed `icon` text.

Use `cui_notifications_responsive` for wrapping and keyboard or touch Close.
The newest toast at each placement always offers Close, including a passive
notice with no action or clickable body. Expanding the stack reveals the
remaining Close controls. An exiting card is inert. Close normally occupies a
28 px square in its own corner lane, with the lane reserved throughout the
transition. Body text wraps at the allocated width and titles default to semibold.
The action moves below the body when its inline position would leave less than
six em for the text. Keep a custom action within its available slot and use auto
height for notices that can reflow. Fixed-height cards can clip long content.
Both presentations apply the supplied viewport width on the current frame.
During stack expansion or collapse the card widths scale with the available
space while the current transition continues.

```c
cui_notification_advance next;
if (cui_notifications_responsive(ui, scope, theme, &notifications,
                                 viewport, now_seconds, &next)) {
    /* Schedule next.next_wake_seconds using the application's event loop. */
}
```

Submit one renderer per stack and frame. `cui_notifications`,
`cui_notifications_checked` and `cui_root_render` use the original presentation,
including hover or focus to reveal Close. A C application that binds the stack to
Root can opt into responsive cards and receive the wake deadline through
`cui_root_render_with_options`. Both presentations use the same manager, callbacks,
logical IDs, shadow policies and scheduling contract. Retained language builders
can opt into responsive cards per app with a compatible bridge. They can also
attach one styled Button action. Action cards use their own bounded action row,
and Button activation leaves the card open. Retained cards default to persistent.
Use the optional auto-hide setting before an opening to opt into the same
five-second timer and receive the queued Close event after exit.
[Root example](ROOT.md#responsive-notifications) · [Retained Notification guide](BINDING_BUILDERS.md#notification-cards)

### Style notification text

Set `cui_set_text_defaults_v2` on an open box before submitting the stack.
The built-in title and message pick up the box's size, face, weight, tracking,
line height and foreground. The responsive card wraps using those metrics and
reserves room for the Close button. The built-in action keeps its Small button
font size. The legacy presenter uses its original card layout. A scoped
foreground fades with the card. Custom callbacks still receive their existing
theme-based font size and faded foreground arguments.

The WASM Notification preview has a **Shared typography** option. For retained
C, set the scope on the card or on an ancestor [in the Reports workspace](NOTIFICATION_COMPOSITION.md#set-the-cards-typography-in-retained-c).

### Observe activations in C

Use `cui_notifications_with_events` to observe a card, its built-in action,
or its Close button. Each control record reports the exact notification ID
and built-in control ID. The event's metadata target is the stack. The
observer alone does not make a passive card interactive. The descriptor's
`on_click` still controls whether the card acts as a Button.

```c
#include <cui/cui_status.h>

static void remember_activation(void *user, const cui_notification_activation_event *event) {
    *(cui_notification_activation_event *)user = *event;
}

bool draw_observed_notices(cui_context *ui, const cui_theme *theme,
                           cui_notification_state *notices, cui_rect viewport, double now,
                           cui_notification_activation_event *last_activation,
                           cui_notification_close_handler on_close, cui_notification_advance *next) {
    return cui_notifications_with_events(
        ui, cui_id_from(ui, "workspace-notices"), theme, notices, viewport, now, true,
        (cui_notification_handlers){.activation = {remember_activation, last_activation},
                                    .close = on_close}, next);
}
```

Each active control emits at most one record per submission. With one input,
check `metadata.flags` for the copied pointer, keyboard or accessibility
activation. Several inputs on one control share one record with their count
and frame. The batch has no single input source, event index or snapshot.
Records are borrowed during dispatch and can be copied by assignment.

The action observer runs after the action callback. The action still
allows application code to dismiss the toast through `cui_notification_dismiss`.
Card activation follows the existing dismiss-and-click sequence. Close
activation runs at the same dismissal point, after the card observer when
both accept input. The completed close arrives independently after exit.
Perform a side effect via one chosen callback path. Custom child buttons
and other controls keep their own event APIs. The geometry-based middle
button shortcut produces the same eventual completed close.

Use `cui_root_render_with_notification_events` with a stack bound to Root.
If the platform host reports a system response, use
`cui_notification_system_click_observe` to receive `SYSTEM` after host and
legacy callbacks. An unknown system ID emits no event. This host boundary
supplies the logical ID but has no originating Core control or input frame.

### Observe completed closes in C

Use `cui_notifications_observe` once per frame to receive each in-app toast
after it exits. Pass `true` for responsive cards. This example passes the
application's latest-event storage into the callback and preserves the
same wake deadline as `cui_notifications_responsive`.

```c
#include <cui/cui_status.h>

static void remember_close(void *user, const cui_notification_close_event *event) {
    *(cui_notification_close_event *)user = *event;
}

bool draw_notices(cui_context *ui, const cui_theme *theme, cui_notification_state *notices,
                  cui_rect viewport, double now, cui_notification_close_event *last_close,
                  cui_notification_advance *next) {
    return cui_notifications_observe(
        ui, cui_id_from(ui, "workspace-notices"), theme, notices, viewport, now, true,
        (cui_notification_close_handler){remember_close, last_close}, next);
}
```

Initialize `last_close` to zero in application storage before the first
frame. A nonzero `metadata.target` marks a received event and identifies the
stack. The two-word `id` is the original notification ID. `cause` distinguishes
`CUI_NOTIFICATION_CLOSE_TIMEOUT` from `CUI_NOTIFICATION_CLOSE_EXPLICIT`.
Explicit exit includes user dismissal, programmatic dismissal and any
system response that explicitly closes an in-app copy. The event carries
the completion frame when available. The initiating gesture or host request
may have occurred earlier. The observer reports neither an input index nor
an input source. Check the metadata flags before reading frame evidence.

The legacy `on_close` runs first, after removal. The observer follows for that
same removal before the loop advances another item. Several removals can
complete in one call, including invisible entries. The callback record is
borrowed and a structure assignment retains it. Handler and userdata are
borrowed for the call. Applications can queue structural changes and apply
them after frame end. Use either the callback or the aggregate result for a
given side effect. A result read does not replay dispatch.

For a drawing-free manager use `cui_notification_update_observe` with a
stable stack ID and the same handler. With Root, use
`cui_root_render_observe_notifications` and the usual
`cui_root_render_options`. Root supplies its derived stack ID. A system-only
registration can be retracted without removing an in-app toast. Retained C
can also read the cause of a queued Close and observe built-in card and Close
activations. The language builders retain their existing queued views.
[Retained Notification events](NOTIFICATION_COMPOSITION.md#observe-activation-and-completed-close-in-retained-c)

To use OS delivery, explicitly configure portable host `send`, `retract`, and
`activate` callbacks and select System or Both delivery. No native OS adapters are
provided by this module. A failed/missing send callback rejects the push. Host
code owns OS availability, stable namespaced tags, activation, and cross-window
ownership. Report OS responses through `cui_notification_system_click`; unknown
or aged-out IDs are ignored. A separate registry retains the newest 100 system
records, including records whose in-app toast auto-hid. Auto-hide does not retract
OS delivery. Explicit exact/type/clear dismissal retracts it; response activates
the host window, retracts, closes any in-app toast, and calls the click handler.

Base status links only math; styled Notification additionally uses core,
existing components buttons, content spinner, and status base. No allocation,
platform, renderer, or default-theme implementation is required by the base.
The default shadow uses bounded rounded layers. The opt-in shadow policy
submits two geometrically blurred drop shadows to supported renderers.
Custom content can supply its own icons and typography.
[Notification shadow settings](NOTIFICATION_SHADOWS.md)

Notification cards consume independent `theme.popover` and `theme.radius_lg` tokens for card fill, corners and shadow shape. Marker default highlight now uses the frozen perceptual blend and lightness fallback; exact custom highlight remains supported.


Standalone Shimmer uses `cui_shimmer_text` with caller-owned retained bounds and
`cui_shimmer_options_default`. It paints the unchanged base glyphs plus twelve
clipped highlight layers, using the same alpha-aware perceptual highlight as
Marker. Custom highlight alpha multiplies layer opacity. Duration, relative or
absolute spread, reverse, once and reduced motion follow the frozen source.
`cui_base_shimmer` returns the next deadline in elapsed animation seconds, or
zero when settled. Keep the start time and current time in double precision on
the same monotonic clock. Subtract the start time when setting `now_seconds`
and add it to a positive deadline when scheduling a host-clock wake. Explicit IDs
allow identical sibling labels to animate independently. Set shared size, tint,
face and line height with `cui_set_text_defaults_v2` on the containing box.
`font_size` and `custom_color` can override the scoped size and tint per instance.
Optional maximum width clips the base text and all highlight layers at the same
glyph positions, including the first frame after a resize. Default Label semantics
can be disabled with role None. State must live through `cui_end_frame`.

```c
cui_begin_box(ui, cui_id_from(ui, "loading-text-style"), (cui_box){0});
cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
    .fields = CUI_TEXT_DEFAULT_WEIGHT | CUI_TEXT_DEFAULT_LINE_HEIGHT,
    .style = {.weight = CUI_TEXT_WEIGHT_MEDIUM}, .line_height = 32,
});
cui_shimmer_options loading = cui_shimmer_options_default();
loading.font_size = 24;
loading.now_seconds = elapsed_seconds;
loading.max_width = available_width;
cui_shimmer_text(ui, id, &theme, &state, cui_string("Loading content"), loading);
cui_end_box(ui);
```

Shimmer supports one style per single line. Rich text runs, wrapping and
ellipsis remain open. Reduced-motion text stays visible and settles without
continuous redraw.
