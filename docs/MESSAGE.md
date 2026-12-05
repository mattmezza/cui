# Message and MessageScroller

Contracts were audited against the frozen gpui-component 0.7.1 Message and
MessageScroller sources and website documentation in the local reference checkout.
These components leave application message data, formatting and actions with the
caller.

`cui_message_options_default()` uses start alignment, width 480, avatar-row gap 8,
vertical gaps 10 and metadata gap 4. Avatar content reserves at least 32 pixels of
width and aligns to the bottom of the header/body stack. End alignment reverses
that row. Footer content is outside that row and indents 40 pixels on the avatar
side. Header/footer use muted 12-pixel text at the default theme font size and
12-pixel horizontal insets. A typed ghost Bubble anywhere in the body suppresses
both default metadata insets; explicit ON/OFF wins. Arbitrary callbacks do not
participate in typed Bubble inference. A message is passive by default; opt into
`CUI_ROLE_LISTITEM` with an application name and stable ID when appropriate.

Slots accept borrowed text or a rendering callback with available width, color,
font size and alignment. Body slots may wrap an existing typed Bubble or render
arbitrary children. Callbacks may create real interactive controls. Borrowed text,
body arrays and callback users must remain valid through `cui_end_frame`.
`cui_begin_message_group` opens a vertical container; pass gap 8 for the reference
default. Caller supplies width and closes it with `cui_end_message_group`.

Create a scroller with an explicit capacity, item count and estimated raw row
height. Allocation is bounded at creation; capacity is 1–1,000,000 items and no
operation grows it. Heights and spacing are finite and at most 1,000,000 pixels;
estimates must be positive. `memory_bytes` reports retained allocation. State
retains layout keys and heights, never message records. Destroy it explicitly.
The application updates its collection and performs matching reset/splice/append/
prepend operations between frames. Splice ranges are half-open. Invalid ranges,
capacity overflow and invalid geometry leave the model unchanged.

Initial/reset position follows the tail. Appends follow only while that mode is
active. Prepending and splicing preserve the surviving item anchor, including
remeasurement of the previous last row's missing trailing gap. Scrolling to an
item disables following even when the content fits. Scrolling to the end resumes
following. Global remeasurement restores proportional position; selective
remeasurement keeps the item anchor and cached height until its replacement is
measured. In styled immediate C, width changes keep measured heights while
visible rows reflow. The next frame uses their new heights and adjusts the
scroll position around the same row. Explicitly invalidate selective ranges when
application content changes.

Scroller defaults are 480×320, horizontal insets 12, top/bottom padding 8, row gap
32 except after the final row, and 400 pixels of overdraw on each side. Rendering
calls only this bounded visible range. Row callbacks receive the inner width and
stable internal row ID. Do not mutate collection/state until frame completion.
The owner has a focusable LOG role. Vertical dominant wheel events (vertical on
ties), arrows, PageUp/PageDown, Home/End and the optional scrollbar update position.
At scroll edges the normal core parent chain applies. Hiding the scrollbar does
not disable these interactions.

The jump button is enabled by default, named “Jump to latest”, and retains its
built-in action when custom content/size is supplied. It fades with 200ms cubic
ease-out by default, disables during exit, and exposes `next_wake_seconds` for
host scheduling. Reduced motion and zero jump duration settle immediately. An
optional 48-pixel bottom fade has its own 200ms transition. The renderer samples
that fade with 32 bounded strips. Overlays need one initial bounds-tracking frame.

The base composition/model and drawing-free scroller do not link theme
implementation. The base UI needs core, virtual-list base, scroll base and math.
Styled code additionally needs theme, content/Bubble and styled scrollbar code.
Core must include LISTITEM/LOG roles, dominant-axis scroll routing, retained bounds
and opt-in semantic container focus.

Compose Image, TextView and Attachment through a slot callback in immediate C.
Avatar background uses the available surface token, and the body uses Bubble
spacing. Rounded image clipping and jump tooltips remain open.

## Share typography across a conversation

Set typography on the containing box or message group. Recompute the
message's width from the pane width each frame, for example in a
[responsive pane callback](RESPONSIVE_LAYOUT.md#compose-fixed-and-flexible-panes).
With a concrete width, the body wraps and the footer moves in the same frame.

<!-- message-typography-example-begin -->
```c
#include "cui/cui_message.h"

void draw_conversation_message(cui_context *ui, cui_id group, cui_id message,
                               const cui_theme *theme, float width,
                               uint32_t reading_family) {
    cui_begin_message_group(ui, group, width, 12);
    (void)cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
        .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_FONT_SIZE |
                  CUI_TEXT_DEFAULT_LINE_HEIGHT,
        .style = {.family = reading_family}, .font_size = 18, .line_height = 26
    });
    const cui_message_body body = {
        .slot = {.text = cui_string("Can you review the release notes?")},
        .typed_bubble = true, .bubble = CUI_BUBBLE_SECONDARY
    };
    cui_message_options options = cui_message_options_default();
    options.width = width;
    options.max_bubble_width = 280;
    options.header.text = cui_string("Alex Morgan");
    options.body = &body;
    options.body_count = 1;
    options.footer.text = cui_string("Delivered");
    (void)cui_message(ui, message, theme, options);
    cui_end_message_group(ui);
}
```
<!-- message-typography-example-end -->

Built-in text uses the inherited face and line height for measurement and
paint. Header and footer text keep their smaller scale and muted ink. Filled
bubbles keep their contrasting ink. Slot callbacks receive the resolved width,
font size and color and continue to own their rendering. Read
`cui_get_text_defaults_v2` inside a callback for the inherited face and line
height. In retained C, set defaults on an ancestor Row or Column with
`cui_bridge_set_text_defaults_v2`. The **Larger type** gallery option
demonstrates the scope with incoming and outgoing messages.
[Typography guide](TYPOGRAPHY.md#share-typography-with-a-box)

### Fit a conversation beside a reading pane

In retained C, put a TextView and a MessageScroller in the same definite Row.
Set the visual width of each to `-1` to share the available width after gaps
and padding. You can also set the visual width of a standalone Message to
`-1`. Adding either to a definite Column fills the inner width.

```c
check(cui_bridge_set_visual_size(app, reading_pane, -1, -1));
check(cui_bridge_set_visual_size(app, history, -1, -1));
```

A fixed-width sibling reserves its declared width. Width zero selects the
usual defaults of 300 logical pixels for a standalone Message and 320 for
MessageScroller. These defaults also apply when the parent width is unresolved.
Message height follows its content. Set MessageScroller height to `-1` to
fill the Row's inner height or share the space left by fixed siblings in a
definite Column. A positive height fixes the viewport. Zero or unresolved
height uses 200 logical pixels. Every Message inside a scroller uses the
current inner row width.

Built-in message text wraps at the current width before drawing. The scroller
uses the newly laid-out heights of mounted rows to place messages and size its
scrollbar in the same frame. This applies at fixed and filling heights and
includes row height changes from scoped typography and custom slots. When
following, the scroller keeps the latest message at the bottom. When reading
history, it preserves the current row and the distance scrolled into it, clamped
to the new row height and scroll range. Rows outside the mounted window keep
their cached heights or initial estimates until mounted. Custom slot children
choose their width policy inside the row and are submitted once per frame.

A narrow scroller reduces its side insets to leave room for rows. A zero
allocation on either axis omits the pane and ends an active scrollbar drag
while preserving history and the following policy.

For a conversation with a reply composer, mount the MessageScroller first
with visual size `-1, -1` in an ordinary definite Column, followed by an
[auto-growing Textarea](TEXTAREA.md#reflow-a-retained-textarea) and any
fixed-height actions. When typing changes the editor's height, the history,
scrollbar and Jump to latest button use the new viewport on that frame. The
scroller keeps the latest message in view when following. When reading
history, it keeps the reading position within the new scroll limits. A
collapsed viewport preserves that policy when the editor shrinks again.
If scroll capture is enabled, a changed offset reports the resolved value
after events from the scroller's children and before the later Textarea change
in the bridge queue.

The runnable [C conversation](#compose-a-conversation-in-retained-c) fills
its root Column below a fixed toolbar. The foreign-language builder guides
cover their existing text-based conversation APIs.

## Style the built-in jump button

Supply a `cui_message_scroller_jump_style` to keep the existing jump action and
customize its appearance. The accessible name and visible label are independent.
Supply an embedded icon key alongside a label, or leave both empty for the
default down arrow. An immediate custom content callback owns its content,
including its colors.

```c
cui_message_scroller_options options = cui_message_scroller_options_default();
options.now_seconds = now_seconds;
options.jump_width = 136;
options.jump_height = 34;
options.jump_label = cui_string("Jump to latest message");
options.jump_content.text = cui_string("Latest");

const cui_message_scroller_jump_style jump = {
    .surface = {.focus_mode = CUI_BUTTON_FOCUS_OUTER_RING},
    .icon = cui_string("arrow-down"),
};
cui_message_scroller_result result = cui_message_scroller_with_jump_style(
    ui, history_id, &theme, history, draw_message_row, user, options, &jump);
```

Use the [Button surface conventions](BUTTON_STYLES.md#set-backgrounds-for-button-states)
for per-state paint, shadows, focus and Draw V2 solid or gradient fills. The
whole button fades together. Pointer, keyboard and accessibility activation
use the existing jump behavior. Pass `result.next_wake_seconds` to the host
scheduler. The event variant preserves the same offset-then-following order.
[Observer guide](MESSAGE_EVENTS.md)

In retained C, configure the scroller between steps on the owner thread.

```c
const cui_bridge_message_jump_v1 jump = {
    .width = 136, .height = 34,
    .text = "Latest", .label = "Jump to latest message", .icon_key = "arrow-down",
    .focus_mode = CUI_BRIDGE_BUTTON_FOCUS_OUTER_RING_V1,
};
check(cui_bridge_message_scroller_configure_jump_v1(app, scroller, sizeof jump, &jump));
```

Use `cui_bridge_message_scroller_set_jump_paint_v1` for ordinary Button paint
phases, and `cui_bridge_message_scroller_set_jump_background_v1` for brushes in
[Draw V2 frames with backgrounds enabled](BRIDGE_DRAW_V2.md). Use
`cui_bridge_set_control_cursor_v1` on the scroller to set the jump cursor.
The bridge copies each setting. Clear each separately to restore its default,
or use `CUI_BRIDGE_MESSAGE_JUMP_HIDDEN_V1` to suppress the action for one scroller.
The jump continues to use the scroller's offset and following notification.
The C conversation example uses the copied configuration. Language builders
currently expose their existing text-based scroller. [Example source](../bindings/bridge/examples/message_conversation.c)

## Compose a conversation in retained C

Create a `CUI_BRIDGE_MESSAGE` on its own or directly under a
`CUI_BRIDGE_MESSAGE_SCROLLER`. `cui_bridge_message_slot_create_v1` returns an
ordinary Column owned by the Message. Mount one Column per role and build its
children with `cui_bridge_node_create`. The Avatar and Footer are optional.
An empty or removed Header falls back to `cui_bridge_set_detail_text`. An empty
or removed Body falls back to `cui_bridge_set_text`.

```c
cui_bridge_node footer, approve;
check(cui_bridge_message_slot_create_v1(
    app, message, CUI_BRIDGE_MESSAGE_FOOTER_V1, "actions", &footer));
check(cui_bridge_node_create(app, footer, CUI_BRIDGE_BUTTON, "approve", &approve));
check(cui_bridge_set_text(app, approve, "Approve"));
```

Poll for `CUI_BRIDGE_EVENT_CLICK` using `approve`'s slot and generation, just as
for any retained Button. The Message is passive. Disabling the Message disables
interaction within its slots and preserves the scroller's navigation. For a
passive ListItem semantic node, opt into `CUI_BRIDGE_MESSAGE_LIST_ITEM_V1` and
set the Message text to a short accessible summary. With empty text, the key is
the semantic name.

`cui_bridge_message_set_style_v1` copies the alignment, Bubble variant or plain
body, optional logical-pixel body width cap and avatar reserve, and metadata
inset choices. Pass size `0` and `NULL` to restore defaults. A standalone Message
uses `cui_bridge_set_visual_size` for its total width. A scroller supplies its
inner row width to every Message.

The scroller accepts legacy text Item rows and rich Message rows in the same
64-row tree. It retains its existing scroll Change event and follows the end on
append while the reader is at the end. Python, JavaScript, TypeScript, Go and
Rust expose their text-based Message and MessageScroller APIs.

The [conversation example](../bindings/bridge/examples/message_conversation.c)
combines history loading, an incoming message with an avatar and attachment,
and a draft reply that becomes the newest message when approved. The reply
keeps its original handle through the move. The toolbar uses the typed
following policy to indicate whether new messages stay in view. From your
checkout, run the deterministic headless example with these commands.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_message_conversation_example
./build/bridge_message_conversation_example
```

For a native window, configure with `-DCUI_REQUIRE_NATIVE=ON` and run
`./build/bridge_message_conversation_example --native /path/to/font.ttf`.
[Native prerequisites](NATIVE_APP_STARTER.md#prerequisites)

## Preserve the reader's position when editing history

Enable anchor edits before the first submission of a retained scroller. Use
`cui_bridge_message_scroller_insert_row_v1` to insert before a live direct row.
Ordinary node creation appends and ordinary removal erases a row with its
descendants. To replace a range in one operation, use
`cui_bridge_message_scroller_splice_rows_v1`. Pass the same row for both
boundaries to insert a page before it. To reorder a row, use
`cui_bridge_message_scroller_move_row_v1` with another direct row as the
destination, or pass `(cui_bridge_node){0}` to move it to the end.

```c
check(cui_bridge_message_scroller_enable_anchor_edits_v1(app, history));
/* first and unread are direct children of history. */
check(cui_bridge_message_scroller_scroll_to_v1(app, history, unread));
/* In a later Load earlier action, with history and first still alive. */
const cui_bridge_message_scroller_row_v1 page[] = {
    {.kind = CUI_BRIDGE_ITEM, .key_utf8 = "history-42",
     .text_utf8 = "The release checklist is ready."},
    {.kind = CUI_BRIDGE_MESSAGE, .key_utf8 = "history-43",
     .text_utf8 = "The initial notes are in the shared folder."},
};
cui_bridge_node older[2];
check(cui_bridge_message_scroller_splice_rows_v1(
    app, history, first, first, sizeof page[0], page, 2, older));
/* In a later Approve action, publish the existing draft at the live end. */
check(cui_bridge_set_text(app, draft_reply, "The release notes are approved."));
check(cui_bridge_message_scroller_move_row_v1(
    app, history, draft_reply, (cui_bridge_node){0}));
```

The splice includes the first boundary and excludes the second. An all-zero
boundary names the end. To trim a range, pass `0` rows and `NULL` for both
arrays. The bridge copies keys and optional text and detail, then returns the
new row handles in the input order. You can attach Message slots to them after
the splice. Removed handles become stale. Keys from removed subtrees can be
reused. Invalid input, capacity errors and allocation failure leave the
current tree, viewport and output handles intact. Polling continues to
discard queued events from stale origins in removed subtrees.

While reading history, the first visible row keeps its intra-row offset within
the scroll limits. If you remove that row, use the row at the anchor's old
index in the new order and keep the offset where it fits. If that index now
lies past the end, use the final row. Rows begin with estimated heights and
refine them when measured. To return to the live end, call
`cui_bridge_message_scroller_scroll_to_v1` with `(cui_bridge_node){0}`. Navigation
can set an initial position before the first frame. Calls run between steps and
the ordinary queued Change reports the final scroll offset after submission.

A move keeps the row and descendant handles, the measured height, and any
queued child events. Moving before itself or the current successor succeeds
without changes. The viewport follows the same anchor even when that row
moves. A child that leaves the visible region follows the usual clipping and
focus rules. Moves do not dispatch events. A resulting offset change is reported
on the next submission. Without opt-in, row count decreases reset the view to
follow the tail as before.

For immediate C, call `cui_message_scroller_move_before(state, row, before)`
between frames, then put the application records in the same order. Both
indices refer to the order before the move, and `before == count` appends.
Immediate C also supports range splicing and explicit remeasurement.
Language builders expose text rows and scalar scrolling.

To show when the reader has stopped following the live end, opt into the
retained offset and following-policy notice. [MessageScroller events](MESSAGE_EVENTS.md#observe-offset-and-following-policy-from-retained-c)

## Pan a conversation nested in a scrollable pane

A vertical touch pan cancels the pending tap on a message action. A completed
tap still activates that action. In a nested pane, any wheel tick or touch
delta that moves MessageScroller belongs to the conversation. Once it reaches
an edge, a subsequent delta in the same direction can scroll an eligible
parent, including when both deltas arrive in one frame. Retained Scrollable
processes that handoff automatically. In immediate C, close the parent with
`cui_scrollable_end_ex` to process deferred scrolls after submitting its children.
[Scroll routing](SCROLL.md)

## Reveal a mounted message with assistive technology

The styled immediate C and retained C MessageScroller accept the Core
ScrollTo action for a mounted semantic message or a control inside one.
In immediate C, give the message a role and name. In retained C, apply
`CUI_BRIDGE_MESSAGE_LIST_ITEM_V1` with `cui_bridge_message_set_style_v1`
to give the row its own accessible name. Ordinary accessible controls in
a message slot are also targets.

The optional Linux accessibility provider exposes AT-SPI Component ScrollTo.
A custom C host can check `cui_accessibility_action_supported` and queue
`cui_queue_accessibility_scroll_into_view_v1` with nearest or edge placement.
The request works with hidden scrollbars. Revealing history leaves focus in
place and follows the normal scrolling policy. Moving away from the bottom
pauses follow-latest and reports the change through the existing observer.
Rows entering overscan may refine estimated heights over subsequent frames
while the list preserves the reader's anchor.

Rows outside the mounted window require application navigation, such as
`cui_message_scroller_to_item` in immediate C or the [retained history API](#preserve-the-readers-position-when-editing-history).
The Base reducer has no layout viewport. [Core action contract](ACCESSIBILITY_ACTIONS.md#scroll-into-view)
