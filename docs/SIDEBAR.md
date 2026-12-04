# Sidebar

Sidebar provides a navigation container, pinned header and footer, virtual
groups, menu items and a collapse button. CUI separates the cache, animation
model and events from styled rendering.

`cui_sidebar_state_init` attaches a caller-owned cache with capacity 1..1024.
The cache and state must remain valid through `cui_end_frame`; they allocate no
memory. Entries, menu descriptors and callbacks are borrowed for their render
call. Each entry is a top-level virtual-list item with a unique wrapper ID,
positive estimated height, revision, content callback and user pointer. Wrapper
IDs must differ from the IDs of controls/components submitted by their callback.
Cached fields are inspection-only. Change an entry revision when content outside
the rendered range changes its height. Stable IDs retain measurements through
reordering; changing list count resets scroll position, matching source list
reset behavior.

The virtual list renders the visible range plus 30% of host-window height on
either side. Supply `viewport_height` for a sidebar inside a shorter pane;
otherwise the sidebar height is the fallback. Unknown entries use declared
estimates. Rendered entries receive actual measured heights after layout and
schedule a follow-up frame only when retained bounds change. Tall custom entries
can render their own inner virtual list. Header and footer stay outside the
scrolling body; the body handles wheel, draggable scrollbar and scrollbar
keyboard input through the existing Scroll primitives. The body clip and
scrollbar fit between the current header and footer on the first layout and
when either pinned section changes height. The range uses the current body
height and estimated virtual entry heights. A follow-up frame incorporates
new entry measurements and updates the entry gutter when overflow changes.
The scrollbar's right edge follows parent layout, including percentage widths.
When the track is hidden, its published bounds have zero width and height.
The application drives frames until `cui_needs_redraw` is false.

When Tab or an accessibility focus request moves focus to a mounted body control,
Sidebar scrolls just far enough to reveal it. This also applies to host calls to
`cui_focus` before Sidebar submission. A control taller than the viewport aligns
at its top. Pointer focus leaves the scroll offset alone, so a partially visible
row can still receive a complete click. Wheel and touch scrolling can move
away from the focused row. Focus is released if virtualization unmounts it.
The reveal uses the previous completed geometry and applies only to controls
ordered under the body, including nested rows and custom content. Header and
footer controls keep their fixed positions.

On Linux with the optional accessibility provider, AT-SPI ScrollTo can reveal
a mounted row or another mounted descendant of the scrolling body. The action
also works with hidden scrollbars. It leaves keyboard focus and route selection
unchanged and keeps the header and footer pinned. An immediate C host can
request the same action through `cui_queue_accessibility_scroll_into_view_v1`
using the descendant's semantic ID. Requests follow the
[Core scroll action timing](ACCESSIBILITY_ACTIONS.md#scroll-into-view). Rows
outside the mounted range remain outside the accessibility tree.

The scrollbar lane uses the configured thickness after the normal geometry
clamp. Set `scrollbar_style` to override the theme. Hidden bars and non-overflowing
bodies use the full row width and omit the scrollbar control. An auto-hide bar
reserves its lane while faded so row widths do not shift.
The retained bridge uses the same focus reveal and theme geometry. Immediate C
can override the scrollbar style. Retained C also supports authored pinned
regions.

### Put a Sidebar inside a composed Dialog

The Dialog measures the rail as one child, and the Sidebar keeps its own
scrolling body and pinned regions. The same rule applies when Root mounts
the Dialog. A positive height works in any supported slot.

```c
cui_sidebar_options rail = cui_sidebar_default();
rail.width = 200;
rail.height = 224;
bool submitted = cui_sidebar(ui, sidebar_id, theme, sidebar_state,
                             entries, entry_count, rail);
```

In immediate C, set `rail.width = .5f` and `rail.width_percent = true` to
take half of the parent's available width. Set `rail.width = -1` and
`rail.width_percent = false` to grow into the available space. In a Row,
the percentage is applied after padding and gaps, while grow shares the
space left by the other children. The rail follows the current allocation
on first open, resize and changes to sibling sizes.

Set `rail.height = 0` to fill the inner height of a direct fixed-height Row.
Set the Row's height from your responsive layout and submit the Sidebar and
its neighboring pane as siblings. Row padding is deducted before the rail
is sized. When the Row height changes, the body clip and scrollbar use the
space between the current pinned sections. Scroll events target the previous
completed layout. Supply an explicit Sidebar height in an intrinsically sized Body
or when the immediate parent allocates its height from its children.

```c
cui_begin_box(ui, pane_id, (cui_box){.width = -1, .height = 224, .row = true, .gap = 12});
cui_sidebar_options rail = cui_sidebar_default();
rail.width = 200;
rail.height = 0;
bool submitted = cui_sidebar(ui, sidebar_id, theme, sidebar_state,
                             entries, entry_count, rail);
/* Submit the neighboring pane here. */
cui_end_box(ui);
```

In retained C, use `cui_bridge_set_visual_size(app, sidebar, 200, 224)`. A
pinned picker gets Escape first. A later Escape closes the Dialog and restores
focus to its launcher.

Defaults are width 255, left side, expanded, Icon collapse mode and a 200ms cubic
in-out transition. Icon collapse renders children at 48px immediately and animates
only the surrounding clip width. Offcanvas renders at the expanded target width,
clips/slides to 0, and removes children after the transition; their focus and
activation remain available while closing, as in source. None ignores collapsed
state. Left Offcanvas aligns the child to the end of its shrinking wrapper;
right Offcanvas aligns it to the start. Icon mode reverses those alignments.
Reopening during close cancels unmounting. Retargeting samples the current width
to avoid discontinuities; the frozen source instead starts at the previous
target. Reduced motion or duration 0 applies the target and unmount immediately.
`now_seconds` is caller-owned; backward timestamps hold the last sample. There
are no detached timers, and settled animation does not invalidate continuously.

A negative width grows within its parent; `width_percent=true` uses a fraction
in 0..1. These nonpixel widths skip width animation, matching source. Zero plain
width means the 255px default. Height 0 fills the parent. `custom_box` supplies
surface appearance; layout, collapse dimensions and padding remain controlled
by Sidebar. Source clears root padding, so CUI does too. The default background,
foreground, border and accent use the five Sidebar Theme tokens. The left side
has a right border; the right side has a left border.

Header/footer callbacks receive effective Icon-collapse state. The sidebar's
outer header inset is top 12/horizontal 12 expanded,8 collapsed. Footer uses
bottom 12/horizontal 12 expanded and top 8/horizontal 8/bottom 12 collapsed. Icon
mode adds 8px between header/body/footer. `cui_sidebar_header` and
`cui_sidebar_footer` provide the separate source 8px padded rounded hover/selected
surface. Their content owns layout and decisions about hiding its labels. An
optional `on_activate` is a pointer-only Group action for host dropdown/menu
composition; it introduces no Tab stop. Descendant controls keep activation
priority. Header/footer content gets a temporary Theme copy with `text` set to
the inherited Sidebar foreground/accent foreground. Do not retain that pointer.

`cui_sidebar_group` exposes a labelled Group and a 32px label row with font 12,
horizontal 8 inset and 70% Sidebar foreground. Icon collapse omits that row.
Group callbacks can compose `cui_sidebar_menu`; the menu uses 8px item gaps.
Menu items expose TreeItem semantics with accessible-name override, controlled
active selection, expanded/level/controls metadata, source 28px expanded rows,
8px padding/gap and rounded corners. Icon collapse centers the icon, omits label,
suffix, caret and descendants, and preserves submenu state. Nested descriptors
can retain their own collapsed flag; the top-level menu overrides it with the
menu's collapsed argument, as in source.

Enable the row to accept `CUI_ACCESSIBILITY_ACTIVATE` from a host through
`cui_queue_accessibility_action`. It targets the mounted Item by ID, preserves
focus, and follows the same activation and expansion rules as Enter. A separate
`CUI_ACCESSIBILITY_FOCUS` request reveals the focused row in the scrollable
Sidebar body. Disabled Items and omitted descendants are ineligible.

A submenu requires persistent `cui_sidebar_item_state`. `default_open` initializes
it once when the item first has children. Removing and re-adding children retains
that state. An optional `expanded` pointer supplies a controlled value; requests
go to `on_expand` and the owner updates the pointed value. `click_to_open` takes
precedence over `click_to_toggle`; neither is enabled by default. Row activation
always invokes `on_activate`, while a caret toggles expansion without invoking
the row callback. Validated queued activations are reduced in input order rather
than collapsed to a single action. The source disabled flag suppresses only row
activation and hover: the separate caret and suffix controls stay independently
enabled. `disable_caret` is an explicit additional option. The submenu rule sits
at 14px and children start at 25px, including its 1px border and 10px inset; children
have 4px gaps and 2px vertical padding.

For an account tree, retain one state per expandable account in your application
struct. Initialize it to zero once, rather than resetting it in the frame loop:

```c
typedef struct { cui_sidebar_item_state account; } mail_sidebar_state;

void draw_accounts(cui_context *ui, const cui_theme *theme, mail_sidebar_state *state) {
    const cui_sidebar_menu_item folders[] = {
        {.id = cui_id_from(ui, "account/inbox"), .label = CUI_STR("Inbox"),
         .icon = CUI_STR("inbox")},
        {.id = cui_id_from(ui, "account/archive"), .label = CUI_STR("Archive"),
         .icon = CUI_STR("archive")}
    };
    const cui_sidebar_menu_item account = {
        .id = cui_id_from(ui, "account"), .label = CUI_STR("alice@example.com"),
        .state = &state->account, .default_open = true, .click_to_toggle = true,
        .children = folders, .child_count = sizeof folders / sizeof folders[0]
    };
    cui_sidebar_menu(ui, cui_id_from(ui, "accounts"), theme, &account, 1, false);
}
```

Add `on_activate` and `user` to folder descriptors to select a mailbox. Descriptor
arrays may be rebuilt each frame; their state pointers must remain valid. Omitting
`state` does not create context-owned expansion state. `CUI_STR("Inbox")` also
works in a static descriptor initializer; runtime strings use `cui_string`.

Named icons use the actual context-owned Icon resource helper; no text glyphs
or rectangle placeholders represent them. The four panel toggle icons and
ChevronRight are in the default embedded bundle. The caret is 16px and rotates
90 degrees when open. Menu named icons default 16px; `icon_content` supports an
application-owned custom Icon/path/state/style. It receives the row foreground
through the temporary Theme's `text`. `label_content` and `custom_label_box`
bridge source label styling, with accessible text still supplied by the label
or accessibility override. Suffix content gets the same inherited foreground.
Callbacks own any further controls, loaders or persistent state they compose.
Built-in rows use accent colors for selection. Custom label callbacks own their
paint and can use the same box typography.

Collapsed icon items use the real delayed Tooltip primitive. Supply
`tooltip_options.viewport` with the host viewport; the default side is Right,
including a right-side Sidebar, as in source. Default open delay is 500ms. An item
state is needed for this lifecycle; iconless items have no collapsed tooltip.
`context` runs after the item and can compose the existing ContextMenu helper
with application-owned menu state/actions. Header/footer host actions can open
those menus or other popup components; the module does not invent a second
menu manager. Popup helpers retain their own viewport/activation contracts.

The toggle is a 24px Small ghost button with a 16px panel-left/right-open/close
icon, controlled collapsed state and `on_change`. Supply an accessibility label:
the source toggle has no implicit accessible name. Its owner updates the
Sidebar's collapsed option. Ordinary Tab and Enter/Space activate item/caret
controls in CUI; the source row only supplies pointer click behavior, so row
keyboard activation is an explicit accessibility improvement. No invented
roving arrow-key tree policy replaces the source's composition. Sidebar widths
and row sizes follow source; it does not claim four selectable sizes where the
frozen API has no Sizable interface.

The browser gallery forwards pixel wheel deltas as precise CUI scroll events for Scrollable, Sidebar and VirtualList. Fractional deltas retain their distance rather than being multiplied by the widget's discrete wheel step. Native hosts can opt into the same contract with `cui_event.scroll_precise = true`; discrete wheel events continue to use the configured step. Sidebar's absolute content position follows its scroll model, while the scrollbar stays anchored in the viewport.


## Set typography for navigation labels

Set text defaults on an enclosing box to share a font and line height across
built-in group headings, menu items and nested items. This example scopes the
text to one virtual entry. Family 2 uses the registered host face for that ID.
Use family 0 for the host's default face. The gallery's **Large navigation
text** control uses its serif face.

<!-- sidebar-typography-example-begin -->
```c
#include "cui/cui_sidebar.h"

bool draw_project_navigation(cui_context *ui, const cui_theme *theme, cui_id group_id,
                             bool collapsed, cui_sidebar_content_fn draw_menu, void *user) {
    cui_begin_box(ui, 0, (cui_box){.width = -1});
    const bool ok = cui_set_text_defaults_v2(
        ui, (cui_text_defaults_v2){
            .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                      CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
            .style = {.family = 2, .weight = CUI_TEXT_WEIGHT_MEDIUM},
            .font_size = 20,
            .line_height = 28
        });
    const bool submitted = ok && cui_sidebar_group(ui, group_id, theme, cui_string("Projects"),
                                                       draw_menu, user, collapsed);
    cui_end_box(ui);
    return submitted;
}
```
<!-- sidebar-typography-example-end -->

Text defaults also support italic, monospace and tracking when the host
provides tracked text. Expanded rows grow to fit the scoped line and their
vertical padding. Built-in labels use one line and clip to the space left by
the icon, suffix and caret. The accessible name keeps the complete label.
The scoped color applies to ordinary labels and group headings. Active,
hovered and disabled rows use the theme's corresponding colors. Without a
typography scope, expanded menu rows retain the default 28px sizing. A custom
label box or renderer can specify its own text layout.

For immediate virtual entries, update their height estimates and revisions
when changing the typography. Retained C inherits the scope from an enclosing
Row or Column via `cui_bridge_set_text_defaults_v2` and updates estimates for
offscreen menu branches itself. The icon rail omits the labels, and opening
it again restores the scoped typography. Pinned slots can set their own
typography on the slot Column. [Typography guide](TYPOGRAPHY.md#share-typography-with-a-box)

## Pin a header and account footer in retained C

Create the Sidebar and its navigation Items normally. Use
`cui_bridge_sidebar_slot_create_v1` to add one optional Column at each pinned
edge. The slots use the app's normal node and key ownership and sit outside the
64 top-level body Items. Author Row, Column, Label, Icon, Avatar, Button or Menu
descendants. Expanded slots also accept Input, Select, Combobox and
DropdownButton. Menu and choice Items are leaves and belong to their control.

```c
cui_bridge_node footer, account;
cui_bridge_status status = cui_bridge_sidebar_slot_create_v1(
    app, sidebar, CUI_BRIDGE_SIDEBAR_FOOTER_V1, "account-footer", &footer);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_node_create(app, footer, CUI_BRIDGE_BUTTON,
                                    "account", &account);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_text(app, account, "Account settings");
```

Use `CUI_BRIDGE_SIDEBAR_HEADER_V1` to attach the workspace name or a header
action. Scroll input moves the Item body. The pinned Buttons keep their own
geometry and activation, including standard Tab and accessibility actions.
Use the app's ordinary Click drain after step and match each Button's full
handle. An account Click leaves the selected Item and scroll position alone.
Disabling the Sidebar or a slot also disables its Buttons.

An empty slot reserves no height. `cui_bridge_set_open(app, sidebar, 0)` folds
the rail into Icon mode. Use `CUI_BRIDGE_SIDEBAR_COMPACT_HEADER_V1` and
`CUI_BRIDGE_SIDEBAR_COMPACT_FOOTER_V1` for optional, separately keyed content in
this mode. The compact Columns center their children in a 32-pixel lane. Only
the pair for the active mode is submitted. The other pair keeps its handles
while its controls leave pointer, keyboard and accessibility traversal.
Use an expand Button outside the rail to offer the same control in both modes.
Removing a slot removes its descendants.

### Lay out an account rail beside the main pane

Place the Sidebar and a growing content pane in a definite-width Row. The
expanded Sidebar reserves its width from `cui_bridge_set_visual_size`, or 255
logical pixels at zero. Icon mode reserves 48. This also works when a fitting
Column wraps the Sidebar and adds its own padding. A growing TextView next to
the rail wraps to the space available on the same frame as an expand, collapse,
or host resize. See the [retained row sizing recipe](RESPONSIVE_LAYOUT.md#fill-the-remaining-width-beside-a-fixed-pane).

Use height `-1` to keep the Sidebar's footer at the bottom of the workspace
as the window changes height. In a root Column, make the toolbar a fixed-height
Row. Give the workspace Row the remaining height and place the Sidebar and
page Column inside it.

```c
cui_bridge_set_visual_size(app, toolbar, -1, 44);
cui_bridge_set_visual_size(app, workspace, -1, -1);
cui_bridge_set_visual_size(app, sidebar, 232, -1);
cui_bridge_set_visual_size(app, page, -1, -1);
```

The account control moves with the footer while the body gets its own scroll
range. The same fill height works in compact mode. A Sidebar can also take
its share directly in a definite Column. An intrinsic parent may need a
measurement frame. When the allocation reaches zero, navigation stays
selected and the controls leave the frame. Positive heights fix the rail's
height, and zero restores the 320-pixel default. The example uses the retained
C API. [Harbor Workspace source](../bindings/bridge/examples/sidebar_workspace.c)

### Fit a rail above a growing editor

In an ordinary definite Column, give the Sidebar visual height `-1` and
place an auto-growing Textarea after it. A single filling rail resizes when
the editor changes height on that frame. The header stays at the top and the
account footer moves with the bottom edge. The body and scrollbar use the
space between them. The scroll position is preserved within the new range
and is kept while the body is too short to scroll. This behavior applies in
both expanded and compact modes.
[Textarea layout](TEXTAREA.md#reflow-a-retained-textarea)

### Open account actions from the footer

Create a retained Menu below the footer and add a direct Item per action.
Use distinct keys if you also create a compact Menu. A footer popup prefers
to open above the trigger and a header popup prefers below. CUI fits either
popup inside the window. Wheel input outside the open popup can still scroll
the Sidebar body. Press the trigger again to close its popup or press another
control to move focus there.

```c
cui_bridge_node menu, settings;
cui_bridge_status status = cui_bridge_node_create(
    app, footer, CUI_BRIDGE_MENU, "account-menu", &menu);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_text(app, menu, "Alex Morgan");
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_node_create(app, menu, CUI_BRIDGE_ITEM,
                                    "account-settings", &settings);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_text(app, settings, "Account settings");
```

After step, read the Menu's ordinary Change and match its copied
`selected` handle from `cui_bridge_poll_event_ex`. To read the same record
with input evidence, request `CUI_BRIDGE_VALUE_MENU_COMMAND_V1` and use
`payload.menu_command.command`. Opening, Escape and losing a pinned slot
do not queue a command. Selection and Escape return focus to the trigger.
Collapsing the rail retires the expanded popup and leaves the Menu and its
last confirmed Item available for reuse when the rail expands. Menu commands
do not change the current Sidebar route. Disable the slot or the Sidebar to
disable its Menu.

### Pair a primary account action with a menu

Create a DropdownButton in the expanded header or footer. Use the primary
half to open the Account page and the caret half to offer other commands.
The example fits a 152-pixel split button beside an Avatar. Leave the width
at zero to fill the lane when the split button sits on its own.

```c
cui_bridge_node profile, signout;
cui_bridge_status status = cui_bridge_node_create(
    app, footer, CUI_BRIDGE_DROPDOWN_BUTTON, "profile", &profile);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_text(app, profile, "Alex Morgan");
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_detail_text(app, profile, "Account actions");
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_design_size(app, profile, CUI_BRIDGE_SIZE_SM);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_visual_size(app, profile, 152, 0);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_node_create(app, profile, CUI_BRIDGE_ITEM, "signout", &signout);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_text(app, signout, "Sign out");
```

Poll with `CUI_BRIDGE_VALUE_MENU_COMMAND_V1`. The primary half sends the
ordinary Click. A command sends an activation with the copied Item handle in
`payload.menu_command.command`. Both are independent of Sidebar route
selection. The popup spans the two halves. A header prefers below and a footer
prefers above. Escape returns focus to the caret. Body scrolling remains
available outside the popup. Disabling or hiding its anchor closes the popup
and keeps the control's last selected Item. Use a single Menu in the compact
footer. The [Harbor Workspace](../bindings/bridge/examples/sidebar_workspace.c)
exercises both modes.

### Add a workspace picker or search box

Use an expanded header or footer for a single-line Input, Select or Combobox.
Add choice Items as direct children. The controls fill the lane by default.
Use `cui_bridge_input_configure_layout_v1` for Input or
`cui_bridge_set_visual_size` for Select and Combobox when you want a narrower
control in a Row.

```c
cui_bridge_node workspace, harbor;
cui_bridge_status status = cui_bridge_node_create(
    app, header, CUI_BRIDGE_COMBOBOX, "Switch workspace", &workspace);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_detail_text(app, workspace, "Choose a workspace");
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_node_create(app, workspace, CUI_BRIDGE_ITEM, "harbor", &harbor);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_text(app, harbor, "Harbor");
```

Poll `cui_bridge_poll_value_notification_v1` with
`CUI_BRIDGE_VALUE_COMBOBOX_V1` and handle
`CUI_BRIDGE_COMBOBOX_SELECTION_V1` to switch workspaces. The query record
reports edits as the user types. Select uses the ordinary Selection record.
Input exposes Text Change, and can opt into Submit with
`cui_bridge_input_set_submit_notifications_v1`. Each record identifies its
own control. The app decides whether to update the current Sidebar route.
[Typed notification examples](BRIDGE_VALUE_NOTIFICATIONS.md)

Header choices prefer below and footer choices prefer above. The body can
scroll while a pinned popup is open. Escape closes the popup and restores
focus to its trigger. Inside a retained Dialog, a later Escape closes the
Dialog. Use an [explicit rail size](#put-a-sidebar-inside-a-composed-dialog)
when mounting the Sidebar in a composed Dialog.

Disabling the slot or collapsing the rail closes the popup. Expanding restores
the control with its existing value and handle. In compact mode, keep the
workspace action reachable with a Button or Menu.

### Add route artwork

Add one decorative Icon as a direct child of each body Item. That child can
use an embedded catalog name or an owned SVG from
`cui_bridge_icon_configure_node_v1`. The Item's text stays its accessible name
and tooltip label. Clicking or tapping the artwork activates the Item in
either mode, just like keyboard activation. The Sidebar queues its Change
before the Item Click. Accessibility exposes Focus for Items and Activate
for pinned Buttons.

```c
cui_bridge_node artwork;
cui_bridge_status status = cui_bridge_node_create(
    app, projects, CUI_BRIDGE_ICON, "projects-icon", &artwork);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_text(app, artwork, "folder");
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_visual_size(app, artwork, 16, 16);
```

### Group routes under an Item

Use the regular Item constructor below another Item. Set the parent open once
to start with its children visible. The app can select any descendant with
`cui_bridge_set_selected`, including one in a closed group.

```c
cui_bridge_node activity;
cui_bridge_status status = cui_bridge_node_create(
    app, projects, CUI_BRIDGE_ITEM, "activity", &activity);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_text(app, activity, "Activity");
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_open(app, projects, 1);
```

The row opens its route. The separate caret expands or collapses its children.
Icon mode displays the top-level Items while keeping descendant selection and
expansion for when the rail reopens. Disabling a branch disables its
descendant rows and carets. Removing a selected Item or its ancestor clears
selection.

Use the existing queue after step. A caret action queues one
`CUI_BRIDGE_VALUE_DISCLOSURE_V1` change with the Item as origin and the Sidebar
as owner. Its payload includes the previous and new open values and the
available input source and index. A row action queues Sidebar Change with
the selected Item handle and then Item Click. Choose one record for routing
the page. Programmatic setters enqueue no interaction records. The Sidebar
virtualizes top-level branches. An open branch submits its nested Items
together. Keep branches within the frame budget of the rest of your UI.

Pinned regions, nested Items and Item artwork are available in retained C.
The language builders offer flat Items. Accessibility Activate on an Item
queues its ordinary navigation records in both rail modes. The independent
caret still queues a disclosure record. The Linux X11 AT-SPI fixture verifies
these actions in the expanded retained rail, including selection without a
focus change. See [native Sidebar coverage](NATIVE_ACCESSIBILITY.md#sidebar-actions)
for adapter limitations and remaining screen-reader checks.

The [Harbor Workspace example](../bindings/bridge/examples/sidebar_workspace.c)
opens Activity under Projects. Search for Ferry in the header picker to switch
workspaces. Both footer menus expose Account settings and toggle the sample's
local sign-in state. The navigation and page each scroll within the height
available below the toolbar. The page holds a fixed heading above a
scrollable TextView. Both viewports use an
[idle-hiding scrollbar](SCROLLBAR_APPEARANCE.md#set-a-style-on-one-retained-c-viewport).
Open Help to read and select the sample Markdown document.
[Fill a page with a TextView](TEXT_VIEW.md#fill-the-viewport-below-a-page-header)

Use a C11 compiler, CMake and Ninja. Native mode also needs SDL 3 with the CUI text
backend and a font file. Follow the [native setup guide](NATIVE_APP_STARTER.md)
for platform dependencies and the compiler and linker commands for a separate
application. The example target links the C bridge for you.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_sidebar_workspace_example
./build/bridge_sidebar_workspace_example
./build/bridge_sidebar_workspace_example --native /path/to/your-font.ttf
```

The first invocation verifies navigation, workspace selection and account
actions without a window. The second opens the workspace in an SDL-enabled build.
