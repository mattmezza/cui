# Tree

`cui_tree.h` adds a retained bounded hierarchy, independent headless behavior and an ordinary styled Tree. Nodes are a preorder array of nonzero stable keys, borrowed labels, depths and disabled flags. The first depth is zero, depth increases by at most one and the maximum is 63. Application-owned expansion flags and selected key remain controlled. Nodes/labels must remain immutable and alive until a successful rebuild; changing expansion flags externally requires rebuilding the visible projection.

Create a model with capacity up to 100,000 nodes. Two preallocated banks hold hierarchy, visible projection and key lookup. Rebuild validates depth/keys and swaps banks only on success, preserving the preceding model on capacity, duplicate-key or invalid-input errors. Uniform rebuilds allocate no memory after model creation. Node lookup uses a bounded open-addressed key table; parent and branch lookups are constant time. Rebuild and expansion changes flatten the hierarchy in linear time. The memory-byte accessor reports model-owned allocations. The array representation also lets an application replace asynchronously loaded data without a platform-specific filesystem dependency.

Rows select and report activated keys through ordinary pointer or Enter/Space activation. Separate expand buttons toggle branches. Up/Down moves between enabled visible rows, Home/End selects endpoints, Left collapses or moves to an enabled parent, and Right expands or visits an enabled direct child. Consecutive events reduce in input order. Selection follows navigation unless manual selection is requested. Disabled rows cannot activate/navigate; enabled descendants of an externally expanded disabled parent remain independent. Collapse preserves a hidden selected key until the application or a later selection changes it. Typeahead wraps through visible enabled rows. A matching prefix moves focus and follows the same automatic or manual selection policy as arrow navigation.

Typeahead accepts inline and length-delimited UTF-8 text. It uses Unicode
simple lowercase, with both Greek lowercase sigmas treated alike. For example,
`é` matches `Ébauche.md`. Repeating a matching Unicode character cycles through
the matching rows. Pass elapsed seconds as `dt` to clear the prefix after
750 ms of inactivity.

Tree examines the first 64 bytes of each text event and stores up to 63 bytes
of complete UTF-8. It skips control characters in the ASCII and C1 ranges and
ignores malformed bytes. Matching uses the input's existing normalization.
On SDL3, printable keys use the active keyboard layout outside a text-input
session. Confirm a row with Enter or Space to invoke it.
[Host text and typeahead](IME.md#keyboard-typeahead-outside-an-editor)

Semantic snapshots identify TREE and TREEITEM roles, stable parent relationships, expanded/selected/disabled details and a roving Tab stop. Expand controls are pointer/programmatic focus targets with no additional Tab stops. Retained row activation is verified through the optional Linux X11 AT-SPI adapter. Physical screen readers and other native adapters remain open.

Tree virtualization emits only the visible window and overscan.
Scroll state accepts fractional logical pixels. The styled Tree clips shifted
rows to its viewport and ancestor clips. Overscan rows outside the viewport
have no pointer hit targets. Separate reduce and submit APIs let custom
renderers apply the scroll offset before registering semantics inside their
clip. The combined base function emits no draw commands. See
[Scrollbar appearance](SCROLLBAR_APPEARANCE.md) to style or hide the styled
Tree scrollbar. Automatic height measurement and anchoring scroll to an Item
across arbitrary external reorders remain open.

The styled Tree paints indented theme-colored rows, SVG expansion chevrons, selected surfaces and focus borders. The Base model and public node accessors also support application-specific
row painting.

Tests cover transactional rejection and preserved models, parent/subtree structure, expand/collapse, a 10,000-node viewport and 1,000 deterministic expansion rebuilds compared with an independent ancestor scan. Routed keyboard/pointer tests run all four themes and verify multiple navigation events, disabled skipping, direct-child/parent behavior, expansion controls, typeahead/repeated letters, activation, manual selection and semantic hierarchy. Fractional-scroll tests verify measured row positions and reject overscan pointer targets. The same event suite builds with `CUI_TREE_BASE_ONLY`, links only core/base Tree and emits no draw commands. Strict C11 warnings, fully instrumented ASan/UBSan and existing CTest pass before submission. Build/distribution registration belongs to the integrator.

The Tree advertises itself as a scroll target when it has overflow and is
enabled. A wheel notch moves by the fallback row height, while a touch pan or precise wheel delta
moves by logical pixels. A tap can select a row or expand a branch. Once a drag
passes the tap threshold, release leaves the selection alone. Tree consumes
routed deltas that move its viewport. A delta that cannot move it can reach
an enclosing scroll target or the browser page. Keyboard navigation reveals
the active row when it moves the cursor.

Items expose one-based hierarchy level, sibling position and sibling set size,
including disabled siblings and siblings outside the virtual window. Parents
remain logical keyed relations even when their row is unmounted by virtualization;
a DOM adapter cannot resolve an unmounted parent element directly. Sibling metadata
is computed during rebuild, without rescanning the hierarchy during rendering.

## Fit the file tree to its pane

Set `cui_tree_options.width = -1` when submitting the Styled Tree inside a
column with a definite inner width. A retained C Tree accepts width `-1` with
`cui_bridge_set_visual_size` to follow a definite Column or share a definite
Row. An unresolved width uses the default viewport. A definite zero width
omits the Tree for that frame, ends any drag and keeps the selection.

For a file browser with a fixed toolbar, give the Tree the rest of the
Column's height. A definite Row gives the Tree its inner height, so the
navigation and document panes can end at the same baseline.

```c
cui_bridge_set_visual_size(app, toolbar, -1, 38);
cui_bridge_set_visual_size(app, files, -1, -1);
```

A positive height fixes the viewport. Zero or unresolved height uses 200
logical pixels. A zero allocation omits the Tree, ends active drags and keeps
selection, expansion and scroll state. A queued reveal uses the new viewport
when the Tree returns.

For an editable notes pane, mount the Tree before an
[auto-growing Textarea](TEXTAREA.md#reflow-a-retained-textarea) in the same
definite Column. Give the Tree height `-1` and make it the only height-filling
child. Typing updates the visible rows and scrollbar on the edit frame.
While the Tree is visible, a queued Item reveal also uses that frame's final
height. If the notes editor takes all the available room, the Tree preserves
its offset and waits for space before revealing the queued Item.

For a file browser with a preview, put a filling Row before the notes
editor. Set the Tree to width `0` and height `-1` and the preview TextView
to `-1` on both axes. The Tree keeps its default 240-pixel width where it
fits beside the preview. Both panes use the current editor height.
[Side-by-side panes](RESPONSIVE_LAYOUT.md#fit-side-by-side-panes-above-a-growing-editor)

Built-in labels and loading text use the pane's font size, face, spacing and
line height with their theme role colors. Long labels occupy one clipped line
and keep the complete name for filtering, typeahead and accessibility. Row
heights stay stable through resize and type changes. Leave room for the line
height plus eight logical pixels of vertical padding when setting a height.
For multiline rows, use passive row content and supply a suitable height.

The file explorer example puts these defaults on a growing Column that owns
the Tree. [Example source](../bindings/bridge/examples/tree_context_actions.c)

```c
const cui_bridge_text_defaults_v2 file_type = {
    .struct_size = sizeof file_type,
    .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
    .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT |
              CUI_BRIDGE_TEXT_DEFAULT_WEIGHT,
    .font_size = 16,
    .line_height = 20,
    .weight = CUI_BRIDGE_FONT_WEIGHT_MEDIUM,
};
require(cui_bridge_set_visual_size(app, pane, -1, 0));
require(cui_bridge_set_text_defaults_v2(app, pane, &file_type));
require(cui_bridge_set_visual_size(app, files.tree, -1, 200));
```

## Give individual rows more room

Use the Tree-wide `row_height` option for the usual row. Pass an immutable
parallel array to `cui_tree_rebuild_rows` when a subset needs different
heights. Zero uses the fallback. Positive overrides accept fractional logical
pixels from 1 through 4096. Supply a height for each entry in the authored
preorder, including collapsed and filtered Items.

```c
static const cui_tree_node rows[] = {
    {.key = 1, .label = CUI_STR("src")},
    {.key = 2, .label = CUI_STR("core.c"), .depth = 1},
    {.key = 3, .label = CUI_STR("base.c"), .depth = 1},
};
static bool expanded[] = {true, false, false};
/* core.c has two lines of passive content. */
static const float row_heights[] = {0, 52, 0};

cui_tree_error rebuilt = cui_tree_rebuild_rows(model, rows, expanded, NULL,
                                               row_heights, 3);
cui_tree_options options = {.width = 260, .height = 200, .row_height = 32};
```

Keep the height array alive and immutable until the next successful rebuild.
The layout uses the same geometry for rendering, hit testing, scrollbar,
keyboard navigation and keyed reveal. Rebuild when the app's content
measurements change. Scroll keeps its logical offset where the updated
size allows it. Collapse, expansion and filtering keep the authored
overrides, and either legacy rebuild returns to uniform heights.
The first mixed rebuild allocates bounded model storage, reported through
`cui_tree_memory_bytes`. The fixed-height path keeps its direct lookup.

For a custom Base submission, use the same fallback in `cui_tree_viewport`
and `cui_tree_row_metrics`. The latter gives the height and unscrolled top
for a visible position. Position each row at `top - view.scroll` within the
clipped viewport. Styled rendering applies the geometry automatically.
The gallery's **File details** control shows regular rows alongside rows
with additional lines.

In retained C, set the height on the Item between steps.

```c
cui_bridge_status status = cui_bridge_tree_item_set_row_height_v1(app, readme, 44);
```

The next Step uses the new height. Zero restores the default. Moving the
Item to another Tree carries its height with it. The setter emits no
transition notification. The [file picker](../bindings/bridge/examples/tree_multi_selection.c)
uses two passive labels in a taller file row. The five language builders
currently omit per-Item height authoring.

## Reveal a row by key

Use `cui_tree_reveal_item` before submitting the Tree, with the same options
used to render it. For example, a search result outside the Tree can scroll
to a file and open its containing folders.

```c
cui_tree_options options = {.width = 260, .height = 200, .row_height = 28};
if (jump_to_search_result) {
    bool found = cui_tree_reveal_item(model, &state, result_key, options,
                                     CUI_TREE_REVEAL_CENTER, true);
    show_missing_result = !found;
}
cui_tree(ui, tree_id, theme, model, &state, &selected_key, options);
```

Use `CUI_TREE_REVEAL_NEAREST` to move only as far as needed, or choose
`CUI_TREE_REVEAL_TOP`, `CUI_TREE_REVEAL_CENTER` or `CUI_TREE_REVEAL_BOTTOM`.
Alignment clamps to the scroll range. With nearest alignment, an oversized
row can already contain the whole viewport and leave the offset unchanged.

Pass `true` to open collapsed ancestors. This writes the existing borrowed
expansion flags, preserving the stored flags of ancestors the filter already
opens. A filtered-out row or a key absent from the loaded snapshot returns
false. A row behind a collapsed ancestor also returns false when expansion is
off. A successful call can leave the viewport in place. The operation accepts
disabled rows and leaves selection and typeahead alone. Typical virtualization
rules still apply. A focused row can lose focus on the next submission if it
leaves the virtual window. Reveal sends no callbacks or input-driven results.
Call it on the UI thread, and request a frame if your host is idle.
This API is available in immediate Base and Styled C.

## Reveal a retained C Item

Queue the request with `cui_bridge_tree_reveal_item_v1` between steps. The
Item must belong to that Tree. For example, call it when polling the activation
of a Reveal button, after the step that delivered the activation.

```c
cui_bridge_status status = cui_bridge_tree_reveal_item_v1(
    app, files, readme, CUI_BRIDGE_TREE_REVEAL_CENTER_V1, 1);
```

The next submitted snapshot uses the Tree's current height and filter. One
request is pending per Tree. A later valid request replaces it, and a Tree
inside a closed panel keeps it until submission. If the target is removed,
filtered out or still hidden behind a collapsed ancestor with expansion off,
the bridge discards the request. `CUI_BRIDGE_OK` confirms that it was queued.
Opening ancestors updates their checked state before input reduction.
The request does not issue retained notifications or change selection.
The five language builders omit keyed reveal.

The file explorer example includes **Reveal README.md** alongside filtering
and row actions. Build and run it with the bundled font.

```sh
cmake --build build --target bridge_tree_context_example
./build/bridge_tree_context_example --native third_party/inter/Inter-Regular.otf
```

[Retained file explorer source](../bindings/bridge/examples/tree_context_actions.c)

## Reveal a mounted Item with assistive technology

In Styled C and retained C, ScrollTo reveals an enabled Item or its branch
button in a scrolling Tree, including when the scrollbar is hidden. Styled C
also supports targets mounted through overscan. Use the current frame's stable
row or branch button ID when queuing an action in a C host.

```c
cui_id item = cui_tree_row_id(files_id, readme_key);
if (cui_accessibility_action_supported(ui, item, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW)) {
    cui_queue_accessibility_scroll_into_view_v1(ui, item, CUI_ACCESSIBILITY_SCROLL_BOTTOM_EDGE);
}
```

The action frame revalidates the target and the next submission applies the
offset. The action leaves selection, expansion and the Tree cursor alone.
Focus stays in place while the focused row remains mounted. A current offset
change or a row drag takes precedence. To bring an unmounted row into the
window, use [keyed reveal](#reveal-a-row-by-key). Enable ancestor expansion
for a collapsed path and clear the filter if it excludes the target. The
optional Linux AT-SPI provider routes native ScrollTo requests.
[Placement and timing](ACCESSIBILITY_ACTIONS.md#scroll-into-view)

## Compose a file tree row

Use `cui_tree_present` for icons, labels and other passive content. The callback
replaces the visual label in a clipped horizontal lane with vertically centered
children. Tree draws the indentation, branch control, selection and focus border.
It also keeps the original `cui_tree_node.label` for accessibility and typeahead.
Keep any information required to identify the row in that label.

```c
#include "cui/cui_icon.h"
#include "cui/cui_tree.h"

static void file_row(cui_context *ui, const cui_theme *theme,
                     const cui_tree_row_info *row, void *user) {
    (void)user;
    const char *name = row->branch ? (row->expanded ? "folder-open" : "folder")
                                   : "file-text";
    cui_id icon = row->row_id ^ cui_id_from(ui, "file-icon");
    cui_icon_named(ui, icon, theme, cui_string(name), (cui_icon_options){
        .size = CUI_ICON_SMALL, .custom_color = true, .color = row->text_color});
    cui_text(ui, row->node.label, theme->font_size, row->text_color);
}

cui_tree_result draw_files(cui_context *ui, cui_id id, const cui_theme *theme,
                           cui_tree_model *model, cui_tree_state *state,
                           cui_id *selected, cui_tree_options options) {
    return cui_tree_present(ui, id, theme, model, state, selected, options,
                            (cui_tree_presentation){.content = file_row});
}
```

Each submitted row runs the callback once, including overscan. The callback sees
the row after input reduction. `row->node.key` and `row->row_id` are stable for
the row in this Tree. `node_index` is the current model position. The callback,
row-info pointer and user pointer are borrowed for submission. Keep text and
other referenced paint resources valid through rendering. Callers keep ownership
of the Tree model and selection. Use ordinary child layout and leave interaction,
model mutations and portal submission to the owner outside the callback.

Descendants paint but expose no input targets or semantic nodes. Clicking a
decorative child activates the row. Use `cui_tree_present_events` when you need
synchronous typed observers as well as the row callback. Open **Tree** in
the WASM gallery for the file explorer and its copyable C example.

## Compose a retained C Tree row

Keep the file name on the Item for accessibility, filtering and typeahead.
Attach one passive Row and use it to lay out the visible content. The file
explorer opens the same item-specific actions when you right-click its
file name, icon, or type badge.

```c
cui_bridge_node content, icon, name, type;
require(cui_bridge_set_text(app, readme, "README.md"));
require(cui_bridge_tree_item_content_create_v1(app, readme, "readme-row", &content));
require(cui_bridge_set_gap(app, content, 8));

require(cui_bridge_node_create(app, content, CUI_BRIDGE_ICON, "readme-icon", &icon));
require(cui_bridge_set_text(app, icon, "file-text"));
require(cui_bridge_set_visual_size(app, icon, 14, 14));

require(cui_bridge_node_create(app, content, CUI_BRIDGE_LABEL, "readme-name", &name));
require(cui_bridge_set_text(app, name, "README.md"));

require(cui_bridge_node_create(app, content, CUI_BRIDGE_BADGE, "readme-type", &type));
require(cui_bridge_set_text(app, type, "MD"));
```

The Row fills the clipped content lane beside the indentation, branch toggle
and optional multi-select indicator. The Tree uses its usual fixed row height.
Use Row, Column, Label, Badge, Avatar, Kbd, Tag, Icon or Image as decoration.
Labels inherit the current row foreground unless you set a text color.
A plain row still paints its built-in label and loading indicator. For an
authored row, supply its visual loading feedback when you set the branch
state to Loading. The Tree still exposes that branch's busy state.

The owner can add or remove content between steps. Remove the Row to restore
default painting. Removing the Item frees its Row and descendants. A collapsed
or filtered-out Item keeps its live handles and omits its content. Decoration
uses bridge node capacity independently of the Tree's Item limit. Existing
selection, context and invocation records continue to report the Item.
Python, JavaScript, TypeScript, Go and Rust builders use the built-in label.

The [runnable file explorer](../bindings/bridge/examples/tree_context_actions.c)
is built as `bridge_tree_context_example` with `CUI_BUILD_BRIDGE=ON`. Run it
without arguments for the headless scenario, or use the native launch above.

## Move a retained C subtree

Call `cui_bridge_tree_item_move_v1` after your application decides on a
destination. The file explorer's **Move to Archive** button takes the Item
from the context request, moves it, and reveals its new location.

```c
/* Run on the owner thread between steps, after the button activation. */
require(cui_bridge_tree_item_move_v1(app, item, archive, CUI_BRIDGE_TREE_MOVE_INTO_V1));
require(cui_bridge_tree_reveal_item_v1(app, files, item, CUI_BRIDGE_TREE_REVEAL_NEAREST_V1, 1));
```

Use `CUI_BRIDGE_TREE_MOVE_BEFORE_V1` or
`CUI_BRIDGE_TREE_MOVE_AFTER_V1` to place the subtree alongside another Item.
After places it after the anchor and all of the anchor's descendants.
`CUI_BRIDGE_TREE_MOVE_INTO_V1` appends it as the anchor's last child.
Pass the containing Tree in place of an Item to append at the root.

The move keeps Item handles, relative depths inside the subtree, decoration,
checked flags, selection and queued events. It allocates no memory and
queues no notifications. Stale handles, cross-Tree anchors, destinations in
the moved subtree and invalid current depths leave the Tree unchanged. An
Item moved beneath a collapsed folder stays hidden until the folder opens.
Use Reveal to open ancestors when that suits the action. Focus and accessibility
relations update with the next layout and use the existing Tree rules.

The [file explorer](../bindings/bridge/examples/tree_context_actions.c)
exercises this in its headless scenario and in the native window.

To enable native drag and drop in either selection mode, configure the Tree
before the next step and read the optional wide collection notification.

```c
require(cui_bridge_tree_set_drop_requests_v1(app, files,
                                             CUI_BRIDGE_TREE_DROP_MOUSE_PEN_V1));
/* Poll using CUI_BRIDGE_COLLECTION_TREE_DROP_V2. */
if (event->payload_kind == CUI_BRIDGE_PAYLOAD_TREE_DROP) {
    cui_bridge_tree_drop_notice_v1 drop = event->payload.tree_drop;
    /* Check your application's move policy and handle stale Item handles. */
    status = cui_bridge_tree_item_move_v1(app, event->node, drop.anchor, drop.placement);
}
```

The native and headless file explorer use one move handler for both the
drop proposal and the **Move to Archive** action. See the
[retained notification contract](BRIDGE_VALUE_NOTIFICATIONS.md#retained-tree-drop-requests).

## Move selected subtrees together in retained C

Pass selected Item handles to `cui_bridge_tree_items_move_v1` between steps.
Use the same placement constants as the single-Item function. The batch
operation can also move Items into another Tree in the same application.
Pass the destination Tree with Into to append the batch at its root.

```c
cui_bridge_status archive_selected(cui_bridge_app *app, cui_bridge_node files,
                                   cui_bridge_node archive) {
    cui_bridge_node selected[64];
    uint32_t mode, count;
    cui_bridge_status status = cui_bridge_tree_get_selection_v1(
        app, files, &mode, selected, 64, &count);
    if (status != CUI_BRIDGE_OK || count == 0)
        return status;
    return cui_bridge_tree_items_move_v1(
        app, selected, count, archive, CUI_BRIDGE_TREE_MOVE_INTO_V1);
}
```

Items move in their original Tree order. Selecting an ancestor and a
descendant moves the branch once. A repeated handle, stale handle, anchor
inside the batch, invalid authored hierarchy or capacity failure rejects
the entire operation. An anchor Item can be a sibling or a folder. After
inserts after the anchor's descendants. Into appends after its existing children.
Each Tree can contain up to 64 Items, including descendants.

Handles, row content, expansion flags and unread event records survive.
Selections are local to each Tree. A transfer removes moved members from the
source selection and leaves the destination selection unchanged. The
application can select the newly arrived Items explicitly. Any queued Reveal
for a transferred source Item is cleared. The operation allocates no memory
and generates no notifications. Use the app's action to refresh any labels
that summarize the selection.

## Drag between retained C Trees

Enable drop requests on both Trees and assign an application-defined nonzero
group ID. Use the same group ID for destinations the app wants to offer.
Mouse and pen work with either enabled mode. Touch requires drag priority
on both Trees.

```c
/* Configure between steps. */
require(cui_bridge_tree_set_drop_requests_v1(app, files, CUI_BRIDGE_TREE_DROP_MOUSE_PEN_V1));
require(cui_bridge_tree_set_drop_requests_v1(app, archive, CUI_BRIDGE_TREE_DROP_MOUSE_PEN_V1));
require(cui_bridge_tree_set_drop_group_v1(app, files, 1));
require(cui_bridge_tree_set_drop_group_v1(app, archive, 1));

/* Poll using CUI_BRIDGE_COLLECTION_TREE_TRANSFER_V2. */
if (event->payload_kind == CUI_BRIDGE_PAYLOAD_TREE_TRANSFER) {
    cui_bridge_tree_transfer_notice_v1 drop = event->payload.tree_transfer;
    /* Check destination permissions and handle stale handles. */
    status = cui_bridge_tree_items_move_v1(app, &event->node, 1,
                                           drop.anchor, drop.placement);
}
```

A drop on empty viewport space proposes appending to the destination's root.
A drop on a row proposes Before, After, or Into. The destination previews
the placement and edge-scrolls while the pointer is held. The request names
one captured row. The app may move its selection when the captured row is
selected.

The [complete file picker](../bindings/bridge/examples/tree_multi_selection.c)
accepts drags into Archive and offers a keyboard-accessible
**Move selected to Archive** action. Its headless run checks both paths.
[Request contract](BRIDGE_VALUE_NOTIFICATIONS.md#retained-tree-transfer-requests).

## Load children on demand

Use `cui_tree_rebuild_branches` to show an expandable folder before its children
are known. The optional `cui_tree_branch_state` array follows the node array in
preorder. The model borrows both arrays until the next successful rebuild. `AUTO` infers
a branch from children. `UNLOADED` and `LOADING` also expose the branch control
when the folder has zero children. Rebuilding with `cui_tree_rebuild` clears
the supplied states and infers branches again.

Expansion keeps its normal pointer, keyboard and accessibility behavior.
Use the existing `on_expansion_change` callback to record the folder key and
the latest open or closed state. Start or cancel work after the frame. Keep
request data owned by the application and discard stale completions. Publish
each successful snapshot on the UI thread between frames. An open `LOADING`
row publishes busy semantics and shows a loading label with the default
styled row. Passive custom rows can read `cui_tree_branch_state_at`.

```c
#include "cui/cui_tree.h"

/* Call on the UI thread before submitting Tree. Keep separate snapshots
 * and stable keys while a worker or host is obtaining children. */
cui_tree_error publish_docs(cui_tree_model *model, bool waiting, bool loaded) {
    static const cui_tree_node files[] = {
        {.key = 1, .label = CUI_STR("docs")},
        {.key = 2, .label = CUI_STR("README.md"), .depth = 1},
    };
    static bool expanded[2];
    static const cui_tree_branch_state unloaded[] = {CUI_TREE_BRANCH_UNLOADED};
    static const cui_tree_branch_state pending[] = {CUI_TREE_BRANCH_LOADING};
    if (loaded)
        return cui_tree_rebuild(model, files, expanded, 2);
    return cui_tree_rebuild_branches(model, files, expanded,
                                     waiting ? pending : unloaded, 1);
}
```

Use one expansion array and stable keys across snapshots when rows keep their
positions. When a rebuild changes preorder positions, prepare a new expansion
array by key and keep the previous arrays valid until the rebuild succeeds.
An expanded branch reveals newly supplied children without taking focus from
its parent. For an empty result, publish just the folder with `AUTO` to remove
its expand control. Validation failures preserve the previous model and
borrowed array references. The gallery loads its local docs fixture on a host
deadline, cancels a pending load on collapse, and caches loaded children.
For retained C, use the Item-based API below. Python, JavaScript, TypeScript,
Go and Rust still require authored children for branch controls.

## Load a retained C folder

Create a Tree and its top-level folder with `cui_bridge_node_create`. For a
folder whose children are unknown, set its branch state to
`CUI_BRIDGE_TREE_BRANCH_UNLOADED_V1`. After each step, poll the
[typed expansion changes](BRIDGE_VALUE_NOTIFICATIONS.md#tree-selection-and-expansion)
with `CUI_BRIDGE_VALUE_TREE_V1`. A matching Item expansion has
`payload.tree.reason == CUI_BRIDGE_TREE_EXPANSION_V1`. The Item handle is in
`node`, and `legacy.checked` gives the new open state. On open, set
`CUI_BRIDGE_TREE_BRANCH_LOADING_V1` and schedule work. On close, cancel or
invalidate the pending request and restore Unloaded if the data remains
unknown. The application owns request identities and applies only current
completions on the UI thread.

```c
#include "cui/cui_bridge.h"

/* Apply one current completion between steps. A NULL key is an empty result.
 * The caller must check its request identity before calling this function. */
cui_bridge_status publish_folder(cui_bridge_app *app, cui_bridge_node folder,
                                 const char *file_key, const char *label) {
    uint32_t open;
    cui_bridge_status status = cui_bridge_get_checked(app, folder, &open);
    if (status != CUI_BRIDGE_OK || !open)
        return status;
    if (file_key) {
        cui_bridge_node file;
        status = cui_bridge_tree_item_append_child_v1(app, folder, file_key, &file);
        if (status != CUI_BRIDGE_OK)
            return status;
        status = cui_bridge_set_text(app, file, label);
        if (status != CUI_BRIDGE_OK) {
            (void)cui_bridge_node_remove(app, file);
            return status;
        }
    } else {
        status = cui_bridge_set_checked(app, folder, 0);
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    return cui_bridge_tree_item_set_branch_state_v1(app, folder,
                                                    CUI_BRIDGE_TREE_BRANCH_AUTO_V1);
}
```

A logical child is still an Item owned directly by the Tree. Insertion derives
its depth from the folder and places it after that folder's existing descendants.
Retain the returned handle to style, select or remove that Item. The existing
64-Item limit and app-wide key uniqueness apply. Remove descendants before
removing a logical parent. Edits and branch-state changes are silent. An
expanded Loading Item is busy and shows loading feedback. Auto returns to
inferring branch controls from authored descendants.

## Filter file names

Pass a search field's current text to `cui_tree_set_filter` before presenting
the Tree. The model copies up to `CUI_TREE_FILTER_MAX_BYTES` (255) UTF-8 bytes
and uses case-insensitive substring matching. An empty query restores the
normal hierarchy. The filter keeps matching labels and their ancestors.
A matching folder keeps its known subtree and opens for the query.
Folders within that subtree keep their own expansion.

```c
#include "cui/cui_tree.h"

cui_tree_error draw_filtered_files(cui_context *ui, cui_id id, const cui_theme *theme,
                                    cui_tree_model *model, cui_tree_state *state,
                                    cui_id *selected, cui_str query) {
    cui_tree_error status = cui_tree_set_filter(model, query);
    if (status != CUI_TREE_OK)
        return status;
    cui_tree_options options = {.width = 320, .height = 240, .row_height = 32};
    return cui_tree(ui, id, theme, model, state, selected, options).error;
}
```

Filtering changes the visible rows while preserving source indices, keys,
selection, and stored expansion. Forced-open branches have no toggle.
Left and Right move to a visible parent or child. Read projected expansion
with `cui_tree_effectively_expanded` and toggle presence with
`cui_tree_has_toggle` when drawing custom Base rows. `cui_tree_expanded`
reads the stored value. Visibility changes emit no input events. On the next
submission, Tree reconciles the cursor and clamps the scroll position.

Search covers loaded data. Rebuilds reapply the copied query as children arrive.
Invalid UTF-8, embedded NUL or a query over 255 bytes leaves the projection
intact. The WASM file explorer includes a Filter files field.

### Filter a retained Tree from an Input

Create the Input and Tree once. After each step, pass the Input's copied
Change text from the existing notification poll to
`cui_bridge_tree_set_filter_v1(app, tree, text)`. Use an empty string to clear.
The setter copies a NUL-terminated query up to
`CUI_BRIDGE_TREE_FILTER_MAX_BYTES_V1` (255) UTF-8 bytes and applies it to the
next submitted Tree snapshot. Invalid UTF-8 and oversized queries preserve
the previous query. A filtered Item keeps its handle and selection. Its
bounds are available again when a later step presents it.

The [retained file explorer example](../bindings/bridge/examples/tree_context_actions.c)
opens the path to README.md when you type `EADME`. Clearing the input restores
the folder's stored expansion. The same program opens a file-actions dialog
for a secondary press on a file.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_tree_context_example
python scripts/test_local.py --build-dir build -- -R '^bridge_tree_context_example$'
```

See the [native launch command](BRIDGE_VALUE_NOTIFICATIONS.md#retained-tree-context-requests).
The five language builders still use the authored hierarchy.

## Select multiple rows

Give an immediate Tree a caller-owned key buffer and a `cui_tree_selection`
to let users select several rows. Initialize both once and reuse them across
frames. This example starts with file key 12 selected.

```c
#include "cui/cui_tree_events.h"

typedef struct {
    cui_tree_state tree;
    cui_id keys[32];
    cui_tree_selection selection;
} file_selection;

bool init_file_selection(file_selection *files) {
    files->tree = (cui_tree_state){0};
    return cui_tree_selection_init(&files->selection, files->keys, 32) &&
           cui_tree_selection_set(&files->selection, 12, true) == CUI_TREE_OK;
}

cui_tree_multi_result draw_file_selection(cui_context *ui, cui_id id, const cui_theme *theme,
                                          cui_tree_model *model, file_selection *files) {
    cui_tree_options options = {.width = 320, .height = 240, .row_height = 32};
    return cui_tree_present_multi(ui, id, theme, model, &files->tree, &files->selection,
                                  options, (cui_tree_presentation){0},
                                  (cui_tree_multi_handler){0});
}
```

Click or tap a row, press Space or Enter on the focused row, or invoke its
accessibility action to toggle that key. Arrows and typeahead move focus.
Expand and Collapse buttons still operate on branches. The styled Tree
draws a checkbox inside each row. The checkbox shares the row's focus and
action. Try **Select multiple** in the WASM gallery.

The set keeps selected keys through filter changes, collapse and model
replacement. It also retains temporarily absent or disabled keys. Inspect
`selection.count` and the first `count` entries in `selection.keys` in
ascending numeric order. Use `cui_tree_selection_set` to add or clear a
key programmatically. The call is silent and reports capacity exhaustion
if a new key cannot fit. Keep the buffer alive through submission and use
the setter to maintain its ordering.

For custom Base rendering, call `cui_tree_reduce_multi` then
`cui_tree_submit_multi` and compose layout for the published rows.
[Typed membership callbacks](TREE_EVENTS.md#observe-selection-membership)

### Select files in a retained C Tree

Set the selection mode and an initial list of live Item handles between
steps. An empty list starts with every row unchecked.

```c
#include "cui/cui_bridge.h"

cui_bridge_status enable_file_selection(cui_bridge_app *app, cui_bridge_node tree) {
    return cui_bridge_tree_set_selection_v1(app, tree, CUI_BRIDGE_TREE_MULTIPLE_SELECTION_V1,
                                            NULL, 0);
}
```

Call `cui_bridge_tree_get_selection_v1` after a step to copy the live
selection in authored order. For example, use the returned handles as the
inputs to an archive action. A selected Item stays selected while filtered
or collapsed. Removing an Item clears its membership. Pass an empty set
to clear the selection, or choose `CUI_BRIDGE_TREE_SINGLE_SELECTION_V1` and
supply zero or one Item to return to single selection.

The [complete file picker](../bindings/bridge/examples/tree_multi_selection.c)
shows a live count, Clear selection and Move selected to Archive. Its after-step
handler polls exact membership changes and reads the set.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON -DCUI_BUILD_NATIVE=ON
cmake --build build --target bridge_tree_selection_example
./build/bridge_tree_selection_example --native third_party/inter/Inter-Regular.otf
```

Run the same example without a visible window using
`python scripts/test_local.py --build-dir build -- -R '^bridge_tree_selection_example$'`.
Native mode uses the SDL bridge. See the
[native build prerequisites](NATIVE_APP_STARTER.md).
Python, JavaScript, TypeScript, Go and Rust builders currently expose
single selection.
[Queued membership records](BRIDGE_VALUE_NOTIFICATIONS.md#retained-tree-membership-changes)

## Callback delivery

Immediate C observers receive each applied change and row invocation during
Tree submission. Immediate C can opt into typed
[row context requests](TREE_EVENTS.md#request-row-context-actions). The retained
bridge reports net selection and expansion after
the step and can opt into recording each invocation. Python, JavaScript,
TypeScript, Go and Rust can register change and activation handlers on the Tree.
Retained C and all five bindings can read those records from the shared poll.
[Immediate C observers](TREE_EVENTS.md)
· [Python preview](BRIDGE_VALUE_NOTIFICATIONS.md#handle-tree-events-in-python)
· [JavaScript and TypeScript previews](BRIDGE_VALUE_NOTIFICATIONS.md#handle-tree-events-in-javascript-and-typescript)
· [Go and Rust previews](BRIDGE_VALUE_NOTIFICATIONS.md#handle-tree-events-in-go-and-rust)


For immediate C Tree reordering, see [Drop requests](TREE_EVENTS.md#request-a-drop-on-a-tree-row).
