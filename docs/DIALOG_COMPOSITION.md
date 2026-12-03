# Dialog and AlertDialog composition

Compose Dialog and AlertDialog with six independent slots. Styled C Root can
mount both automatically. The retained C bridge and the Python, JavaScript,
TypeScript, Go and Rust builders expose the same slots. The immediate C API
offers a synchronous decision callback. The retained APIs deliver queued Button
clicks and dialog close results.

Use headers, sources, SDK and generated resources from one matching revision. See
the [beta roadmap](../BETA_VERSION_ROADMAP.md#active-work-and-acceptance-gaps) for
release and platform validation.

## API and ownership

The authoritative declarations are
[`cui_dialog_composition.h`](../include/cui/cui_dialog_composition.h) and
[`cui_dialog_composition_styled.h`](../include/cui/cui_dialog_composition_styled.h).
The latter adds the Styled action helper and includes standard component types.

| Operation | Base | Styled |
| --- | --- | --- |
| Initialize caller storage | `cui_dialog_layout_init_v1` | Same |
| Open/reset a closed owner | `cui_dialog_open_v1` | Same |
| Resolve default sizing | `cui_dialog_sizing_default_v1` | Same |
| Submit complete tree | `cui_base_dialog_compose_v1` | `cui_dialog_compose_v1` |
| Submit owner action | `cui_base_dialog_action_v1` | `cui_dialog_action_v1` or `cui_dialog_action_focus_v1` |
| Inspect resolved slot style | `cui_dialog_slot_style_v1_get` | Same |
| Balanced child wrapper | `cui_dialog_slot_begin_v1` / `cui_dialog_slot_end_v1` | Same |

Retain one `cui_surface_state` and one `cui_dialog_layout_v1` for each Dialog or
AlertDialog. Initialize the surface with `CUI_SURFACE_DIALOG` or
`CUI_SURFACE_ALERT`, then initialize its layout. Use `cui_dialog_open_v1` for every
closed-to-open transition, including close/reopen between frames. Already-open
calls do not reset scroll. Existing `cui_surface_open` behavior is unchanged;
it does not perform the new layout reset protocol.

Call compose between `cui_begin_frame` and `cui_end_frame`. Compose owns all
structural begin/end calls, focus scope and callbacks. There is no new manual
top-level begin/end route. Submit a layout at most once per ordinary frame; do
not recursively compose the same layout. Distinct nested owners are allowed.

The surface, layout and their borrowed offset/bounds storage must remain alive
through `cui_end_frame`. Do not edit private bookkeeping fields. The layout binds
to its context; reinitialize only while unmounted before rebinding. Descriptor,
slot-user and refinement pointers are read during compose. Emitted strings,
images and other resources retain their ordinary Core frame/draw lifetimes.
A callback token is valid only inside its active callback; never store it.

## Six independent slots

Callbacks run once in enum order, while the owner remains open. Core may measure
text repeatedly; it does not replay application composition.

| Slot | Default when no `present` or `omit` bit | Layout role |
| --- | --- | --- |
| `CUI_DIALOG_HEADER` | Absent | Intrinsic region, independent of Title |
| `CUI_DIALOG_TITLE` | Wrapped `name` when nonempty | Intrinsic label region |
| `CUI_DIALOG_DESCRIPTION` | Wrapped `description` when nonempty | Intrinsic region |
| `CUI_DIALOG_CONTENT` | Absent | FLEX1 with intrinsic minimum |
| `CUI_DIALOG_BODY` | Absent | FLEX1 with zero minimum; scrolling children |
| `CUI_DIALOG_FOOTER` | Absent | Separate intrinsic row outside Inner clip |

Set a slot's `present` bit to invoke its callback. `present` plus a NULL callback
means authored empty, including an empty Content/Body allocation. `omit` suppresses
the slot and string fallback; masks cannot overlap or contain unknown bits. An
omitted Body has no Body callback, scroll semantics or scrollbar. Header never
suppresses Title or Description. To compose Description inside a custom Header,
set the independent Description's `omit` bit and use a balanced manual child
wrapper inside Header. Manual wrappers cannot span callbacks.

`name` and `description` supply explicit accessibility text. Arbitrary visual
callback children do not replace those strings. The composition links the owner to its
Title label only when the Title wrapper is admitted. Caller-created child IDs
must be distinct from structural IDs; use stable IDs from the owning context.

## Sizing, styling and placement

Recompute `cui_dialog_sizing_default_v1` from the current viewport each frame,
then apply explicit overrides. In this route `sizing` alone owns Panel width and
height; `cui_surface_options.width/height` are inactive. Defaults are width420,
AUTO intrinsic height, minimum96, viewport-bounded finite maximum, and
`CUI_DIALOG_SOURCE_TOP`. The source96 minimum wins over a smaller usable maximum;
the default resolver normalizes the effective maximum accordingly. Nonpositive
usable width or height is rejected; do not silently skip failed submission.

`CUI_DIALOG_CENTERED` selects current-size centering. Source-top defaults to
viewport-height/10 and can take explicit preferred-top/layer-offset fields. The
submitted current tree determines placement; previous completed bounds are not
used to paint or allocate current geometry.

Content and Body have separate `cui_scroll_region_sizing_v1` policies: FLEX1,
FIT or FIXED, explicit minimum policy and finite bounds. Preserve their distinct
default minima. Content can exceed its Inner allocation and be clipped while
Footer retains its independent position. An oversized Footer can overflow the
bounded Panel; this source policy does not convert Outer into a scroll owner.
Body alone scrolls. The two FLEX1 peers use equal zero-basis allocation after
minimum freezing. AUTO sizes the Panel from their combined intrinsic demand;
it does not promise each peer receives its own natural height. For example, a
short status Content can grow while a taller Body scrolls. This is the reviewed
source policy, not stale first-frame geometry. For a status region that should
stay intrinsic, explicitly set `sizing.content_sizing.mode = CUI_SCROLL_REGION_FIT`
after resolving defaults, leaving Body FLEX1. The gallery Dialog uses this
application policy: status may wrap at narrow widths, short Body fits, and long
Body still scrolls. Do not change the global FLEX1 default to obtain that choice.

This is a bounded Y constraint route, not a general layout
solver: widths must remain independent of allocated Y. See
[`SCROLL_LAYOUT.md`](SCROLL_LAYOUT.md) for admission and failed-frame behavior.

Use `cui_dialog_refinement_v1` to override masked Panel background, border,
radius, padding, gap and border width, or each slot's foreground, font size,
padding, gap and alignment. Zero reserved fields; initialize `struct_size` and
`version` with `sizeof` and `CUI_DIALOG_COMPOSITION_VERSION_1`. Unknown fields and
invalid active floats fail validation. Base starts with neutral styles; Styled
resolves theme values before explicit refinements. Supply the same theme to
Styled compose and Styled actions.

### Share typography with a composed dialog

Set typography on the containing box before calling Base or Styled compose.
The built-in Title and Description use the scoped face, size, line height and
ordinary foreground. Title keeps at least semibold weight. An active
slot font-size or foreground refinement takes precedence for that slot.
The resolved size and foreground are available to callbacks through
`cui_dialog_slot_style_v1_get`. Custom slots own their text rendering and
control placement.

```c
cui_begin_box(ui, typography_scope, (cui_box){0});
(void)cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
    .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_FONT_SIZE |
              CUI_TEXT_DEFAULT_LINE_HEIGHT,
    .style = {.family = reading_family}, .font_size = 21, .line_height = 29
});
(void)cui_dialog_compose_v1(ui, theme, layout, options, &sizing, &composition);
cui_end_box(ui);
```

AUTO height and Footer position reflect those wrapped lines in the same
frame. Both fallback slots reserve trailing space when Close is shown, so
their text clears the icon. Authored Header and Title content must leave its
own room for Close. AlertDialog hides this control by default.

In retained C, set `cui_bridge_set_text_defaults_v2` on an ancestor Row or
Column of the composed modal. Use a font family registered with the host.
The Dialog and AlertDialog gallery previews offer **Larger type** and
copyable C examples.
[Typography guide](TYPOGRAPHY.md#share-typography-with-a-box)

### Set the modal backdrop

Dialog and AlertDialog share the backdrop style. Set
`composition.refinement` to `&style.base` before submitting the frame.
Base and Styled borrow the style during submission. Keep it with the
composition descriptor for as long as Styled Root mounts the dialog.

```c
const cui_dialog_refinement_v2 style = {
    .base = {.struct_size = sizeof style, .version = CUI_DIALOG_REFINEMENT_VERSION_2},
    .fields = CUI_DIALOG_BACKDROP_COLOR_V2,
    .backdrop = {16, 32, 52, 128},
};
composition.refinement = &style.base;
```

The backdrop covers the viewport behind the panel. Leave the field
unset for the default dim, or set the alpha to zero for a transparent
modal. Focus trapping and outside dismissal follow the dialog's policy
at every opacity. A nested dialog paints its backdrop over the lower dialog.

### Scroll the body

Core layout record V2 is unrelated to draw ABI2/background negotiation. This
route uses ordinary V1 drawing and real track/thumb nodes; it does not require
another renderer ABI. Body scrolling keeps Footer fixed. Wheel scrolling
remains available with hidden bars. After an adjacent displayed frame, Tab and
Shift+Tab scroll Body to reveal a newly focused child. The Footer stays in
place. The reveal uses current layout, including content changed in the
same frame. Manual scrolling can still move a child with unchanged focus
offscreen. Nested scrollers keep their own offset.

A mounted control within a measured scrolling Body also accepts
`CUI_ACCESSIBILITY_SCROLL_INTO_VIEW`. This keeps keyboard focus, Header and
Footer in place. Base and Styled composed Dialog and AlertDialog and their
retained C route share this behavior, including with hidden scrollbars. The
current Body extents clamp the applied offset if content changes. The
application can override it by changing `surface.body_scroll` between frames.
[Action timing and edge placement](ACCESSIBILITY_ACTIONS.md#scroll-into-view)

## Actions, timing and failure

Base action requires a caller-submitted box with the same ID. Styled action
submits the standard button. Return values report the underlying interaction or
button activation; **an activation can be vetoed** and need not mean the owner
closed. Standard Styled button callbacks run before the owner action reducer.
CONFIRM/CANCEL/CLOSE map to ACCEPTED/CANCELLED/CLOSED. The existing synchronous
`decide` callback may veto; accepted close restores focus and calls `on_close`
through existing surface behavior. No queued veto or global Enter mapping is
introduced. `cui_surface_request_close` remains deferred to the next ordinary
update; it is not an immediate between-frame close callback.

Use `cui_dialog_action_focus_v1` to choose the keyboard focus mode for a Styled
action. It submits the same Button and runs the same action reducer in order.
Use `cui_dialog_action_surface_v1` to add Button phase callbacks to the same
Styled action. For retained Footer actions, set focus treatment and copied
phase paint on the Button handle.
[Immediate focus modes](BUTTON_STYLES.md#choose-how-keyboard-focus-appears) ·
[Retained Button paint](BUTTON_STYLES.md#configure-copied-paint-in-retained-c)

Use `cui_dialog_action_surface_v2` to submit a named Styled Footer action
with a Button background palette. In retained C, set the brush on the
Button handle with `cui_bridge_button_set_background_v1`. Both routes use the
same action, guard and close ordering. [Draw V2 guide](BRIDGE_DRAW_V2.md)

Slot/action/decide/on_close callbacks may close the owner through supported
helpers. Stop emitting application children after that close. They must not free
or reinitialize the active layout/surface/context, or invalidate borrowed strings
or offset storage. Remove owned storage only after `cui_end_frame`. Earlier
callback effects are not rolled back when a later callback closes or fails.

The new route uses `surface.body_viewport`, `body_content` and `body_maximum`
only as admitted previous-input caches, refreshed before ordinary input
reduction and cleared when not admitted. Current completed ranges come from the
Body semantic after successful end_frame; current rectangles come from
`layout.completed`. These state cache fields are not a current-paint oracle.

Input uses the previous valid completed snapshot. Composition admits previous Body
geometry only for an adjacent successful submission in the same open lifetime.
When there is no such snapshot, composition calls
`cui_discard_previous_scope_input` before invoking slot callbacks. It consumes
events routed to the previous owner or its nested scopes and cancels their
pending activations separately. It releases their held mouse and key captures
and blocks their in-flight touch contacts until lift. The first composed frame
still paints enabled controls and restores normal focus. Subsequent events use
the newly published layout. Use `cui_dialog_open_v1` for each new lifetime.

This applies to C Base and Styled Dialog and AlertDialog, including caller-authored
controls. Core keeps event targets available for inspection. Application-owned
gesture models remain the application's responsibility. Use the
[Root mounting API](ROOT.md#mount-a-composed-dialog-or-alertdialog) to submit
this composition from the window's Root. The retained APIs are described below.
For a Sidebar inside a slot, [set a positive height or fill a fixed-height Row](SIDEBAR.md#put-a-sidebar-inside-a-composed-dialog).
Native window-service integration remains open.

Inspect both `cui_dialog_submit_result` and the error after `cui_end_frame`.
`valid=false` rejects a descriptor or reports a later submission failure;
`submitted=false` can also mean the owner is closed. An early valid result does
not guarantee the later Core constraint calculation succeeds. An errored opt-in
frame has no valid current geometry/draw promise; do not present its draw list.
Clear/correct errors according to Core recovery, then submit a new frame. Never
retry compose in the same ordinary frame or assume callbacks were rolled back.
`layout.completed[10]` is meaningful only after successful end_frame while the
owner remains open: Panel, Header, Title, Description, Content, BodyViewport,
BodyContent, Footer, Outer, Column. These are borrowed tracking destinations,
not an input cache to be copied back into current paint geometry.

Present-part rectangles remain retained across ordinary submissions so unchanged
tracked bounds do not request another frame. Omitted parts clear their rectangles;
a new open lifetime resets all retained rectangles. A successful stable Dialog
can quiesce after input and bounded animations settle. Auto-hide fading may request
frames while active; focused scrollbar visibility does not itself require an
endless redraw loop. Failed opt-in frames still provide no valid current geometry.

## Complete source example

This small native headless program composes its first open frame, renders to a
software buffer, then tears down after end_frame. The extracted example passed
a strict C11 build and a private-Xvfb headless Inter Regular/Bold run. A host application calls the
frame code repeatedly and queues its real input before begin_frame. Pass actual
regular and semibold font paths; the program does not download fonts or open a
window. The example uses Header, Title and Description independently, Content,
Body and Footer. Static text outlives the frame.

```c
#include "cui/cui_dialog_composition_styled.h"
#include "cui/cui_software.h"
#include "cui/cui_text.h"
#include <stdio.h>

typedef struct {
    cui_surface_state surface;
    cui_dialog_layout_v1 layout;
    cui_theme theme;
    unsigned confirmations;
    bool closed;
} demo;

static bool decide(void *user, cui_surface_result result) {
    demo *d = user;
    if (result == CUI_SURFACE_ACCEPTED)
        ++d->confirmations;
    return true; /* Return false here to veto synchronously. */
}
static void on_close(void *user, cui_surface_result result) {
    (void)result;
    ((demo *)user)->closed = true; /* No storage removal here. */
}
static void header(cui_context *ui, const cui_dialog_frame *frame, void *user) {
    (void)frame;
    demo *d = user;
    cui_label(ui, &d->theme, cui_string("Workspace settings"));
}
static void content(cui_context *ui, const cui_dialog_frame *frame, void *user) {
    (void)frame;
    demo *d = user;
    cui_label(ui, &d->theme, cui_string("Changes apply to this workspace."));
}
static void body(cui_context *ui, const cui_dialog_frame *frame, void *user) {
    (void)user;
    cui_dialog_slot_style_v1 style;
    if (!cui_dialog_slot_style_v1_get(frame, CUI_DIALOG_BODY, &style))
        return;
    (void)cui_text_paragraph_colored(
        ui, cui_string("This body wraps at the current width. Longer content "
                       "scrolls without placing the independent Footer inside it."),
        style.font_size, style.foreground, style.font_size * 1.25f,
        (cui_text_style){0}, true, NULL, 0);
}
static void footer(cui_context *ui, const cui_dialog_frame *frame, void *user) {
    demo *d = user;
    (void)cui_dialog_action_v1(
        ui, frame, &d->theme, cui_id_from(ui, "demo-cancel"), cui_string("Cancel"),
        CUI_DIALOG_CANCEL, (cui_button_options){0});
    if (!d->surface.overlay.open)
        return;
    (void)cui_dialog_action_v1(
        ui, frame, &d->theme, cui_id_from(ui, "demo-confirm"), cui_string("Save"),
        CUI_DIALOG_CONFIRM, (cui_button_options){0});
}
int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s regular-font semibold-font\n", argv[0]);
        return 2;
    }
    int status = 1;
    cui_font *font = cui_font_open(argv[1]);
    if (!font)
        return 1;
    if (!cui_font_register_style(
            font, (cui_text_style){.weight = CUI_TEXT_WEIGHT_SEMIBOLD}, argv[2])) {
        cui_font_close(font);
        return 1;
    }
    cui_context *ui = cui_create((cui_config){
        .width = 640, .height = 480,
        .measure = cui_font_measure, .measure_styled = cui_font_measure_styled,
        .measure_user = font, .font_metrics = cui_font_get_metrics,
        .text_geometry = cui_font_text_geometry,
        .text_geometry_line = cui_font_text_geometry_line,
        .text_capabilities = cui_font_text_capabilities()});
    cui_software *renderer = ui ? cui_software_create(640, 480, font) : NULL;
    if (!ui || !renderer)
        goto cleanup;
    demo d = {.theme = cui_theme_light()};
    cui_surface_init(&d.surface, cui_id_from(ui, "demo-dialog"), CUI_SURFACE_DIALOG);
    if (!cui_dialog_layout_init_v1(&d.layout, &d.surface) ||
        !cui_dialog_open_v1(ui, &d.layout, 0))
        goto cleanup;
    cui_surface_options options = {
        .viewport = {0, 0, 640, 480}, .margin = 16,
        .decide = decide, .decision_user = &d,
        .on_close = on_close, .close_user = &d};
    cui_dialog_sizing_v1 sizing;
    if (!cui_dialog_sizing_default_v1(options, &sizing))
        goto cleanup;
    cui_dialog_composition_v1 composition = {
        .struct_size = sizeof composition,
        .version = CUI_DIALOG_COMPOSITION_VERSION_1,
        .present = (1u << CUI_DIALOG_HEADER) | (1u << CUI_DIALOG_CONTENT) |
                   (1u << CUI_DIALOG_BODY) | (1u << CUI_DIALOG_FOOTER),
        .name = {"Notification preferences", 24},
        .description = {"Choose how to stay informed.", 28},
        .slots = {
            [CUI_DIALOG_HEADER] = {header, &d},
            [CUI_DIALOG_CONTENT] = {content, &d},
            [CUI_DIALOG_BODY] = {body, &d},
            [CUI_DIALOG_FOOTER] = {footer, &d}}};
    if (!cui_begin_frame(ui, 640, 480, 0.016f))
        goto cleanup;
    cui_dialog_submit_result result =
        cui_dialog_compose_v1(ui, &d.theme, &d.layout, options, &sizing, &composition);
    cui_draw_list draw = cui_end_frame(ui); /* d and all borrowed data still live */
    if (result.valid && result.submitted && cui_last_error(ui) == CUI_OK &&
        cui_software_render(renderer, &draw, (cui_color){240, 240, 240, 255}))
        status = 0;
cleanup:
    cui_software_destroy(renderer);
    cui_destroy(ui);
    cui_font_close(font);
    return status;
}
```

For AlertDialog, initialize with `CUI_SURFACE_ALERT`, provide the desired Header
and Footer callbacks, and omit Body when there are no children. The legacy
`cui_alert_dialog` and surface begin/footer/end helpers remain available.

The intended source CMake consumer links `cui`, `cui_text` and `cui_software` from
the same checkout (native text requires the repository's pinned/configured
FreeType/HarfBuzz prerequisites). For example, after saving the program as
`dialog_demo.c`, use a separate consumer CMake project with:

```cmake
cmake_minimum_required(VERSION 3.20)
project(dialog_demo C)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CUI_BUILD_NATIVE ON CACHE BOOL "" FORCE)
add_subdirectory("/absolute/path/to/matching/cui" cui)
if(NOT TARGET cui_text)
  message(FATAL_ERROR "Configure CUI native shaped-text prerequisites first")
endif()
add_executable(dialog_demo dialog_demo.c)
target_link_libraries(dialog_demo PRIVATE cui cui_text cui_software)
```

The extracted C example has run with real Inter fonts. The standalone consumer
CMake recipe and generated-header/SDK alternatives require their own validation. Do not combine this draft's header with an older installed
library. The source metadata/guide registration to keep synchronized before release is:
Dialog and AlertDialog entries in `docs/component-usage.json` and their matching
human Usage paragraphs; supplemental header authority and Base/Styled limitations;
consumer skill guidance; canonical SDK, amalgamation and skill generation; and
meaningful configured source/distribution/offline-resource checks. Keep all78
manifest entries. See the exact pending-gate receipt in
[`dialog-six-slot-source-checkpoint.json`](validation/dialog-six-slot-source-checkpoint.json).

## Compose a retained C dialog

Create a `CUI_BRIDGE_DIALOG` or `CUI_BRIDGE_ALERT_DIALOG`, then opt in with
`cui_bridge_dialog_configure_v1` while it is closed. The bridge copies configuration
and owns each slot and descendant until removal. Create slots in any order. Add
ordinary controls with `cui_bridge_node_create`, using the returned slot as the
parent. Dialog's ordinary direct children share the scrollable Body with a named
Body slot. Give the owner a text label and description for accessibility even
when supplying visual Title and Description children.

A custom Footer replaces AlertDialog's default Confirm and Cancel buttons.
Mark direct Footer Buttons or children of its Action-mode ButtonGroup with `CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1`,
`CUI_BRIDGE_DIALOG_ACTION_CANCEL_V1` or `CUI_BRIDGE_DIALOG_ACTION_CLOSE_V1`.
Drain the ordinary Button click and the owner's typed `CUI_BRIDGE_NOTIFY_LIFECYCLE`
from the same queue. Use the owner's `payload.surface_result` for the outcome
and perform each side effect once. Use a guarded dialog to validate before
closing. `cui_bridge_set_open(app, dialog, 0)` schedules
`CUI_BRIDGE_SURFACE_CLOSED` for the next admitted submission. Immediate C
continues to offer a synchronous decision callback.

### Mount Settings in the Body

A named Body can host a sized retained Settings pane, including its live
description controls. Closing the dialog retires an open description popup
without changing its value. See [Settings in a dialog](SETTINGS.md#mount-settings-in-a-dialog).

### Stack Body panes when the dialog narrows

In an ordinary retained C layout, create two Columns in the named Body of a
composed Dialog or AlertDialog. Put a TextView in the reading Column and
buttons or other controls in the actions Column. Set their minima and give the
reading pane the extra width.

```c
#include "cui/cui_bridge.h"

cui_bridge_status fit_review(cui_bridge_app *app, cui_bridge_node body,
                             cui_bridge_node reading, cui_bridge_node actions,
                             cui_bridge_node report) {
    cui_bridge_status status = cui_bridge_set_visual_size(app, report, -1, 160);
    if (status != CUI_BRIDGE_OK)
        return status;
    status = cui_bridge_set_gap(app, body, 12);
    if (status != CUI_BRIDGE_OK)
        return status;
    const cui_bridge_responsive_pane_v1 panes[] = {
        {.pane = reading, .minimum = 280, .grow = 1},
        {.pane = actions, .minimum = 150},
    };
    return cui_bridge_set_responsive_panes_v1(app, body, panes, 2);
}
```

At 442 logical units of inner width or more, the actions pane stays 150
units wide. Below that, both panes fill the width and stack in child order.
The breakpoint uses the current dialog width after panel, slot and any
extra Body container padding. Use `cui_bridge_set_container_layout_v1`
for extra padding inside the styled slot. Ordinary direct Dialog children
share the scrolling Body and sit outside this pane layout.
Component-managed lineages such as Command slot content retain their own
layout restrictions.

The report wraps in the same frame. Its selection and the focused control
keep their identity as the panes move. The Footer stays outside the
scrolling content. Clear the policy with `NULL, 0` to restore the Body's
ordinary Column layout. To keep that Column at the available width, call
`cui_bridge_set_visual_size(app, body, -1, 0)`.

The [runnable C example](../bindings/bridge/examples/dialog_panel.c) uses
the same policy for preferences and explanatory text. Build it with
`cmake --build build --target bridge_dialog_panel_example` and run
`./build/bridge_dialog_panel_example --native third_party/inter/Inter-Regular.otf`.
Python, JavaScript, TypeScript, Go and Rust offer named slots. Their builders
currently omit the pane-policy setter.

### Place a choice or menu in the Footer

Add Select, Combobox, Menu or DropdownButton to the Footer as an ordinary
retained child. Add Item nodes to define its choices or commands. Handle
changes and commands from the control's own handle. Use the dialog's
completed Close notification for actions that depend on dismissal.
Escape dismisses an open child popup before the dialog and restores focus
to its trigger. When the app closes the dialog, open choice and menu popups
are dismissed silently, as are DatePicker, DateTimePicker and palette
ColorPicker popups. The close also withdraws nested retained Popover,
HoverCard and Tooltip panels. It emits the parent Close without a child
dismissal request or Change for the withdrawal. Reopening preserves child
values and clears the old popup state. A freshly focused or hovered trigger
can show its Tooltip normally. The surface restores focus to its own opener.
An animated Sheet withdraws these panels when its exit begins.

### Close a hierarchy of retained surfaces

Parent a confirmation Dialog or AlertDialog under the retained surface it
belongs to. Open it from a Button inside that surface. When the child itself
closes, it queues its own Close and restores focus to its opener inside the
parent.

When the parent accepts dismissal, it also retires open Dialog, AlertDialog
and Sheet descendants. This includes a confirmation mounted in Command's
Header, Footer or Empty slot. Closing a Sheet also retires any open choice
popup in an owned Settings description or Dock toolbar. The parent's Close
reports the result and focus returns to its eligible opener. Child retirement
is silent. The application
can still poll any child events delivered before teardown. Child controls and
their values are available when the application opens the child again.

In the [workspace preferences example](../bindings/bridge/examples/dialog_panel.c),
**Discard** opens a nested confirmation. **Keep editing** closes just that
confirmation. **Discard changes** requests a close on the parent and lets it
retire both panels. The parent Close drives the draft reset.
Run `build/bridge_dialog_panel_example` for the headless exercise or add
`--native FONT_PATH` with an SDL build.

### Restore focus after removing a retained surface

Call `cui_bridge_node_remove` when a panel or workspace subtree leaves the
tree. If an open Dialog, AlertDialog, Sheet, Popover or scoped HoverCard in
that subtree owns focus, the outermost removed scope with focus supplies
the return target. After the next successful layout, focus returns to its
opener when eligible. For a trapped Sheet inside a Popover, removing only
the Sheet returns focus to the Sheet's opener in the Popover. Removing the
Popover subtree returns focus to the Popover's own trigger.

A missing or disabled opener is skipped. A later click that moves focus
to a surviving control keeps that focus. Removing a surface generates no
Close event. Choose the ordinary close API when the application needs a
completed dismissal result. [Headless fixture](../tests/unit/test_bridge_dialog_composition.c)

### Guard dismissal in retained C

Add `CUI_BRIDGE_DIALOG_DISMISS_REQUESTS_V1` when configuring a composed
Dialog or AlertDialog. Escape, an enabled close icon or backdrop, default
actions, and named Confirm, Cancel or Close Buttons propose a result while
the dialog stays open. A named Button still queues its own Click first.
Each accepted activation can produce a proposal. Routed Escape and backdrop
input are handled before the slots, and Buttons report accepted activations
in submission order. Disabled and hidden controls and repeated Escape follow
the usual admission rules. The dialog stays modal until it closes.

```c
cui_bridge_dialog_config_v1 config = {
    .flags = CUI_BRIDGE_DIALOG_CENTERED_V1 | CUI_BRIDGE_DIALOG_DISMISS_REQUESTS_V1,
    .width = 380
};
require(cui_bridge_dialog_configure_v1(app, dialog, sizeof config, &config));
```

After each step, use `cui_bridge_poll_collection_notification_v2` with
`CUI_BRIDGE_COLLECTION_DIALOG_DISMISS_V2`. A `CUI_BRIDGE_NOTIFY_REQUEST` with
`CUI_BRIDGE_PAYLOAD_DIALOG_DISMISS` carries `payload.dialog_dismiss`, with
the proposed result, cause and optional input evidence. `CUI_BRIDGE_DIALOG_CLOSE_FOOTER_V1`
identifies a named Close action. For Confirm and Cancel, the corresponding
named Button's own Click provides its handle and role. Check the source
and frame-local index flags before reading the fields. Requests contain no
text and can be copied by assignment. Their handles and evidence are historical.

```c
const uint64_t mask = CUI_BRIDGE_COLLECTION_DIALOG_DISMISS_V2 |
                      CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1;
cui_bridge_collection_notification_v1 record;
char text[1]; /* The example only uses events with empty text. */
uint32_t required_text, required_selected;
cui_bridge_status status;
while ((status = cui_bridge_poll_collection_notification_v2(
            app, sizeof record, mask, &record, text, sizeof text, &required_text,
            NULL, 0, &required_selected, NULL)) == CUI_BRIDGE_OK) {
    const cui_bridge_notification_v1 *event = &record.notification;
    if (event->node.slot != dialog.slot || event->node.generation != dialog.generation)
        continue;
    if (event->kind == CUI_BRIDGE_NOTIFY_REQUEST &&
        event->payload_kind == CUI_BRIDGE_PAYLOAD_DIALOG_DISMISS) {
        const cui_bridge_dialog_close_notice_v1 request = event->payload.dialog_dismiss;
        if (request.cause == CUI_BRIDGE_DIALOG_CLOSE_CONFIRM_V1)
            require(cui_bridge_dialog_close_v1(app, dialog, request.result));
    }
}
if (status != CUI_BRIDGE_EMPTY)
    require(status);
```

Ignoring a request keeps the draft and dialog available. Calling
`cui_bridge_dialog_close_v1` on an open composed owner schedules `ACCEPTED`,
`CANCELLED` or `CLOSED`. If several results are scheduled before submission,
the last one wins. `CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1` observes the eventual
lifecycle with cause `CUI_BRIDGE_DIALOG_CLOSE_REQUEST_V1` and no input flags.
Use that completed close for any action that needs the dialog to be closed.
Queue exhaustion during a proposal reports `CUI_BRIDGE_CAPACITY` and keeps
the guard in place. Removing the owner purges its unread records. Match a
copied request with your current workflow before acting on it asynchronously.
Existing language builders expose completed Close and named Footer activation.
Guarded dismissal and the explicit result setter are retained C APIs.

### Style the panel and slots in retained C

After configuring a Dialog or AlertDialog, call
`cui_bridge_dialog_set_style_v1` with a copied `cui_bridge_dialog_style_v1`.
Use the `panel_fields` mask for fill, border, border width, corner radius,
padding and gap. Index the six slot records with the creation role minus
one. Each slot has its own mask for padding, gap and alignment. Title and
Description also apply font size and foreground to their built-in fallback
text. Use the child's own style for authored controls. A named Footer's
positive container gap takes precedence over the slot gap. When the
container gap is zero, the slot gap applies. AlertDialog centers its
Footer unless you choose another horizontal alignment.

```c
cui_bridge_dialog_style_v1 paint = {
    .panel_fields = CUI_BRIDGE_DIALOG_PANEL_BACKGROUND_V1 |
                    CUI_BRIDGE_DIALOG_PANEL_RADIUS_V1 |
                    CUI_BRIDGE_DIALOG_PANEL_PADDING_V1,
    .background_rgba = 0xf4f7ffff,
    .radius = 20,
    .padding = 24,
    .slots = {[CUI_BRIDGE_DIALOG_FOOTER_V1 - 1] =
        {.fields = CUI_BRIDGE_DIALOG_SLOT_GAP_V1, .gap = 12}}
};
require(cui_bridge_dialog_set_style_v1(app, dialog, sizeof paint, &paint));
```

Set shadows independently with the existing `CUI_BRIDGE_SHADOW_POPUP`
target. The query reports conditional support on either composed modal,
including while closed. The shadow follows the panel box. The backdrop
and Footer Buttons have separate paint. Set the desired caster radii in
the shadow record as well as the panel radius in the style. Call the
style setter with size zero and NULL to restore theme layout and paint.
Reset the POPUP target separately. Both settings survive ordinary close
and reopen. Clearing composition discards both settings.

Use `cui_bridge_dialog_set_backdrop_v1` on a configured Dialog or AlertDialog
between steps. The color uses `0xRRGGBBAA`. Pass `use_custom = 0` to restore
the default. The backdrop, panel style and shadow can be changed independently.
The backdrop override survives close and reopen. Clearing composition releases it.

```c
require(cui_bridge_dialog_set_backdrop_v1(app, dialog, 1, 0x10203480));
```

The Python, JavaScript, TypeScript, Go and Rust builders currently use the default
backdrop.

The complete retained C example opens an editable settings modal. Escape,
the icon and an outside press keep unsaved preferences open and display a
message. Save and Discard use the queued outcome. Build it from a matching
checkout. [Example source](../bindings/bridge/examples/dialog_panel.c)

```sh
cmake -S . -B build -G Ninja
cmake --build build --target bridge_dialog_panel_example
python scripts/test_local.py --build-dir build -- -R '^bridge_dialog_panel_example$'
```

On an SDL-enabled build, launch `build/bridge_dialog_panel_example --native FONT_PATH`
for the interactive window. The panel/slot setter is a retained C API.
Python, JavaScript, TypeScript, Go and Rust currently omit a dedicated
builder for this record.

### Observe a named Footer action from retained C

Check `cui_bridge_notification_value_payloads_v1()` for
`CUI_BRIDGE_VALUE_DIALOG_ACTION_V1` and pass that bit to
`cui_bridge_poll_value_notification_v1`. An activated named Footer Button
produces `CUI_BRIDGE_PAYLOAD_DIALOG_ACTION`. The ordinary Click handle and frame
identify the Button. `payload.dialog_action` holds its copied owner handle,
Confirm/Cancel/Close role, and optional activation source and frame-local index.
Check the shared `CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1` and
`CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1` flags before reading those fields.

Use the subsequent Surface CLOSE notification for the outcome. Retained
roles apply the existing close policy during submission. A full event queue
can still drop either notification and report `CUI_BRIDGE_CAPACITY`; close
state follows the same policy as before. The role is captured at activation
and survives later changes. Removing the origin Button discards its queued
activation. Copies already delivered remain valid. See the
[built-in close causes](#observe-a-built-in-close-from-retained-c) for the
separate lifecycle payload.

Both pollers consume the same event once. Without the new mask, the named
Button's notification keeps its existing `PAYLOAD_NONE` activation projection.
Run a side effect from either its Click or its typed action view. Use the
owner CLOSE when the side effect depends on a completed dismissal. Manual typed
polling is also available in [Python](#read-named-footer-actions-in-python),
[JavaScript and TypeScript](#read-named-footer-actions-in-javascript-and-typescript),
[Go](#read-named-footer-actions-in-go) and [Rust](#read-named-footer-actions-in-rust).

This headless example opens an AlertDialog with an authored Footer, confirms
through its Button, and reads the action and close. Save it as
`retained_dialog.c`.

```c
#include <assert.h>
#include <cui/cui_bridge.h>

int main(void) {
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend = CUI_BRIDGE_BACKEND_NONE,
                                  .width = 640,
                                  .height = 400};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root, alert, body, copy, footer, cancel, confirm;
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN,
                                  "workspace", &root) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_ALERT_DIALOG,
                                  "remove-account", &alert) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, alert, "Remove this account?") == CUI_BRIDGE_OK);
    cui_bridge_dialog_config_v1 layout = {.flags = CUI_BRIDGE_DIALOG_CENTERED_V1, .width = 360};
    assert(cui_bridge_dialog_configure_v1(app, alert, sizeof layout, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_dialog_slot_create_v1(app, alert, CUI_BRIDGE_DIALOG_BODY_V1,
                                           "body", &body) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, body, CUI_BRIDGE_LABEL, "details", &copy) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, copy, "Local preferences will be removed.") == CUI_BRIDGE_OK);
    assert(cui_bridge_dialog_slot_create_v1(app, alert, CUI_BRIDGE_DIALOG_FOOTER_V1,
                                           "actions", &footer) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, footer, CUI_BRIDGE_BUTTON, "cancel", &cancel) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, cancel, "Keep account") == CUI_BRIDGE_OK);
    assert(cui_bridge_dialog_set_action_v1(app, cancel, CUI_BRIDGE_DIALOG_ACTION_CANCEL_V1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, footer, CUI_BRIDGE_BUTTON, "confirm", &confirm) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, confirm, "Remove account") == CUI_BRIDGE_OK);
    assert(cui_bridge_dialog_set_action_v1(app, confirm, CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, alert, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0.016f) == CUI_BRIDGE_OK);
    cui_bridge_rect panel;
    assert(cui_bridge_node_bounds(app, alert, &panel) == CUI_BRIDGE_OK && panel.width == 360);

    cui_bridge_rect target;
    assert(cui_bridge_node_bounds(app, confirm, &target) == CUI_BRIDGE_OK);
    float x = target.x + target.width / 2, y = target.y + target.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0.016f) == CUI_BRIDGE_OK);

    const uint32_t mask = CUI_BRIDGE_VALUE_DIALOG_ACTION_V1;
    assert(cui_bridge_notification_value_payloads_v1() & mask);
    cui_bridge_notification_v1 event;
    uint32_t required;
    char text[1];
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, mask, &event,
                                                 text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_DIALOG_ACTION &&
           event.node.slot == confirm.slot &&
           event.payload.dialog_action.dialog.slot == alert.slot &&
           event.payload.dialog_action.role == CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1);
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, mask, &event,
                                                 text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_SURFACE &&
           event.payload.surface_result == CUI_BRIDGE_SURFACE_ACCEPTED);
    cui_bridge_destroy(app);
    return 0;
}
```

Run from the matching source checkout on Linux.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON -DCUI_BUILD_NATIVE=OFF
cmake --build build --target cui_bridge test_bridge_dialog_composition
cc -std=c11 -Wall -Wextra -Werror -Iinclude retained_dialog.c -Lbuild \
  -Wl,-rpath,"$PWD/build" -lcui_bridge -o build/retained_dialog
build/retained_dialog
python scripts/test_local.py --build-dir build -- -R '^bridge_dialog_composition$'
```

The test also exercises keyboard and accessibility activation, copied action
roles, capacity, the fixed Footer while Body scrolls, nested Escape and focus
restoration, removal and the legacy helpers.
The retained functions are versioned symbols in `cui_bridge.h`.
Probe capability when loading an older bridge.

### Join named Footer actions in a ButtonGroup

Put a ButtonGroup directly under the Footer of a retained Dialog or
AlertDialog. In its default Action mode, segments can receive the same roles
as standalone Footer Buttons.

```c
cui_bridge_node actions, discard, save;
check(cui_bridge_node_create(app, footer, CUI_BRIDGE_BUTTON_GROUP, "Draft actions", &actions));
check(cui_bridge_node_create(app, actions, CUI_BRIDGE_BUTTON, "Discard draft", &discard));
check(cui_bridge_set_text(app, discard, "Discard"));
check(cui_bridge_node_create(app, actions, CUI_BRIDGE_BUTTON, "Save draft", &save));
check(cui_bridge_set_text(app, save, "Save changes"));
check(cui_bridge_dialog_set_action_v1(app, discard, CUI_BRIDGE_DIALOG_ACTION_CANCEL_V1));
check(cui_bridge_dialog_set_action_v1(app, save, CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1));
```

The segment still owns its ordinary Click and its typed Dialog action view.
In a guarded dialog, each admitted action queues its Click and dismissal
request in input order. Without a guard, a completed dismissal queues one
owner Close and retires later activations in the group for that step. An
unmarked segment can handle a separate action such as Help. A group with a
named action stays in Action mode. Clear its named roles with
`CUI_BRIDGE_DIALOG_ACTION_NONE_V1` before using Single or Multiple selection.

To let the actions wrap, set a positive `segment_width` on their shell.

```c
const cui_bridge_button_group_shell_v1 shell = {
    .struct_size = sizeof shell, .schema_version = 1,
    .segment_width = 116, .row_gap = 6,
};
check(cui_bridge_button_group_set_shell_v1(app, actions, &shell));
```

The Footer reserves space for fitting siblings such as a status Label or
standalone Help Button and gives the remaining width to the wrapping groups
on the same frame. If the
siblings cannot be measured before submission, or there is too little space
for one segment per group, the Footer stacks its children in order. An
explicit shell `max_width` still caps the group. Keyboard focus stays with
the same Button when it moves between rows. Text defaults set on the Footer
apply to its content. Set a Button's design size to `CUI_BRIDGE_SIZE_INHERIT`
to use the scoped font size.

The runnable workspace shows a draft status beside Save and Discard and
keeps its existing discard confirmation. [Workspace source](../bindings/bridge/examples/dialog_panel.c) ·
[ButtonGroup styles](BUTTON_GROUP.md#share-segment-styles-in-retained-c)

## Compose a dialog in a language builder

Call the capability probe if your app may load an older bridge. Configure the
modal before adding named slots. Connect typed Buttons directly to Footer and
do the application work from the owner close result. Use an ordinary Footer
Button when the app must validate before closing.

| Language | Layout and slots | Close action | Capability |
| --- | --- | --- | --- |
| Python, JavaScript, TypeScript | `dialog_options(...)`, `dialog_slot(key, role)` | `button(...).dialog_action('confirm')` | `app.supports_dialog_composition()` |
| Go | `.DialogOptions(&cui.DialogOptions{...})`, `cui.DialogSlot(key, role)` | `.DialogAction(cui.DialogActionConfirm)` | `app.SupportsDialogComposition()` |
| Rust | `.dialog_options(Some(options))`, `app.create_dialog_slot(dialog, role, key)` | `.dialog_action(DialogAction::Confirm)` | `app.supports_dialog_composition()` |

The `confirm`, `cancel` and `close` actions produce accepted, cancelled and
closed results. They keep any ordinary Button click handler. One event is
queued for the Button and one for the dialog. Immediate C supplies the
synchronous decision API. These retained options affect dialogs inside the
CUI surface and use its existing owner-thread lifecycle.

Each example opens an account dialog, submits a typed confirmation and checks
that the status UI changed. Build the matching portable bridge and Node addon
from the repository root on Linux.

```sh
cmake -S bindings/node -B build-node -G Ninja -DCUI_BUILD_NATIVE=OFF
cmake --build build-node --target cui_node_bindings
bridge_dir=$(dirname "$(find build-node -name libcui_bridge.so -print -quit)")
export CUI_BRIDGE_LIB_DIR="$PWD/$bridge_dir"
export CUI_BRIDGE_LIBRARY="$CUI_BRIDGE_LIB_DIR/libcui_bridge.so"
export CUI_NODE_ADDON="$PWD/$(find build-node -name cui.node -print -quit)"
PYTHONPATH=bindings/python python bindings/python/examples/dialog_composition.py
node bindings/node/examples/dialog-composition.cjs
node bindings/typescript/examples/dialog_composition.ts
go -C bindings/go run ./examples/dialog_composition
cargo run --manifest-path bindings/rust/Cargo.toml --example dialog_composition
```

The TypeScript command uses the Node runtime with type stripping. The repo's
CI also type-checks the example.

The Linux headless package checks run the examples from clean consumers of the
Python wheel, prebuilt npm tarball (JavaScript and TypeScript), embedded-bridge
and source-only Go modules, and Rust crate. These checks cover the local package
artifacts. Native desktop behavior and public publication are tracked separately.

To run a visible native UI, build the matching
SDL-enabled bridge and addon and pass `--font /path/to/font.ttf` to the Python
or Node examples, `-font /path/to/font.ttf` to Go, or `-- /path/to/font.ttf`
after Cargo's example arguments. See the [native setup guide](NATIVE_APP_STARTER.md)
for build prerequisites.

### Observe a built-in close from retained C

Retained Dialog and AlertDialog can report a known cause on their existing
CLOSE lifecycle record. Request `CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1` after
checking the category query. `payload.dialog_close` contains the result and one
of `CUI_BRIDGE_DIALOG_CLOSE_CONFIRM_V1`, `CUI_BRIDGE_DIALOG_CLOSE_CANCEL_V1`,
`CUI_BRIDGE_DIALOG_CLOSE_ICON_V1`, `CUI_BRIDGE_DIALOG_CLOSE_ESCAPE_V1`,
`CUI_BRIDGE_DIALOG_CLOSE_OUTSIDE_PRESS_V1`, or `CUI_BRIDGE_DIALOG_CLOSE_REQUEST_V1`.
The notification's node is the owner.

```c
/* After stepping a retained app using a provider with V1 value polling. */
uint32_t mask = cui_bridge_notification_value_payloads_v1() &
                (CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1 | CUI_BRIDGE_VALUE_DIALOG_ACTION_V1);
cui_bridge_notification_v1 notice;
char text[4097];
uint32_t required;
cui_bridge_status status = cui_bridge_poll_value_notification_v1(
    app, sizeof notice, mask, &notice, text, sizeof text, &required);
if (status == CUI_BRIDGE_OK && notice.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE) {
    if (notice.payload_kind == CUI_BRIDGE_PAYLOAD_DIALOG_CLOSE) {
        const cui_bridge_dialog_close_notice_v1 *close = &notice.payload.dialog_close;
        /* Use close->result for the outcome and close->cause for its origin. */
        if (close->flags & CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1)
            printf("Close input source %u\n", (unsigned)close->source);
        if (close->flags & CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1)
            printf("Close event index %u\n", (unsigned)close->event_index);
    } else if (notice.payload_kind == CUI_BRIDGE_PAYLOAD_SURFACE) {
        /* Existing result for older providers and unclassified dismissals. */
        printf("Surface result %u\n", (unsigned)notice.payload.surface_result);
    }
}
```

Default Confirm and Cancel refer to AlertDialog's built-in Footer. A
programmatic request comes from `cui_bridge_set_open(app, dialog, 0)` and has
no input source or index. A composed built-in Button with multiple accepted
activations can name the control and omits the individual event evidence.
Check the source and index flags independently. An index is local to the
completion frame. These observations describe a completed close. Application
input consumption and platform defaults have their own contracts.

An authored Footer Button still produces its separate Click and an ordinary
owner CLOSE. Sheet, Popover and other owners use their existing SURFACE
payload. The ordinary V1 poll, older providers and polls without the new
mask return the original surface result. These projections read the same
queue and each record is delivered once. Retained C and all five language
builders can opt into the cause.

### Use typed callbacks in Python

Use `on_dialog_action` on a direct Footer Button after setting its named role.
Use `on_close_notification` on the Dialog or AlertDialog to observe the
completed dismissal. The two callbacks handle separate records.

```python
from cui_bridge import DialogCloseNotificationV1, button, dialog, dialog_slot

def activated(event):
    print(event.role, event.source)

def dismissed(event):
    if isinstance(event, DialogCloseNotificationV1):
        print(event.cause)
    if event.result == 1:
        print("Publish the report")

confirm = button("Publish").dialog_action("confirm").on_dialog_action(activated)
confirmation = (dialog("publish", "Publish the report?")
                .dialog_options(centered=True)
                .children(dialog_slot("actions", "footer").children(confirm))
                .on_close_notification(dismissed))
```

`app.dispatch()` and `app.run()` call the handlers after the step. The action
handler receives an owning `DialogActionNotificationV1` for each named
activation. The close handler receives `DialogCloseNotificationV1` when the
cause is known and `SurfaceCloseNotificationV1` for a result-only close, such as
one triggered by a named Footer Button. An action may be followed by a separate
close. Apply a side effect that requires a completed dismissal from the close
handler. Retained callbacks run after the decision and cannot veto it.

Each record selects one callback. A typed handler takes precedence over
`on_click` or `on_close` for that record. Passing `None` restores legacy
delivery. A Button whose role was `none` at activation still uses `on_click`.
Replacing or removing a handler also affects later records of the same
negotiated kind. A kind first enabled during dispatch starts on the next
drain.
The callback can update the UI or close the App using its ordinary post-step
rules. `App.close()` releases registered typed handlers. Snapshots remain
readable afterward. Their optional live widgets may be disposed.

Probe `app.supports_dialog_action_notifications()` or
`app.supports_dialog_close_notifications()` when loading shared providers of
different vintages. An unsupported registration on a mounted node fails before
replacing the handler. Before mount, registration is checked during preflight.
Manual polling and callback dispatch consume the same FIFO. `poll_events()`
still returns the ordinary Click and Close. Go and Rust use the typed polls
below for this evidence.

Build the shared bridge as above and run the full Reports workspace. The
default run exercises Confirm and Escape headlessly. Pass `--font` with a
font path to interact with the window on an SDL-enabled bridge.
[Complete Python example](../bindings/python/examples/dialog_callbacks.py)

```sh
PYTHONPATH=bindings/python CUI_BRIDGE_LIBRARY="$PWD/build/libcui_bridge.so" \
    python bindings/python/examples/dialog_callbacks.py
```

### Read named Footer actions in Python

Check `app.supports_dialog_action_notifications()` when an app may load an
older library. A manual frame loop can opt into the copied action after
`app.step()`.

```python
from cui_bridge import DialogActionNotificationV1, SurfaceCloseNotificationV1

for event in app.poll_dialog_action_notifications_v1():
    if isinstance(event, DialogActionNotificationV1):
        print(event.role, event.dialog_handle, event.source, event.event_index)
    elif isinstance(event, SurfaceCloseNotificationV1):
        print("Close result", event.result)
```

The Button remains the activation's `node`. The `dialog` field resolves the
owner if it is still live. Any unavailable input source or event index is
`None`. The Button's role describes activation. Use the subsequent close result
to decide whether to apply the application action.

Run the [complete reports example](../bindings/python/examples/dialog_actions.py)
headlessly after building the shared bridge as above.

```sh
PYTHONPATH=bindings/python CUI_BRIDGE_LIBRARY="$PWD/build/libcui_bridge.so" python bindings/python/examples/dialog_actions.py
```

Polling consumes the same queue as `dispatch()`. The manual poll does not
invoke click or close callbacks. A later `dispatch()` handles only records still
queued. Use one delivery path for each side effect. Older libraries can use the
ordinary Click and separate Surface CLOSE.

### Read built-in close causes in Python

Check `app.supports_dialog_close_notifications()` before selecting the
manual polling path. The poll also enables named Footer activations when
the provider advertises them.

```python
from cui_bridge import DialogCloseNotificationV1

app.step()
for event in app.poll_dialog_notifications_v1():
    if isinstance(event, DialogCloseNotificationV1):
        print(event.cause, event.result, event.source, event.event_index)
```

`cause` is one of `confirm`, `cancel`, `close-icon`, `escape`,
`outside-press`, or `request`. The owner handle and frame are copied.
The live owner is available as `node` when it can be resolved, and either
input evidence field may be `None`. Use the ordinary Surface result for
unclassified closes, including a close after a named Footer Button activation.

The examples use a manual step and the shared event queue. Use
`app.poll_dialog_action_notifications_v1()` for just the named action
category, or keep `app.dispatch()` for callbacks. When a provider lacks
the close category, the new poll reports unavailable before draining any
events.

Build the shared bridge as above and run the [Reports workspace](../bindings/python/examples/dialog_close_causes.py)
headlessly. It updates status after an Escape dismissal and after a
programmatic request.

```sh
PYTHONPATH=bindings/python CUI_BRIDGE_LIBRARY="$PWD/build/libcui_bridge.so" python bindings/python/examples/dialog_close_causes.py
```

### Use typed callbacks in JavaScript and TypeScript

Register `on_dialog_action` on a direct Footer Button after setting its role.
Use `on_close_notification` on the Dialog or AlertDialog for the completed
outcome. `step()` and `run()` dispatch both notifications after the C frame.
An action callback observes the activation. Apply work that requires acceptance
from the separate completed-close callback.

```js
const confirm = button('Publish').dialog_action('confirm').on_dialog_action(event => {
  console.log(event.role, event.source);
});
const confirmation = dialog('publish', 'Publish the report?').dialog_options({centered: true})
  .children(dialog_slot('actions', 'footer').children(confirm))
  .on_close_notification(event => {
    if (event.kind === 'dialog-close') console.log(event.cause);
    if (event.result === 1) console.log('Publish the report');
  });
```

Each record selects one callback. Matching typed callbacks take precedence
over `on_click` or `on_close`. Pass `null` to restore the legacy handler. An
ordinary Button Click still uses `on_click`. A known dismissal has kind
`dialog-close`. A result-only dismissal has kind `surface-close`, including
the outcome of a named Footer Button. Typed frames are `bigint`. Legacy
frames remain `number`, and `step()` still returns the invoked callback count.

Changes to handlers take effect on later records of a category already active
in the drain. A category first enabled during dispatch participates on the next
drain. Removing a node or closing or disposing the App releases its typed
handlers. Copied records remain usable after teardown. Removal can discard
pending records from the removed origin. A separate owner close can still be
delivered.

Use an addon built with the matching Node sources. When the underlying bridge
can vary, check `app.supports_dialog_action_notifications()` and
`app.supports_dialog_close_notifications()`. The builder checks support before
mounting or assigning a live handler. Manual polls keep their existing
projections and share the same queue. Use `step_only()` for manual polling.

The Reports workspace below builds the component tree and exercises Confirm
and Escape headlessly. Pass a font path to the JavaScript command to open an
SDL window with an SDL-enabled addon. Use Node 22.18 or later to run the
TypeScript example directly.
[JavaScript example](../bindings/node/examples/dialog-callbacks.cjs) ·
[TypeScript example](../bindings/typescript/examples/dialog_callbacks.ts)

```sh
node bindings/node/examples/dialog-callbacks.cjs
node bindings/typescript/examples/dialog_callbacks.ts
```

### Read named Footer actions in JavaScript and TypeScript

Check `app.supports_dialog_action_notifications()` for the capability of the
loaded addon and bridge. Use `app.step_only()` to advance a manually drained
frame.

```js
app.step_only();
for (let event; (event = app.poll_dialog_action_notification_v1()) !== undefined;) {
  if (event.kind === 'dialog-action') {
    console.log(event.role, event.dialogHandle, event.source, event.eventIndex);
  } else if (event.kind === 'surface-close') {
    console.log('Close result', event.result);
  }
}
```

The Button is the event's `node`. The optional `dialog` points to the live
owner. Its copied `dialogHandle` retains the owner identity after disposal.
The frame is a `bigint`. The separate Surface CLOSE carries the result. Use it
for application work that depends on acceptance. Choose one shared queue path
for a side effect.

Run the [JavaScript](../bindings/node/examples/dialog-actions.cjs) or
[TypeScript](../bindings/typescript/examples/dialog_actions.ts) reports example
headlessly with the addon built above. The TypeScript command uses Node 22.18
or later for type stripping.

```sh
node bindings/node/examples/dialog-actions.cjs
node bindings/typescript/examples/dialog_actions.ts
```

### Read built-in close causes in JavaScript and TypeScript

Check `app.supports_dialog_close_notifications()` before selecting the manual
poll. Use `app.step_only()` to advance a frame and keep records available for
the poll.

```js
app.step_only();
for (let event; (event = app.poll_dialog_notification_v1()) !== undefined;) {
  if (event.kind === 'dialog-close') {
    console.log(event.cause, event.result, event.source, event.eventIndex);
  }
}
```

TypeScript narrows this branch to `DialogCloseNotificationV1`. The frozen
record includes a copied handle, a `bigint` frame and an optional live owner
in `node`. The optional `source` and `eventIndex` fields can be `undefined`
independently. A programmatic request has neither. A named Footer Button has
its own `dialog-action` record, followed by the ordinary `surface-close` with
the owner result. The poll enables named actions when the provider supports
them. Older libraries and addons can keep using their original polls or
callback dispatch. The new poll fails before draining if it is unavailable.

Run the [JavaScript](../bindings/node/examples/dialog-close-causes.cjs) or
[TypeScript](../bindings/typescript/examples/dialog_close_causes.ts) Reports
workspace with the addon built above. The workspace updates its status after
an Escape dismissal and a programmatic close. Run the TypeScript example
with Node 22.18 or later.

```sh
node bindings/node/examples/dialog-close-causes.cjs
node bindings/typescript/examples/dialog_close_causes.ts
```

### Use typed callbacks in Go

Register `OnDialogAction` on a direct Footer Button after setting its role.
Register `OnCloseNotification` on the Dialog or AlertDialog. `Dispatch()`
delivers the snapshots after `Step()`. `Run()` includes both operations.

```go
publish := cui.Button("publish").Text("Publish").
    DialogAction(cui.DialogActionConfirm).
    OnDialogAction(func(event cui.DialogActionNotificationV1) {
        fmt.Println(event.Role, event.Source)
    })
dialog := cui.Dialog("review", "Publish the report?", "").
    DialogOptions(&cui.DialogOptions{Centered: true}).
    Children(cui.DialogSlot("actions", cui.DialogFooter).Children(publish)).
    OnCloseNotification(func(event cui.DialogCompletedCloseNotificationV1) {
        if event.Cause != nil {
            fmt.Println("Dismissal cause", *event.Cause)
        }
        if event.Result == cui.SurfaceAccepted {
            fmt.Println("Publish the report")
        }
    })
```

Each queued record selects one handler. Matching typed handlers take
precedence over `OnClick` and `OnClose`. Ordinary Button activations still use
`OnClick`. Use `SetDialogActionHandler(nil)` or
`SetCloseNotificationHandler(nil)` to restore legacy delivery. These setters
return registration errors directly. The fluent methods record them on the
builder. For result-only closes, including dismissal by a named Footer
Button, `Cause` and `EventIndex` are nil and `Source` is
`ActivationSourceUnknownV1`. Use the completed close for work that requires
acceptance.

Changes to handlers affect later records in categories already active in
the drain. A category first enabled in a handler starts on the next drain.
`Dispatch()` still counts drained records. Removing a node releases its typed
handlers and can discard its pending records. Its owner's separate close can
still be delivered. Closing the App releases the typed handlers and stops
the drain. The copied handles and input evidence remain usable.

For shared providers, probe `SupportsDialogActionNotifications()` and
`SupportsDialogCloseNotifications()`. Mount and live setters check their
respective capabilities before changing native nodes or handler registration.
Manual polls retain their existing shapes and consume the same queue without
calling handlers.

Run the [Reports workspace](../bindings/go/examples/dialog_callbacks/main.go) headlessly
with the bundled bridge. For a native window, select an SDL-enabled shared
bridge with `CUI_BRIDGE_LIBRARY` and add `-font /absolute/path/to/font.ttf`.

```sh
go -C bindings/go run ./examples/dialog_callbacks
CUI_BRIDGE_LIBRARY="$PWD/build/libcui_bridge.so" \
  go -C bindings/go run -tags cui_dynamic ./examples/dialog_callbacks
```

### Read named Footer actions in Go

Check `app.SupportsDialogActionNotifications()` when selecting a bridge.
Call `app.Step(dt)` to process input before manually reading the shared
queue with `app.PollDialogActionNotificationV1()`.

```go
for {
    event, ok, err := app.PollDialogActionNotificationV1()
    if err != nil {
        return err
    }
    if !ok {
        break
    }
    if action := event.Action; action != nil {
        fmt.Println(action.Role, action.DialogHandle, action.Source)
    } else if close := event.Value.Surface; close != nil {
        fmt.Println("Close result", close.Result)
    }
}
```

The record owns the role, the Button and dialog handles, and available input
evidence. `Node` and `Dialog` are optional live references. `Source` is
`ActivationSourceUnknownV1` when unavailable. `EventIndex` can be nil or
point to zero. Use the separate close result for work that depends on a
completed dismissal.

Run the [complete Go reports example](../bindings/go/examples/dialog_actions/main.go)
from the repository root. The default Linux build uses the bundled portable bridge.

```sh
go -C bindings/go run ./examples/dialog_actions
```

On Linux with a separate build, set `CUI_BRIDGE_LIBRARY` to the absolute
library path and run `go -C bindings/go run -tags cui_dynamic ./examples/dialog_actions`.
If an older provider has no typed action category, use ordinary Click and Close
delivery. `Dispatch()` and `Run()` consume the same queue as the manual poll.

### Read built-in close causes in Go

Call `app.SupportsDialogCloseNotifications()` before opting into the combined
poll. Advance the UI with `app.Step(dt)`, then drain the queue.

```go
for {
    event, ok, err := app.PollDialogNotificationV1()
    if err != nil {
        return err
    }
    if !ok {
        break
    }
    if close := event.Close; close != nil {
        fmt.Println(close.Cause, close.Result, close.Source, close.Frame)
    }
}
```

Each successful poll returns one `DialogInteractionNotificationV1` with
one populated field. `Close` holds a `DialogCloseNotificationV1` including
the typed `Cause`, the existing result, a copied handle and frame, and an
optional live owner. `Source` is `ActivationSourceUnknownV1` when unavailable.
`EventIndex` is independently optional and can point to zero. `Action` holds
a named Footer activation when supported by the provider. Its separate owner
result comes through `Value.Surface`. Manual polls and `Dispatch()` consume
the same queue. When a provider lacks close evidence, the new poll returns
`ErrDialogCloseNotificationsUnavailable` before consuming any records, and
the earlier polls and callbacks remain available.

Run the [complete Go Reports workspace](../bindings/go/examples/dialog_close_causes/main.go)
with the bundled portable bridge from the repository root on Linux.

```sh
go -C bindings/go run ./examples/dialog_close_causes
```

For a separately built bridge, set `CUI_BRIDGE_LIBRARY` to its absolute path
and run `go -C bindings/go run -tags cui_dynamic ./examples/dialog_close_causes`.

### Use typed callbacks in Rust

Set a direct Footer Button's role before registering `on_dialog_action`.
Use `on_close_notification` on a Dialog or AlertDialog. `dispatch()` delivers
records after `step()`. `frame()` and `run_with()` include both operations.

```rust
let completed = std::rc::Rc::new(std::cell::Cell::new(None));
let output = completed.clone();
let review = app.build_child(root, Kind::Dialog, "review")?
    .text("Publish the report?")?
    .dialog_options(Some(DialogOptions { centered: true, ..Default::default() }))?
    .on_close_notification(move |event| output.set(Some(event.result)))?
    .finish();
let footer = app.create_dialog_slot(review, DialogSlot::Footer, "actions")?;
app.build_child(footer, Kind::Button, "publish")?
    .text("Publish")?
    .dialog_action(DialogAction::Confirm)?
    .on_dialog_action(|event| println!("{:?}", event.source))?;

// In an after-frame hook, or after a manual call to dispatch:
if completed.take() == Some(SurfaceResultV1::Accepted) {
    app.text(status, "Report published")?;
}
```

Each record selects one callback. The typed callbacks take precedence over
matching legacy callbacks. Call `clear_dialog_action_handler(button)` or
`clear_close_notification_handler(owner)` to restore legacy delivery.
`DialogCompletedCloseNotificationV1` contains the result and an optional cause.
For a result-only close, including dismissal by a named Footer Button, the
cause, source and event index are `None`. Use the result of the completed
close for work that requires acceptance.

The retained `FnMut` handlers borrow records for the duration of the call.
Clone a record to keep it after dispatch. Handlers can update captured
application state. Apply UI mutations afterward with the mutable App, or
from `run_with`'s after-frame hook. Removing a node or its parent releases its
typed handlers and may discard pending records from that node. An owner's
separate close can remain pending after an action Button is removed.
`App::close()` requests shutdown and releases the typed handlers. Dropping
the App destroys the native context.

Check `supports_dialog_action_notifications()` and
`supports_dialog_close_notifications()` when using shared providers. Rust
creates nodes before registering callbacks. Unsupported registration
returns an error and preserves the existing handlers and queue. Manual
polls retain their existing projections and consume the same records
without invoking callbacks.

Run the [Reports workspace](../bindings/rust/examples/dialog_callbacks.rs)
headlessly with the bundled Linux bridge. To use a native window, build an
SDL-enabled shared bridge and pass an absolute font path to the example.

```sh
cargo run --manifest-path bindings/rust/Cargo.toml --example dialog_callbacks
CUI_BRIDGE_LIB_DIR="$PWD/build" LD_LIBRARY_PATH="$PWD/build" \
  cargo run --manifest-path bindings/rust/Cargo.toml --example dialog_callbacks -- /absolute/path/to/font.ttf
```

### Read named Footer actions in Rust

Check `app.supports_dialog_action_notifications()` when the app may load an
older shared bridge. Call `app.step(dt)` to process input, then manually read
the shared queue.

```rust
use cui_builders::{DialogNotificationV1, ValueNotificationV1};

while let Some(event) = app.poll_dialog_action_notification_v1()? {
    match event {
        DialogNotificationV1::Action(action) => {
            println!("{:?} {:?} {:?}", action.role, action.dialog_handle, action.source);
        }
        DialogNotificationV1::Value(ValueNotificationV1::SurfaceClose(_, result)) => {
            println!("Close result {result:?}");
        }
        _ => {}
    }
}
```

The action's `metadata` carries the Button identity and legacy Click snapshot.
The dialog handle, role, frame and optional evidence are copied. `dialog`
is a live owner reference when that exact handle resolves. The separate
Surface CLOSE reports the outcome. Manual polling and ordinary callback
dispatch consume the same queue.

Run the [complete Rust reports example](../bindings/rust/examples/dialog_actions.rs)
from the repository root with the bundled portable bridge on Linux.

```sh
cargo run --offline --locked --manifest-path bindings/rust/Cargo.toml --example dialog_actions
```

For a matching shared build, point `CUI_BRIDGE_LIB_DIR` and `LD_LIBRARY_PATH`
to the output directory on Linux. An older provider without the category still
supports ordinary Click and Close delivery.

### Read built-in close causes in Rust

Use `app.supports_dialog_close_notifications()` to check whether the provider
offers close evidence. Call `app.step(dt)` to process input, then read the
shared FIFO with the combined poll.

```rust
use cui_builders::DialogNotificationV1;

while let Some(event) = app.poll_dialog_notification_v1()? {
    if let DialogNotificationV1::Close(close) = event {
        println!("{:?} {:?} {:?}", close.cause, close.result, close.source);
    }
}
```

`Close` contains a `DialogCloseNotificationV1` with copied metadata, the
existing `SurfaceResultV1` and a typed `DialogCloseCause`. A live owner can
be resolved in `metadata.node`. The source and event index are independently
optional. With the combined poll, `Action` still carries a named Footer
activation and its separate owner result comes through `Value`. The
action-only poll and callback delivery preserve their existing behavior.
When the close category is unavailable, the new poll returns
`Error::DIALOG_CLOSE_NOTIFICATIONS_UNAVAILABLE` before reading the queue.

Run the [complete Rust Reports workspace](../bindings/rust/examples/dialog_close_causes.rs)
with the bundled portable bridge from the repository root on Linux.

```sh
cargo run --offline --locked --manifest-path bindings/rust/Cargo.toml --example dialog_close_causes
```

Set `CUI_BRIDGE_LIB_DIR` and `LD_LIBRARY_PATH` to a matching shared build
directory to run the same example with a shared bridge.
