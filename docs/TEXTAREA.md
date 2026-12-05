# Textarea

`cui_textarea` is a bounded multiline editor with measured soft wrapping, pointer selection, vertical keyboard navigation, selection highlights, caret painting and a scrolling viewport. It uses a caller-owned multiline `cui_edit` for text, selection and undo history. It is independent of the single-line Input renderer.

```c
char text[4096] = "First line\nSecond line";
cui_edit *edit = cui_edit_create((cui_edit_config){
    .buffer = text, .capacity = sizeof(text), .multiline = true,
    .history_bytes = 8192, .max_history_steps = 64
});
cui_textarea_line rows[256];
cui_textarea_state state;
cui_textarea_state_init(&state, rows, 256);
/* Each frame, inside an open layout box: */
cui_textarea_result result = cui_textarea(ui, id, &theme,
    cui_string("Description"), edit, &state,
    (cui_textarea_options){.width = 320, .rows = 4,
        .placeholder = cui_string("Write a description"), .clipboard = platform});
```

Keep the editor, row workspace and state alive across frames. Each widget needs its own state. Text buffers must remain valid and unchanged until the draw list has been rendered. Destroy the editor when finished. The edit model capacity bounds document bytes, and the caller supplies the measured-row workspace. The default IME session allocates bounded preedit storage when needed. Invalid inputs return `CUI_TEXTAREA_INVALID`; insufficient measured-row capacity returns `CUI_TEXTAREA_CAPACITY` and suppresses partial painting. An edit may succeed before exhausting visual-row capacity; expand the workspace rather than treating this error as a text rollback. Text-buffer capacity errors are reported separately through `edit_error`.

The zero-initialized options use the source Medium metrics: font 14, line height 20, horizontal padding 10, vertical padding 8, one row, appearance and border enabled. Preset metrics scale by `theme.font_size / 16`. XS/S/M/L fonts are 12/14/14/16; horizontal padding is 4/8/10/12 and vertical padding 0/2/8/10. Custom size uses font `custom_size * .875` and horizontal/vertical padding 8/2 at the same density. Width zero selects the CUI fallback 280; a negative width grows. Positive height overrides row height. Auto-grow defaults to one through ten rows and can be bounded explicitly. It is an optional CUI policy, not the upstream initial mode.

Soft wrapping preserves every byte and prefers whitespace boundaries. LF, CRLF and CR split hard lines; a final newline creates an empty final row. Plain Left/Right follow grapheme boundaries and can switch between the two visual positions at a soft wrap without changing the byte offset. Ctrl+Left/Right or Alt+Left/Right jump across Unicode word boundaries, including across soft wraps. Up/Down and Page Up/Down preserve a measured horizontal target. Home/End operate on the visual row, and Ctrl+Home/End go to the document edges. Movement reveals the caret. At the edge of a full-width wrapped row, the painted caret and host IME anchor both stay inside the viewport. Pointer dragging and Shift navigation extend selection. Clipboard copy/cut/paste use the supplied synchronous platform callbacks; read-only fields retain navigation, selection and copy. Disabled fields reject interaction. External `cui_edit` mutations are detected through revision and selection changes, without reporting them as edits performed by the widget.

Mouse selection starts on press. A finger tap places the caret on release.
A finger pan moves the viewport and preserves the edit model's cursor and
selection. An active IME preedit still ends on pointer-down.

Enter inserts a newline and reports `pressed_enter`, `enter_secondary` and `enter_shift`. With `submit_on_enter`, ordinary or secondary Enter reports submission without insertion; Shift-Enter still inserts. These fields describe the last handled Enter in a frame. Read-only and disabled fields do not report submission.

Editable Textarea consumes Tab and Shift-Tab for indentation by default, including repeated key events. `tab_size` defaults to two spaces; `hard_tabs` inserts one tab byte instead. A collapsed Tab inserts at the cursor. A selection indents every touched hard line, including a line where the selection ends at its start. Shift-Tab removes only an exact matching prefix at each line start. An unchanged outdent creates no history step. Each successful operation is one undo step that restores the original selection; redo restores the mapped endpoints. Capacity failure leaves text, history and selection unchanged. Set `no_indent` to use normal Tab focus traversal. Read-only and disabled fields also retain normal focus traversal.

The semantic node carries a Textbox role, multiline, read-only, required, invalid, disabled and selection/scroll details. `name` labels the semantic node; it is not a visible label. A custom role and removal from Tab stops are available. The theme's input background/border, text, muted, selection and independent caret tokens are consumed. The shared [insertion caret policy](INPUT.md#insertion-caret) applies while the field is focused and editable. A focused read-only field keeps its selection highlight and hides the insertion caret.

## Share a writing style with the containing box

Place the Textarea in a box with [typography defaults](TYPOGRAPHY.md#share-typography-with-a-box).
This notes pane shares a registered font family, a size, a line height and a
foreground with its heading. The field still wraps and grows to fit the pane.

```c
cui_begin_box(ui, notes_pane,
              (cui_box){.width = 340, .fixed_width = true, .gap = 8});
bool scoped = cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
    .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_FONT_SIZE |
              CUI_TEXT_DEFAULT_LINE_HEIGHT | CUI_TEXT_DEFAULT_COLOR,
    .style = {.family = body_family},
    .font_size = 18,
    .line_height = 26,
    .color = theme.text
});
if (scoped) {
    cui_label(ui, &theme, cui_string("Notes"));
    cui_textarea(ui, id, &theme, cui_string("Project notes"), edit, &state,
                 (cui_textarea_options){.width = -1, .auto_grow = true,
                                        .max_rows = 8});
}
cui_end_box(ui);
```

The default Medium field takes a positive scoped font size and scales the
preset line-height ratio. Other named sizes, custom sizes and explicit
`design_size` values keep their font size and padding. A scoped line height
applies to any preset. Set it to zero to ask the font provider for its natural
height. If the provider has no font metrics, CUI measures a sample line. All
sizes keep their own padding. A nondefault field in `text_style` overrides
the inherited field. Use a nested scope to reset one field to its default.
The foreground applies to enabled text. Placeholder and disabled text use
the theme's muted color. Selection and the caret keep their theme colors.

The immediate Styled variants use the same effective typography for
wrapping, hit testing, scrolling, drawing and the IME anchor. Base uses the
caller-supplied metrics, and `cui_textarea_measure` still measures only the
preset. Retained C Rows and Columns can supply the same typography through
`cui_bridge_set_text_defaults_v2`. The language builders expose size and
foreground. [Retained typography](TYPOGRAPHY.md#select-faces-and-formatting-in-retained-c)

## Configure a retained Textarea in C

Call these setters on the app owner thread between steps. This example adds
a note field to an existing retained column and lets it grow from three
to eight rows.

```c
cui_bridge_node note = {0};
cui_bridge_status status = cui_bridge_node_create(
    app, column, CUI_BRIDGE_TEXTAREA, "note", &note);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_detail_text(app, note, "Write a note");
if (status == CUI_BRIDGE_OK) {
    cui_bridge_textarea_layout_v1 layout = {
        .struct_size = sizeof layout,
        .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
        .width = -1,
        .min_rows = 3,
        .max_rows = 8,
        .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1 | CUI_BRIDGE_TEXTAREA_NO_INDENT_V1
    };
    status = cui_bridge_textarea_configure_layout_v1(app, note, &layout);
}
```

Width `-1` fills the available space. Zero width uses 280 logical pixels.
Set a positive height for a fixed viewport, or use zero height to size by
rows. With auto-grow off, zero rows uses the retained three-row default.
With auto-grow on, omitted bounds use one and ten rows, and an omitted
maximum expands to accommodate a larger minimum. Explicit dimensions may
be at most 4096 logical pixels, and row counts may be at most 512. Add
`CUI_BRIDGE_TEXTAREA_NO_WRAP_V1` for horizontal scrolling or
`CUI_BRIDGE_TEXTAREA_READONLY_V1` for selectable, non-editable text.
The example's `NO_INDENT` flag lets Tab move focus.

The bridge copies the descriptor and placeholder. Pass `NULL` to restore the
default layout, or pass an empty placeholder to clear it. Layout changes keep
the current document, selection and undo history, and queue no event. Use
`cui_bridge_poll_event_ex` to read copied `CHANGE` events from actual edits.
Applications loading an older shared provider can check for
`cui_bridge_textarea_configure_layout_v1` before using the options.

In a retained DataTable, mount the field at a stable row key. The editor
fits that row and reports the same text changes.
[Keyed note example](BRIDGE_COMPONENTS.md#edit-a-multiline-note-in-a-keyed-datatable-cell)

## Configure a retained Textarea in Python or JavaScript

Use `textarea_layout` to size a notes field and `detail` to supply its
placeholder. Each layout call replaces the previous options. Call
`textarea_layout()` to restore the default width and three-row layout, and
`detail("")` to clear the placeholder. `on_change` delivers committed edit
snapshots through the same dispatch path as before.

These apps grow the Notes field from three to eight rows and let Tab move
focus to Topic. Set `CUI_FONT` to the path of a local TTF or OTF font to open
an SDL window, or leave it unset for a headless smoke run. See the
[binding setup guide](BINDING_BUILDERS.md) for installing the bridge and
language bindings.

```python
import os
from cui_bridge import App, column, input, label, textarea

font = os.environ.get("CUI_FONT")
with App(backend="sdl" if font else "none", font_path=font,
         width=640, height=420, title="Notes") as app:
    status = label("Start writing")
    notes = textarea("notes").on_change(
        lambda event: status.label(f"{len(event.text)} characters")
    )
    if app.supports_textarea_layout():
        notes.detail("Write a note").textarea_layout(
            width=-1, min_rows=3, max_rows=8, auto_grow=True, no_indent=True
        )
    app.mount(column().gap(12).children(label("Notes"), notes, input("topic"), status))
    if font:
        app.run()
    else:
        app.step()
```

```javascript
const { App, column, input, label, textarea } = require('@cui/native');

const font = process.env.CUI_FONT;
const app = new App({
  backend: font ? 'sdl' : 'headless', fontPath: font, width: 640, height: 420,
  title: 'Notes',
});
try {
  const status = label('Start writing');
  const notes = textarea('notes').on_change(event =>
    status.label(`${Array.from(event.text).length} characters`));
  if (app.supports_textarea_layout()) {
    notes.detail('Write a note').textarea_layout({
      width: -1, min_rows: 3, max_rows: 8, auto_grow: true, no_indent: true,
    });
  }
  app.mount(column().gap(12).children(label('Notes'), notes, input('topic'), status));
  if (font) app.run();
  else app.step();
} finally {
  app.dispose();
}
```

TypeScript exposes `TextareaLayout` for the same options object. Passing
`null` to `textarea_layout` also resets the JavaScript and TypeScript builder.

## Configure a retained Textarea in Go or Rust

The Go and Rust Notes examples use the same layout and keep the default
Textarea available when the loaded provider predates layout support.
Run the [Go example](../bindings/go/examples/textarea_notes/main.go) from
`bindings/go` with `go run ./examples/textarea_notes`. To open the native
window, pass `-tags cui_native` to `go run` and set `CUI_FONT` to the path
of a TTF or OTF font. See [Go setup](GO_BUILDERS.md).

```go
notes := cui.Textarea("notes")
if supported, err := app.SupportsTextareaLayout(); err != nil {
    return err
} else if supported {
    notes.Detail("Write a note").TextareaLayout(&cui.TextareaLayout{
        Width: -1, MinRows: 3, MaxRows: 8, AutoGrow: true, NoIndent: true,
    })
}
```

Go copies the layout when the method returns. After mounting, use
`notes.SetTextareaLayout(options)` to check errors directly. Pass `nil` to
restore the default layout. Use `Detail("")` to clear the placeholder.

Run the [Rust example](../bindings/rust/examples/textarea_notes.rs) from
`bindings/rust` with `cargo run --offline --locked --example textarea_notes`.
Use `--features native` and set `CUI_FONT` to open the native window.
See [Rust setup](RUST_BUILDERS.md).

```rust
let supported = app.supports_textarea_layout();
let mut notes = app.build_child(column, Kind::Textarea, "notes")?;
if supported {
    notes = notes.detail_text("Write a note")?.textarea_layout(Some(TextareaLayout {
        width: -1.,
        min_rows: 3,
        max_rows: 8,
        auto_grow: true,
        no_indent: true,
        ..Default::default()
    }))?;
}
let notes = notes.finish();
```

After building, use `app.textarea_layout(notes, options)` to replace options.
Pass `None` to restore the default layout or call
`app.detail_text(notes, "")` to clear the placeholder.

## Resize with the container

Pass the current positive logical width when your layout already knows the
available space. The text, selection and caret use that width in the current
frame. Returning to zero selects the default width and rewraps immediately.
When reflow starts with a visible focused caret, it keeps that caret in view
at the new width. Scrolling can still move the viewport away from the caret.
Use `.width = -1` to fill a column with horizontal clipping off. Textarea
uses the column's current inner width after padding when that width is fixed
or resolves through percentage widths back to a fixed width or the viewport.
For example, a two-pane row with no column gap can use `.width_percent = true`
and widths of `.75f` and `.25f`. Use padding inside the panes for spacing.
The width can also resolve through a [grow column whose cap fits or a clipped
ancestor](RESPONSIVE_LAYOUT.md). Visual rows, auto-grow height, selection,
caret and IME position update in the same frame as the width.
For a row with a sidebar and a gap, declare
[fixed and flexible columns](RESPONSIVE_LAYOUT.md#fixed-and-flexible-columns)
and pass the Textarea pane's planned width when other children also need the
width during submission. Alternatively, let the row allocate it during layout.

When a primary click or drag arrives during a width or typography change,
Textarea resolves the input against the last painted rows. Typing after
a click in the same batch inserts at the clicked position. Selection, caret
and the IME anchor then use the new layout. Reusing the painted rows requires
the same document, wrap mode and font-provider revision.

When the width depends on sibling allocation or intrinsic sizing, the viewport
fits the parent in the current frame, including in no-wrap mode. A percentage
in a row with a nonzero gap also depends on the final sibling count. Visual rows
use the last completed width or estimate it from the 280-pixel default on the
first submission. A changed viewport requests another frame through
`cui_needs_redraw`. That frame uses the tracked width. Hosts that render on
demand should honor the redraw request during resize.
[Responsive layout guide](RESPONSIVE_LAYOUT.md)

### Wrap at the width allocated by a sibling

Use `cui_textarea_reflow_v1` from `cui/cui_multiline_events.h` to opt into
same-frame layout inside a growing pane. The fixed-width Details pane
below is submitted after Textarea. Layout allocates the widths, then
Textarea resolves its rows and height before layout positions later content.
The WASM gallery uses this path for **With details panel** when the panes sit
side by side, including with wrapping disabled.

```c
const cui_scrollbar_style overlay = {.visibility = CUI_SCROLLBAR_AUTO_HIDE};
cui_begin_box(ui, row_id, (cui_box){
    .width = row_width, .fixed_width = true, .row = true, .gap = 12
});
cui_multiline_event_result result = cui_textarea_reflow_v1(
    ui, notes_id, &theme, cui_string("Notes"), edit, &notes,
    (cui_textarea_options){
        .width = -1, .auto_grow = true, .min_rows = 2, .max_rows = 8,
        .scrollbar_style = &overlay
    },
    (cui_component_text_handler){0});
cui_begin_box(ui, details_id, (cui_box){.width = 144, .fixed_width = true});
cui_label(ui, &theme, cui_string("Details"));
cui_end_box(ui);
cui_end_box(ui);
```

Keep the Textarea state and row array exclusively available through
`cui_end_frame`. Read the resolved row count, viewport and scroll offset after
frame completion. The facade copies the display text, effective fold projection,
token ranges and paint options for layout. The edit buffer, attached annotations,
theme and handler keep their ordinary submission lifetimes. The optional change handler still runs synchronously within the
call. `result.control` describes synchronous interaction. Check
`cui_last_error` after frame completion for deferred layout and paint errors.
Provide enough row workspace for the narrowest expected width, and enough
frame bytes and draw commands to hold the copied display and visible paint.
Textarea spends the shared command budget on the rows it actually paints,
including selection, preedit and caret. A tall field clipped by its parent
uses commands for the visible portion. If visible paint exceeds the available
commands, frame completion reports `CUI_ERROR_CAPACITY`.

If resolved wrapping exhausts the row array, the frame fails with
`CUI_ERROR_LAYOUT` and the state reports `CUI_TEXTAREA_CAPACITY`. Clear the
frame error before retrying with more row space or a wider field.

This path supports folded lines, inline tokens, preedit, one-line placeholders,
fixed height and auto-grow. The viewport height follows `height`, `rows` or the auto-grow limits
as usual. Visible and auto-hide overlays place their tracks, thumbs and
accessible scroll ranges at the new size in the same frame. When both axes
overflow, the tracks leave the shared corner clear. A drag or keyboard scroll
uses the displayed track and range, then clamps the result to the new range.
Each overlay disappears when its axis fits. Hidden overlays still allow
scrolling. Active preedit keeps the usual unfolded preview.

With `.no_wrap = true`, resizing reuses measured plain rows while the font and
other text metrics stay the same. Folded lines and spans use the ordinary
synchronous layout, then the final width updates the viewport. The field copies the viewport's rows and complete
paragraphs needed to shape them. It recalculates scroll limits for the
new width. Changing the wrapping mode keeps a visible focused caret in view.
When a single edit arrives with the resize, rows before the edited
paragraph can also keep their measurements. See the
[large-document regression](PERFORMANCE.md#textarea-width-resize).

### Keep folds and tokens during reflow

Attach folds and tokens to an immediate C field before submitting it with
`cui_textarea_reflow_v1`. For an edit initialized with
`"Notify @Design team\nEarlier note\nMore history\nNext step"`, the
following helper folds the two history rows and keeps the team mention
together even in a narrow pane. Pass app-owned fold storage and keep it alive
while attached.

```c
#include "cui/cui_multiline_events.h"

bool annotate_notes(cui_edit *edit, cui_textarea_state *notes,
                    cui_textarea_fold *history) {
    static const cui_edit_token_span team = {
        .start = 7,
        .end = 19,
        .token = {.id = {"team", 4}, .text = {"@Design team", 12},
                  .label = {"Design team", 11}},
    };
    *history = (cui_textarea_fold){.start_line = 0, .end_line = 3, .collapsed = true};
    return cui_textarea_set_folds(notes, edit, history, 1) &&
           cui_edit_set_tokens(edit, &team, 1) == CUI_EDIT_OK;
}
```

A text revision detaches the annotations. Reattach updated ranges if the
application maintains them after edits. A viewport resize preserves the
annotations and never splits a token at a soft wrap. The frame byte budget
includes the copied projection. Retained and foreign builders currently
expose ordinary growing Textarea layout without annotation authoring.

### Reflow a retained Textarea

In retained C, set a Textarea's width to `-1` to share a definite Row
with other growing children. Fixed-width Inputs and InputGroups reserve their
width before the Textarea wraps. The bridge owns the row workspace and uses
same-frame reflow automatically under the conditions above. Apply the layout
to an existing Textarea node between steps. Replacing the layout or passing
NULL requests redraw. [Editing row example](RESPONSIVE_LAYOUT.md#reflow-an-editing-row)

For a flexible editing pane beside navigation, put the Textarea in an
[explicitly allocated retained pane](RESPONSIVE_LAYOUT.md#stack-retained-panes-when-they-no-longer-fit).
The same field rewraps when the pane moves between the horizontal and
stacked layouts.

In a retained Column with a definite size, a Textarea before the first
height-filling child handles input and wraps before the Column splits the
remaining height. For example, a TextView can fill with visual height `-1`.
To group the editor with a caption or
other measurable controls, use ordinary nested Rows or Columns with a definite
width and height `0`. A Row beside a fixed-width Input uses the taller of the
Input and the resized Textarea. A Column adds the current heights of its
children. In a [stacking pane group](RESPONSIVE_LAYOUT.md#reflow-an-editing-row),
the parent reserves the tallest pane side by side and both heights plus the
gap when stacked. A trailing Textarea can size to its committed rows at the
current width during resize, including inside those groups. When input
changes that height, a single filling Scrollable, TextView,
VirtualList, DataTable, Tree, MessageScroller, Sidebar, Settings,
Resizable or ordinary Row in a definite Column can resize in the same frame.
A filling Row can pass the final height to several supported panes when
their widths resolve before submission, such as a default-width DataTable
beside a growing TextView.
[Side-by-side panes](RESPONSIVE_LAYOUT.md#fit-side-by-side-panes-above-a-growing-editor)
A definite Column can also share the height across its
supported filling panes, such as a TextView and VirtualList.
[Vertically stacked panes](RESPONSIVE_LAYOUT.md#fit-stacked-panes-above-a-growing-editor)
A filling responsive pane group shares the available height when its panes
stack. The breakpoint and the edit can both take effect in one frame.
[Responsive workspace](RESPONSIVE_LAYOUT.md#stack-a-filling-workspace-above-a-growing-editor)
Other layouts can take a follow-up frame. Use an explicit
`layout.height` for a constant reservation.
[Scrollable setup](SCROLL.md#resize-a-reading-pane-when-an-editor-grows) · [TextView setup](TEXT_VIEW.md#keep-a-document-aligned-with-a-growing-reply) · [VirtualList setup](VIRTUAL_LIST.md#fit-the-viewport-to-a-retained-pane) · [DataTable setup](TABLE.md#fit-a-retained-datatable-to-a-responsive-pane) · [Tree setup](TREE.md#fit-the-file-tree-to-its-pane) · [Conversation setup](MESSAGE.md#fit-a-conversation-beside-a-reading-pane) · [Sidebar setup](SIDEBAR.md#fit-a-rail-above-a-growing-editor) · [Settings setup](SETTINGS.md#keep-preferences-aligned-with-a-growing-notes-field) · [Resizable setup](RESIZABLE.md#resize-a-split-above-a-growing-editor)

```c
const cui_bridge_textarea_layout_v1 notes_layout = {
    .struct_size = sizeof notes_layout,
    .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
    .width = -1,
    .min_rows = 2,
    .max_rows = 8,
    .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
};
cui_bridge_status status = cui_bridge_textarea_configure_layout_v1(app, notes, &notes_layout);
```

Include `CUI_BRIDGE_TEXTAREA_NO_WRAP_V1` in `flags` for horizontal scrolling.
Query the final bounds after a successful step. A click during resize uses
the previously painted rows. An edit is applied once and reports the
ordinary queued Textarea Change. Layout-only changes preserve the draft and
selection without posting a Change. Language builders using the same bridge
provider and growing Textarea option inherit this behavior.

## Remaining source gaps

Pointer hit testing and caret placement can use host-provided text geometry. Complete bidi caret and selection behavior, automatic wrapping context, multiple cursors, language features, rich paste interception and native context menus remain open. Numeric Tab ordering and external accessibility IDs require shared APIs.

A multiline placeholder still uses the existing Textarea path. Placeholder
painting uses the core text renderer. A dedicated per-field line-height option and a
configurable focus shadow remain open. Box typography can set line height.

Keyboard events marked `ime_composing` or `prefer_character_input` are left unconsumed by Input, the edit engine's routed event helper, and Textarea. They cannot navigate, edit, invoke clipboard shortcuts, submit or insert a newline. Committed text inserts normally, and ordinary keyboard navigation resumes afterward. Textarea paints single-selection preedit and publishes caret geometry to the host. See the transport and lifetime details in the [IME guide](IME.md).

Vertical and horizontal scroll offsets are applied to the clipped viewport, so virtual row culling and paint translation agree. Repeated Down at the final line keeps that line visible; Ctrl+Home returns to the first line. The caret model and the text drawing positions are tested together.
