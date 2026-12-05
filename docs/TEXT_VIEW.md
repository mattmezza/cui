# TextView

This module implements a bounded document model and selectable styled presentation
against the frozen GPUI 0.7.1 TextView contract. It is a substantive first slice;
the remaining source features below are not implemented.

The application supplies `cui_text_view_workspace`: separate source and rendered
UTF-8 buffers, byte mappings, spans, blocks, glyph geometry, and optional highlight
storage. Keep this storage and state alive while the view is submitted. The parser
allocates no memory. Source and rendered buffers include a terminating zero byte;
capacities therefore include that byte. Documents are limited to 65,536 bytes and
8,192 nodes. Glyph capacity must cover rendered byte length. Insufficient parser
capacity and malformed UTF-8 leave the previous document intact.

Initialize with `cui_text_view_init`, update with `cui_text_view_set_text`, and render
with `cui_text_view(ui, id, theme, &state, cui_text_view_default())`. The defaults
select text, fit content without a scrollbar, use theme text/link/selection/code
colors, and leave streaming fades disabled. Set a positive width or place the
default growing view in an unclipped column with a resolvable width for wrapping
on the first frame and during resize. When the current width depends on
unresolved sibling measurements, the view measures with retained bounds or a
320-pixel first-frame estimate. A bounds change schedules follow-up measurement.

For both fitted and scrollable views, a definite zero inner width omits the
view for that frame. A zero allocation can pass through a percentage-width
column, including when a padded row with a gap has no inner width. TextView
clears its visible geometry and ends any standalone drag.
It keeps the document, the local selected range and scroll offsets. Core drops
focus on the omitted view and its links. Link and image callbacks resume when
the view is visible again.

## Apply typography to a reading pane

Set text defaults on a containing box. The family must be registered with the
host's font provider. For example, submit this function each frame with a
document initialized in persistent application state.

<!-- text-view-reading-pane-begin -->
```c
#include "cui/cui_text_view.h"

void reading_pane(cui_context *ui, cui_id pane, cui_id document,
                  const cui_theme *theme, cui_text_view_state *state,
                  uint32_t reading_family, uint32_t code_family, float width,
                  float letter_spacing) {
    cui_begin_box(ui, pane, (cui_box){.width = width, .fixed_width = true});
    cui_text_defaults_v2 typography = {
        .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                  CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
        .style = {.family = reading_family, .weight = CUI_TEXT_WEIGHT_MEDIUM},
        .font_size = 18, .line_height = 28
    };
    if (cui_text_capabilities(ui) & CUI_TEXT_CAP_LETTER_SPACING) {
        typography.fields |= CUI_TEXT_DEFAULT_LETTER_SPACING;
        typography.style.letter_spacing = letter_spacing;
    }
    (void)cui_set_text_defaults_v2(ui, typography);
    (void)cui_text_view_with_code_family_v1(
        ui, document, theme, state, cui_text_view_default(), code_family,
        (cui_text_view_link_handler){0});
    cui_end_box(ui);
}
```
<!-- text-view-reading-pane-end -->

The document uses the inherited family, weight, italic and monospace flags in
both measurement and drawing. Markup preserves the relative scale and minimum
weight of headings and the bold and italic styles of spans. Inherited size,
line height and ordinary foreground refine the theme defaults. When
`custom_style` is enabled, its sizes and colors take precedence.
Links and secondary ink keep their own colors. Selection and background
highlights preserve text runs, so applying them preserves glyph placement and
kerning. Document layout uses the provider's natural glyph advances.

Inline code and code blocks use `code_family` with the monospace flag for
measurement and drawing. Pass zero for the default monospace face. To use
a named code face, register the family with `.monospace = true` in your text
provider. Code keeps its own markup sizing and inherits the reading scope's
weight, italic and letter spacing.

In retained C, use `cui_bridge_set_text_defaults_v2` on a Row or Column that
contains the TextView and call `cui_bridge_text_view_set_code_family_v1` on
the document handle. You can choose the family before setting text or change
it while the view is open. The foreign-language builders currently omit this
setter. **Reading typography** uses 18 px type and a 28 px line height.
The standard gallery pairs a browser serif face with Geist Mono when it
loads. The shaped gallery uses the supplied regular and monospace faces.
[Typography guide](TYPOGRAPHY.md#share-typography-with-a-box)

### Set letter spacing in a native reading pane

With a provider that advertises `CUI_TEXT_CAP_LETTER_SPACING`, set the
letter spacing of the box containing a TextView before presenting it.

```c
if (cui_text_capabilities(ui) & CUI_TEXT_CAP_LETTER_SPACING) {
    cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
        .fields = CUI_TEXT_DEFAULT_LETTER_SPACING,
        .style = {.letter_spacing = 0.6f},
    });
}
```

The value is in logical pixels between eligible shaped clusters. Zero restores
natural spacing. The current width and spacing determine the visual lines
together. Styled TextView uses the provider's cluster geometry within a
painted span, including mixed directions and zero letter spacing. Native SDL
with a tracking-capable font provider and the optional shaped WASM build
support this scope. Choose **Bilingual Markdown** in the gallery to see
Arabic, English and a bold numeric range within one paragraph. In the shaped
build, **Letter spacing** changes both wrapping and selection geometry.
In retained C, use
`CUI_BRIDGE_TEXT_DEFAULT_LETTER_SPACING` with `cui_bridge_set_text_defaults_v2`
on the containing Row or Column.

### Fill a retained reading pane

After creating the TextView, call
`cui_bridge_set_visual_size(app, document, -1, 160)`. The height is in logical
units. The scrollable view wraps to the current width of a definite column,
including a column allocated by the retained responsive pane API. Keep the
document handle across a breakpoint to preserve its selection and focus.
A direct child of the root Column uses the window’s current inner width on
the first resize step.
An ordinary child column can pass this width through to the document. Set
that column to `cui_bridge_set_visual_size(app, reading, -1, 0)` to scope
typography without losing the pane's width.
A padded reading column gives the document its inner width.
[Retained padding guide](RESPONSIVE_LAYOUT.md#set-padding-and-alignment-in-retained-c)
Place the view or its reading column directly in a definite Row to wrap in
the current frame. Other growing panes share the remaining width equally
after the known widths of their siblings, padding and gaps are accounted for.
Fitting Labels and containers built from them use their current text
and typography, including alignment and gradient layouts.
[Shared row guide](RESPONSIVE_LAYOUT.md#fill-the-remaining-width-beside-a-fixed-pane)
Width and height zero restore the respective 360 and 200 defaults. A positive
width explicitly sizes the view. Unresolved intrinsic widths still use the
TextView's existing measurement fallback.
[Runnable C workspace](../bindings/bridge/examples/responsive_workspace.c)

### Fill the viewport below a page header

Place the header and TextView in a definite-height retained Column. Give
the header a fixed height and the document height `-1`. The document scrolls
within the space left after the header, padding and gaps.

```c
cui_bridge_set_visual_size(app, page, -1, -1);
cui_bridge_set_visual_size(app, heading, -1, 40);
cui_bridge_set_visual_size(app, document, -1, -1);
```

A fitting responsive header can also share that Column with the TextView.
The document gets its remaining height after the title and action panes
stack or return to one row. [Responsive header example](RESPONSIVE_LAYOUT.md#stack-a-header-above-a-filling-document)
An ordinary fitting Column can hold the wrapping title and actions above
or below the document. Use the summary's natural width or assign it a width.
[Stacked summary example](RESPONSIVE_LAYOUT.md#fit-a-stacked-header-or-footer-to-its-content)

In a definite Row, two growing documents can share the width and both fill
the inner height. In a definite Column, they share the remaining height. Each
document reflows to its assigned width and updates the scroll range in the
same frame. A positive height sets a fixed viewport. An unresolved height
uses 200 logical pixels.

A zero-height document releases active selection and scrollbar gestures
until space returns. Its selected text and scroll offset survive, subject to
the reopened viewport's scroll range. The Help page in Harbor Workspace
shows selectable Markdown beside the account rail.
[Harbor Workspace example](../bindings/bridge/examples/sidebar_workspace.c)

### Keep a document aligned with a growing reply

Use one height-filling TextView in a definite retained Column, followed by
an auto-growing Textarea. The editor can also live in a measured Form or in
a content-sized group with definite width. Size the document with
`cui_bridge_set_visual_size(app, document, -1, -1)` and configure the Textarea
with `CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1` and a row limit.
[Reply composer setup](SCROLL.md#resize-a-reading-pane-when-an-editor-grows)

When the pane has room at submission, adding or removing rows updates its
clip, scrollbar and visible links in the same frame. Wheel input uses the
submitted height and the previously displayed targets. The document clips its
prepared rows and clamps the offset to the resolved viewport. An omitted pane
can reappear on the following frame if the edit gives it room.

### Keep the current line visible as text reflows

The gallery's scrollable TextView preserves the reading position when its
width or typography changes. Try toggling **Reading typography** after
scrolling partway down. Retained C uses the same default with height `-1`.
The presenter keeps a rendered byte from the line at the top of the viewport.
It repositions that byte's line after reflow, within the new scroll limits.
Consecutive changes use the same byte until scrolling establishes a new position.

In immediate C, keep one zero-initialized `cui_text_view_scroll_anchor_v1`
with the document and pass it to the presenter each frame.

```c
/* Keep beside the document state. */
cui_text_view_scroll_anchor_v1 reading = {0};

/* Submit each frame. */
cui_text_view_options options = cui_text_view_default();
options.scrollable = true;
options.height = 320;
cui_text_view_with_scroll_anchor_v1(ui, document_id, theme, &document,
                                     options, 0, &reading,
                                     (cui_text_view_link_handler){0});
```

In retained C, select the same policy for a fixed-height document when you
set up its viewport. The workspace example uses it for the reading guide.

```c
cui_bridge_set_visual_size(app, guide, -1, 160);
cui_bridge_status status = cui_bridge_text_view_set_reflow_policy_v1(
    app, guide, CUI_BRIDGE_TEXT_VIEW_REFLOW_KEEP_LINE_V1);
```

Use `CUI_BRIDGE_TEXT_VIEW_REFLOW_KEEP_OFFSET_V1` to preserve the pixel offset
subject to scroll limits at any height. `CUI_BRIDGE_TEXT_VIEW_REFLOW_DEFAULT_V1`
anchors on height `-1` and preserves the offset at fixed or default height.
Changing the policy keeps the current document, selection, focus and scroll
position, and schedules redraw without an event. The setter is available
for scrollable TextViews in retained C. The high-level language builders
currently use the default policy.
[Runnable C workspace](../bindings/bridge/examples/responsive_workspace.c)

Wheel input applies to the new position. An explicit reveal or active drag
takes precedence. A retained pane with line anchoring can collapse to zero
and reopen at a different width with the same reading line in view. While
collapsed, it publishes no bounds and accepts no pointer input. Replacing
the source or collapsing during a drag falls back to the previous pixel
offset, clamped to the reopened viewport. Legacy immediate C entry points
keep pixel-offset scrolling.

### Compare a draft with a fixed reference

For a side-by-side review, keep the published reference at a readable width
and give the draft the rest of a definite Row. The following code configures
an existing Row and its two TextView children.

```c
#include "cui/cui_bridge.h"

cui_bridge_status size_review(cui_bridge_app *app, cui_bridge_node row,
                              cui_bridge_node draft, cui_bridge_node reference) {
    cui_bridge_status status = cui_bridge_set_visual_size(app, row, -1, 0);
    if (status != CUI_BRIDGE_OK)
        return status;
    status = cui_bridge_set_gap(app, row, 12);
    if (status != CUI_BRIDGE_OK)
        return status;
    status = cui_bridge_set_visual_size(app, draft, -1, 240);
    if (status != CUI_BRIDGE_OK)
        return status;
    return cui_bridge_set_visual_size(app, reference, 280, 240);
}
```

The reference reserves its width before the draft wraps, including inside a
fitting Column with padding. Changes to the reference width and window width
take effect in the same step. The documents wrap independently. A zero
allocation for the draft hides its paint and semantics and ends a selection
drag. The selected text remains available after the pane reopens. To keep both panes visible in narrow windows, use
[stacking responsive panes](RESPONSIVE_LAYOUT.md#stack-retained-panes-when-they-no-longer-fit).

## Switch format while the view is open

Use `cui_text_view_set_format` on an initialized C document to add a source
preview. Call it when the preview mode changes.

```c
#include "cui/cui_text_view.h"

cui_text_view_error set_source_preview(cui_text_view_state *document, bool show_source) {
    cui_text_view_format format = show_source ? CUI_TEXT_VIEW_PLAIN : CUI_TEXT_VIEW_MARKDOWN;
    return cui_text_view_set_format(document, format);
}
```

In retained C, call `cui_bridge_set_text_view_format(app, document, format)`
between frames. Its values are 0 for Markdown, 1 for HTML and 2 for plain text.
Changing the format reparses the existing source immediately and schedules a
redraw. Selecting the current format preserves the current document and layout.
Capacity or validation errors leave the previous format, document, and
selection intact.

An ordinary selection follows the same source bytes between Markdown and plain
text when they have a rendered range in both formats. Switching to or from HTML,
or changing format with a projected selection, clears the selection. A successful
switch ends any active selection drag and rebuilds glyph positions on the next
submit.

## Document format and interaction

Markdown handles headings, emphasis, strikethrough, inline/fenced code, links,
entities, escaped punctuation, bounded nested lists and passive task checkboxes with source starting numbers and consecutive numbering, rules, pipe tables and block images. Soft paragraph breaks join with spaces; two-space hard breaks retain line breaks.
HTML handles the corresponding safe presentation tags and strips script/style
bodies; it never executes markup or loads resources itself. Each rendered scalar
maps to its original source bytes, including entity atoms, while block separators
have no source mapping. Markdown range highlights accept rendered byte ranges;
source range conversion excludes syntax. HTML source mapping/highlights return
unsupported, matching the frozen source restriction. Selection endpoints must be
UTF-8 boundaries. `cui_text_view_select` reports whether selection changed.

Wrapping and pointer hit testing keep Unicode 17 extended grapheme clusters
intact within a formatting span. Combining accents, flags and joined emoji fit
on one row, even when one cluster is wider than the pane. A double-click selects
the word under the pointer or the whole grapheme for a standalone symbol.
In Markdown and HTML, inline emphasis and other face changes inside a word
move with the word when it wraps. A word wider than the pane can still break
at grapheme boundaries.

Within a rendered block, LF, CR, CRLF, U+0085 NEXT LINE, U+2028 LINE SEPARATOR,
U+2029 PARAGRAPH SEPARATOR, and the U+001C–U+001E separators start a new line.
CRLF counts once. These characters remain in copyable text and take no glyph
space. A triple-click selects the logical line without its separator. Markdown
source rules still determine which line breaks become spaces when parsing.
The gallery's **Plain** TextView example shows the Unicode line and paragraph
separators between tasks.

In a span with matching shaped geometry, a ligature uses one
hit cell across its full advance. Selecting part of its byte range highlights
the whole cell. Right-to-left cells place the first byte boundary on the right.
A double-click on a word selects its complete graphemes. Letter and number
classes from Unicode cover scripts such as Arabic and Hebrew. The selection
keeps the bounded word window. Arabic punctuation stays separate from adjacent
words, and emoji stay individual graphemes.
A drag within one TextView uses logical byte edges when either endpoint has
shaped right-to-left, mixed-direction, or paragraph-context geometry. This
covers two visually reordered number groups, changes in inline style, wrapped
lines, and separate prose blocks. A horizontal gutter inside the view resolves
to the nearest visible text edge on that line. Between prose endpoints, the
selection includes the intervening document blocks in source order. Drags
involving different table cells still follow the visual band so wrapped rows
retain separate cell ranges. Highlights follow the selected cells and can
occupy separate visual regions. Copy returns the selected bytes in source
order. `CUI_TEXT_VIEW_GLYPH_RTL` identifies a reversed cell.
`CUI_TEXT_VIEW_GLYPH_MIXED_DIRECTION` identifies geometry projected from a
mixed-direction shaped span.

Native hosts with matching contextual geometry and
`CUI_TEXT_CAP_COLOR_SPANS` keep paragraph direction across soft wraps and
compatible formatting spans. For example, the number range in
`سلام **12-34**` keeps both its bold style and the enclosing Arabic paragraph's
direction as it wraps. U+2028 starts a visual line in the same paragraph.
Hard paragraph separators start a new directional context.

TextView resolves each eligible line's visual order from the paragraph.
A formatting span can occupy several visual fragments. Each fragment keeps its
own font and uses the same byte range and advance for hit cells and paint.
A split link has a separate focus and hit region for each visible piece,
like a link across multiple lines. Text between those pieces stays outside the
link's hit regions, and either piece opens the same destination.

TextView uses the per-span layout when a shaped cluster crosses a style
boundary, a fragment exceeds the width already reserved, a line contains an
inline image, or repeated analysis would exceed the 256 KiB per-layout budget.
Cross-style ligatures and other shaping that joins glyphs across a style
boundary remain open. The frame owns the shared paragraph bytes for contextual
draw commands.

Left and Right step by grapheme in source order, including with Shift. When a
resize splits a ligature during a drag, the anchor follows the nearer edge into
the new layout. Shared selection also resolves directional endpoints between
stacked TextViews. Explicit range APIs use rendered UTF-8 byte offsets.

Selection supports separate-frame pointer dragging, Shift plus arrow/Home/End,
select all, Escape clearing and copy through the optional portable clipboard
interface. When width, typography or table wrapping changes in the same frame
as a pointer selection, Styled and retained C resolve the gesture against the
displayed text. They draw the resulting selection at the new positions. A
source replacement clears the saved glyph geometry, so pointer input from the
old layout cannot select bytes in the replacement.
It is read-only. Links remain independently focusable; primary and
secondary activation forward the original event to `on_link`. A selection drag
suppresses link activation. An installed callback consumes activation; otherwise
an explicit host `open_url` callback handles primary activation. URLs are decoded temporary slices valid during the callback and must be copied
for deferred use.

Image loaders return borrowed straight RGBA bitmaps; pixels must survive renderer
completion. Image callbacks run during submission and may report not ready until
a later frame. The application schedules invalidation when asynchronous work
completes. Actual bitmap drawing uses Core clipping and the renderer adapters.
Code and table action callbacks receive a unique action container ID and compose
real controls. Code actions overlay the top right with 8px insets and a fitting
opaque background, after document text paints. They do not enlarge code blocks.
Table actions occupy a full-width footer separated by 4px. Callback heights are
explicit; callbacks must not end the owning container. Interactive action controls
keep their own pointer gestures and do not start document selection.

### Syntax colors and streaming on shaped lines

The immediate C `highlighter` looks up a foreground color by rendered code
byte. Return false to use the normal foreground. The code and language slices
are borrowed during the lookup. The highlighter and TextView streaming
controls are available in immediate C. Retained C and the language builders
can set document text and format.

With native HarfBuzz and Bidi and a matching bundled renderer, syntax colors and
streaming opacity preserve shaping within each formatting span on a visual
line. A hit cell that combines a ligature or grapheme takes the color and fade
from its first rendered byte. Pointer hits, selection and copy still follow the
laid-out cells and retain their usual UTF-8 offsets.

Configure styled measurement and contextual geometry with
`cui_font_text_capabilities()` as shown in the [letter spacing guide](LETTER_SPACING.md#configure-the-provider).
Custom hosts should set `CUI_TEXT_CAP_COLOR_SPANS` only when their renderer can
paint `cui_draw_command.text_colors` on the same shaped line used for geometry.
Canvas and other hosts without that capability still split runs at color or
fade boundaries. A line with more than 4,096 bytes within one formatting span
also uses split paint. Temporary scratch is capped at 4,096 span records per
submission. If scratch allocation fails, shaped paint remains available for
runs of up to 32 bytes.

Scrollable views compose the real Scroll component, including scrollbars and
consumed-event handling. Reveal requests retain only the latest range, expire
after one second, follow unchanged source edits, and reveal the nearest line in
the view's own scroll area. Fit views report window line bounds through an explicit
host callback. Max-lines fit mode clips oversized content and drops ordinary lines
that straddle the cap. Streaming append fades last 350 ms; replacement is immediate
and reduced motion disables animation. Ordered highlights paint in request order,
then selection above them. Unchanged source prefixes/suffixes retain highlights
through edits. A replacement inside a table drops highlights from the edited row
and subsequent rows because their cell positions may change; earlier unchanged
rows and tables shifted as an unchanged suffix retain highlights. Nested HTML
emphasis preserves outer styles after an inner close.

`src/base/cui_text_view.c` links with the C math library only. Styled presentation
requires Core, Theme and Scroll (base and components), the components checkmark drawing helper, plus portable platform
clipboard declarations. Styled text uses real weight/italic/monospace measurement
and drawing; register matching native faces for the desired typography. The regular
face remains the renderer fallback. No Content rich-text parser existed to reuse.

Remaining frozen-source gaps are tracked explicitly: complete CommonMark/HTML5
and complete nested-list/quote structure, MDX/plugins/YAML front matter, image
error UI, complete shared-window selection identity, touch selection menus
and handles, full bidirectional selection, inherited
parent foreground palettes, fully configurable table/action refinements,
automatic enclosing-list reveal, background
syntax styles, cached/asynchronous parsing and layout. Default wrap tables use
capped text-length column proportions (5 to 150 characters) and 64px minimum
columns. Narrow wrap tables clip at the document edge; opt-in adaptive horizontal
table scrolling is available through `table_mode`. These limitations must not be presented as full source parity.

Headless tests cover transactional bounded parsing and randomized syntax, Unicode
mapping/selection, edit tracking, entities, safe HTML, tables, clipping, fade state, composed action geometry and clicks,
fence lengths and code content,
real styled draw commands, separate-frame selection and focus, primary/secondary
link callbacks, drag suppression, bitmap drawing and invalid geometry.

Source-format copy uses `cui_text_view_copy_selection` with a separate caller-owned
output buffer. It reconstructs partial inline emphasis, links, code, headings,
quotes, lists, aligned table rows and fenced code. Table selections preserve all
table rows, emit blank unselected cells and retain the delimiter alignment row.
Select-all returns the original Markdown verbatim;
HTML and plain documents use rendered text. Capacity queries report required bytes
without writing output, and insufficient capacity preserves existing output.
For Ctrl+C, provide `options.copy_buffer/copy_capacity` and set `copy_format` to
Source. Scrollable views copy plain text, matching the frozen source's effective
format. Insufficient output capacity leaves the clipboard unchanged.

Default table cells use 8px horizontal and 4px vertical padding, normal inherited
text weight, clipped content, and one border at each shared edge. Header backgrounds
use the code background, body cells use the theme surface. TextView links follow
the frozen text style's primary color mapping rather than the general link token.

The pure layout API additionally exposes `table_mode` (`WRAP` by default,
`ADAPTIVE`, or `NOWRAP`). Adaptive columns measure each trimmed cell line using
its styled spans, retain a 48px minimum, and shrink to content-dependent floors
between 160px and 480px (never above the measured content). Nowrap columns keep
single-line content widths. Both account for 16px horizontal padding, shared
1px column borders, and the 2px outer frame. Extra viewport space grows columns
in proportion to measured widths. The styled component uses the same mode and composes actual axis-locked horizontal
Scroll owners with hidden bars. Borders stay fixed while cell content moves;
links and selection use translated coordinates. Each first table cell owns its
scroll state, retained across append/edit parsing when its block ordinal and
source start remain stable. Reveal requests bring the target cell text into the
horizontal viewport. Changing a table's source start or block ordinal resets its
scroll state. Window-shared selection, touch and horizontal selection edge
autoscroll remain separate limitations.

Task list markers (`[ ]`, `[x]`, `[X]`) are source metadata rather than selectable
text. Partial Source copy reconstructs them after the list marker. Presentation
uses a 14px foreground border box, a foreground fill when checked, and the shared
10px checkmark drawing helper; the indicator has no interactive semantics.
The checkmark chooses black or white contrast against the supplied foreground,
which preserves the source defaults while also supporting custom palettes.
Continuations after nested child blocks and nested non-list blocks remain parser limitations.

`cui_text_view_decode_resource` decodes the bounded parser entity subset and
Markdown ASCII punctuation escapes into a separate caller buffer. HTML attribute
backslashes and Plain format bytes remain literal. Link, opener and image callbacks
receive decoded, zero-terminated URI bytes borrowed only for the callback;
asynchronous loaders must copy them. No URL fetching or URI policy is implicit.
Source copy retains original source spelling. Complete HTML5 named entity and URI
normalization behavior remains part of the full parser gap. Resource callbacks
use at most 64KiB of temporary stack storage, reused across images; entity lookup
scans no more than 17 bytes per candidate.

List prefix spacing follows measured text, including the trailing space from the
source prefix helper. Ordinary markers reserve their full measured prefix width;
they do not impose a synthetic minimum or extra gap. Task indicators retain their
separate 14px box plus 6px gap. Prefix bytes live in the caller block workspace so
draw-command text remains valid through renderer completion.

Horizontal table routing consumes horizontal wheel input at an edge or without
overflow. Native precise gestures retain their initial axis until an end phase,
a 28ms quiet interval, or a strong axis change. The frozen source disables this
persistent gesture locking on WASM; ordinary vertical chaining is preserved.
Host adapters must provide precise gesture phase metadata explicitly.

Markdown list item nesting is tracked with parent block indices, source starts,
and independent per-level ordered counters. Nested ordered markers use uppercase
letters at depth one and lowercase at deeper levels; zero-start lists retain
numeric prefixes. Bullet shapes vary across five depths. Each rendered nesting
level adds 16px, while partial Source copy uses parent marker widths to indent
children and includes empty ancestor markers for a selection confined to children.
The parser supports at most 32 list levels and rejects deeper input transactionally.
Nested-child continuations reconnect to their enclosing list item. The first
paragraph after a nested list repeats the parent marker or passive task indicator;
later paragraphs use the continuation indent. Source copy groups an item's selected
paragraphs before its nested lists, while plain copy and selection retain paint
order. The bounded serialization order uses at most 8192 16-bit block indices and
may take quadratic time in that fixed node bound. Fenced code following an existing list paragraph retains parent membership and
removes the opening indentation from content while keeping original byte mappings.
It renders in the list continuation column with working code action callbacks.
Fences written directly after a list marker are real code blocks with independent
list-item metadata: the marker or passive task indicator occupies a separate
column, outside the code background. Such code blocks own nested-list ancestry and
keep exact source mappings for literal backslashes and subsequent lines. Loose-list
spacing and multi-paragraph quote containers are not yet a complete list AST. First-child headings and single-paragraph quotes use real block
styles with a separate normal-size list marker column. Following indented headings
and quotes remain children of the enclosing item. List ordering is independent of
heading level, preserving bullet versus decimal prefixes and subsequent counters.

Ordinary list paragraphs join lazy continuation lines with spaces and preserve
two-space hard breaks. A following indented paragraph stays attached to its
list item, paints at a 16px continuation indent, and does not repeat a task
indicator or marker. Partial Source copy prefixes the first selected item
paragraph and indents subsequent paragraphs and hard-break lines under its marker.
Continuations after nested child lists follow the separate row and copy rules above.

Setext headings recognize one or more equals signs or hyphens after a paragraph,
including joined paragraph lines. Leading indentation is limited to three spaces.
Without an opt-in frontmatter parser, a leading horizontal rule followed by a
Setext heading retains Markdown meaning; YAML frontmatter plugins remain absent.
Prepared glyph lines use core's explicit no-wrap text leaf so Clay cannot wrap a
measured line a second time because of fractional font measurements.

Consecutive explicitly prefixed quote lines form one paragraph, with soft lines
joined and two-space hard breaks preserved. This works for root quotes, first
list-item quotes and indented list continuation quotes. Partial Source copy
repeats the quote prefix after a hard break and keeps any surrounding list indent.
Blank quote paragraphs, lazy unprefixed quote continuation, and nested quote
containers remain outside this bounded paragraph representation.

Markdown images in list items retain parent ancestry, ordered counters and Source
copy grouping. Standalone Markdown images now use the same one-byte paragraph
object flow as mixed images, including default inline sizing, loaded/unloaded slots
and list continuation marker rules. Their ranges cover complete image syntax,
rather than the former alt-text ranges. Bare root HTML images also use a separate paragraph with an atomic image slot.

Exact source inline image flow requires styled font ascent, descent and baseline
metrics. In frozen `inline_flow.rs`, each line starts with the body's baseline
and descent. An image baseline is clamped to its height from
`height / 2 + body_baseline - line_height / 2`; line ascent and descent expand
with that baseline, and the image paints at `line_y + line_ascent - baseline`.
The optional core font metrics provider now supplies actual body ascent and descent.
The body baseline is `(line_height - ascent - descent) / 2 + ascent`. Ready standalone
images use this formula and retain a separate logical row extent for list prefixes
and following blocks. Pure layout accepts validated optional body metrics. Without
a valid provider, images retain top alignment; no size-derived baseline is synthesized.

TextView aligns inline code, emphasis and body glyphs to the same alphabetic
baseline when the host supplies both font metrics and a text line baseline
provider. The latter includes the ascent of the actual native fallback run.
The visible glyphs move independently of the selection, link and inline
code backgrounds, which retain their logical line boxes. The retained SDL
bridge and WASM gallery supply both measurements. Other hosts can register
their own provider and unavailable metrics use the normal renderer placement.
[Font baseline provider](TEXT.md#styled-text-and-font-faces)
Mixed Markdown images now occupy atomic one-byte span slots. Their host bitmaps
reserve horizontal space among text runs and wrap at object boundaries. Default
inline height is 75% of the logical line height, with loaded aspect ratio or a
square unloaded slot, matching the frozen source. Bullets, numbers and passive
task boxes follow the first text line of a list item when an inline image on
that line expands its height. Wrapping the image onto a later line leaves the
marker beside the first line. Selection maps each slot to
the entire image source syntax, and Source copy preserves that syntax. Title tooltips,
standalone-image dimensions and custom object renderers remain unimplemented. Bare root HTML image blocks still retain their earlier alt-text ranges.

Tables following existing list content retain parent membership and paint in the
16px continuation column. Column sizing, horizontal viewport clipping and footer
action widths use the remaining column width. Source copy emits the table among
the parent item's own blocks, indents every table row beneath its marker, and keeps
nested child lists after that content. Tables within a list omit inter-block
paragraph space; the list still separates from following root content. A final
root table also omits trailing paragraph space, matching the document's last-block
rule. First-child tables introduced directly by a list marker preserve list-item metadata
on the first cell. Other cells and nested children retain that item as their parent.
The separate marker column stays outside the horizontal mask and does not move
when the table scrolls; table-body snapshots preserve its scroll offset when
appending rows.

Inline image slots use a single space byte in the rendered selection coordinate
space; Plain copy omits that slot, while Source copy writes the original image
syntax. No unloaded bitmap is fabricated. Removing the host loader restores a
compact square slot without discarding surrounding text or retaining stale pixels.

Layout may provide a font-metrics callback keyed by each block's actual font size
and style flags. The styled component uses the core provider, so a semibold heading
image uses heading metrics rather than regular body metrics. The callback supersedes
fixed body metrics and may decline measurement; unavailable or invalid callback
metrics use top alignment. Host bitmap validity follows the shared core contract,
and invalid loader output becomes an unloaded slot instead of a malformed draw.

Each mixed image line expands its logical ascent and descent from the actual body
baseline and image baseline. Wrapped following lines begin after that complete
logical extent, including fonts whose ascent or descent exceeds the requested line
height. Text-only lines retain their requested logical height.

Bounded balanced brackets and parentheses recognize linked Markdown images and
parenthesized destinations. Quoted titles and angle-delimited destinations no
longer become part of the host image URI. A Markdown or HTML link containing
text and images exposes one focusable region per visible line. Its accessible
name includes the rendered link text and each image's authored alt text. Both
the text and image activate the same region. Source copy of a linked Markdown
image preserves its enclosing link. The frozen renderer ignores the image title (`image_element` takes `_title`),
so no image-title tooltip is required. This delimiter parser is not a complete
CommonMark grammar.

Images inside HTML paragraph, heading and table-cell containers now share the
atomic inline flow with neighboring styled text. Linked HTML images also use the
ordinary link callback. Missing `src` images inside these containers are skipped.
Bare root HTML images use the same sizing rules in their own paragraph.
HTML source-range/copy support remains unfinished. HTML container tracking is bounded
and does not replace a repairing HTML5 tree parser.

Inline HTML image dimensions support finite nonnegative numbers, `px`, and `%`,
with width/height attributes taking precedence over matching CSS declarations.
Percentages use the logical line height as their base, matching frozen
`inline_flow.rs`, rather than viewport width. A single loaded dimension preserves
intrinsic aspect ratio; an unloaded width-only image uses the line height, and an
unloaded height-only image uses a square. Both dimensions are independent when
specified. Invalid declarations fall back to valid CSS or default dimensions.
Numeric tokens are bounded to 64 bytes, exponents to ±38, and dimensions to
10,000,000 logical pixels. Zero-sized images retain their selection slot and paint
no bitmap. Caller-provided NaN/negative/nonfinite dimensions are rejected before
layout mutation. Tall image rows retain their logical origin separately from shifted
text bounds, so aligned table cells move all runs together.

Both Markdown and HTML standalone images now use one-byte image slots and source
default sizing rather than alt-text ranges or unscaled intrinsic pixels. Bare root
HTML images retain separate paragraph boundaries and accept the same explicit
dimensions as paragraph images. Missing root `src` images are skipped. HTML tag
boundaries respect quoted `>` characters and HTML attribute whitespace.

HTML `<img>` tags embedded in Markdown use the same atomic run model, decoded
URI, explicit dimensions, baseline and enclosing Markdown link behavior. This
includes the frozen linked HTML image after a soft newline regression. Missing
`src` tags are skipped. Other embedded HTML tags and multiline HTML grammar remain
outside this targeted inline-image handling.

Plain copy and Ctrl+C omit image slots, matching source paragraph text output.
Copying only an image in Plain mode produces no text and leaves the clipboard
unchanged. The raw `selected_text` accessor remains a borrowed coordinate slice
of `workspace.rendered`, including object slots, valid until the next text mutation;
use `copy_document_selection(PLAIN)` for styled presentation or clipboard text. Default Plain
clipboard output uses bounded temporary storage when no caller buffer is supplied.
Ordinary Source-format Ctrl+C continues to require caller output storage.

The frozen implementation selects shared text runs around images and includes
images in Source copy when selection spans the adjacent run boundaries. CUI still
retains atomic image slots in its low-level coordinate API. Styled pointer selection
projects text glyphs instead of independently selecting those slots; full shared-window
selection identity remains tracked.

Markdown Source copy and selected source ranges include consecutive images at a
paragraph boundary when selection begins at the first text byte after leading
images or ends at the last text byte before trailing images. Selecting only a
middle portion of that text does not include the boundary images. This follows
the frozen paragraph's pending-image rule while leaving Plain output and raw
selection coordinates unchanged.

Optional shared selection uses an application-owned `cui_text_view_selection`
and a fixed `cui_text_view_selection_member` array. Initialize the manager, then
register each live state with its unique view ID, nonzero scope, stable logical
`document_order`, table mode and enabled flag. Registration order does not control
copy order. Duplicate state ownership and replacement of a live ID with a different
state are rejected. Remove a member **before** destroying its state or workspace;
removal clears its selection and removes the retained pointer. The array and
manager must also outlive all uses. Re-registering the same ID/state updates its
options; disabling the owner clears the active shared selection.

For each frame, open the application's nonmodal focus scope matching the member
scope, call `cui_text_view_selection_update` once before painting any members,
then submit those views with `options.shared_selection` set to the manager and
close the application scope. This preserves one event reduction and lets every
member paint the same projection. Initial hit testing uses the previous clipped
semantic ownership; member geometry becomes available after its first submitted
frame. Do not update a scope before its modal/ancestor guards have been submitted.
Registration does not create UI or make a disabled member selectable.

A cross-view pointer drag keeps its starting glyph in the source view as the
pane moves, wraps or changes font. Each move or release uses the last painted
geometry and projects the row band through member viewports and scroll offsets.
When the drag starts and ends on text lines in distinct, vertically stacked
panes with overlapping horizontal extents, both endpoint rows use logical byte
edges if either endpoint carries directional shaping. A gutter within a pane
resolves to the nearest edge on its text line. The other rows in the endpoint
panes and any intervening panes still follow the visible row order. Drags with
a table-cell endpoint or ambiguous pane geometry, including side-by-side panes,
use the spatial band.
If the starting glyph moves above or below its scroll viewport, selection can
still reach it in its own document. Other members project from the visible
edge of that viewport. Collapsing the source pane or replacing its document
ends the active gesture. The spatial band uses glyph midpoints. Image slots
are not independently selected by this projection; text on both sides can
still select their Source syntax. Other scopes are not projected. Ctrl+C joins
nonempty selected participants with a newline in document order; Source copy uses
each document's existing reconstruction. Caller copy storage is recommended for
large multi-view selections; capacity failure leaves the clipboard unchanged.
Standalone views retain their existing behavior when the manager is absent.

Remaining shared-selection gaps include touch handles, comprehensive multi-click coverage across every block kind,
content-key resolution across dynamic renderers, cross-view automatic scrolling,
and individual image-separated text-run ranges within a paragraph. Projection
retains a range for each block/table cell and clips to its viewport, rather than
maintaining the source window manager's full inline-run state.
Applications must refresh registration enabled flags and call the update before
painting; there is no implicit window registry or stale-participant eviction.


Styled Ctrl+C and shared copy use `cui_text_view_copy_document_selection`, which
serializes selected blocks. Partial Plain Paragraph, Heading and Code selections
include the source block's trailing newline. Table cells join with spaces, rows
with newlines, and the table adds a final newline. Shared selection joins these
participant strings with another newline in document order, preserving the frozen
output (two selected one-line paragraphs copy as `first\n\nsecond\n`). Source
mode retains Markdown reconstruction without those Plain terminators.
`copy_selection(PLAIN)` remains a low-level coordinate slice copy with image slots
omitted; it does not serialize document structure. `selected_text` is a borrowed
bounding coordinate view and may include unselected gaps in a shared projection.
Use document selection copy for source-equivalent styled text output.

Shared projection stores separate ranges for wrapped table cells. Selection of
one visual row therefore does not pull later wrapped text from a different cell
into its copy or highlight. Within one paragraph, separate image-delimited text
runs still share one block range; exact per-inline-run state remains tracked.
Re-registering an existing member under a different scope or table mode clears
its old projection; if it owns the active drag, the manager clears that drag.
Changing text discards glyph geometry and projected ranges. Such a member cannot
start a shared gesture until it has submitted fresh geometry; retained viewport
coordinates alone are insufficient.


Ordinary and shared pointer selection follow visual rows. A standalone drag keeps
its starting glyph when the reading pane moves or wraps after a width or font
change. Dragging back to a visible row also includes text between that row and a
starting glyph that has moved outside the vertical scroll viewport.
Mouse selection starts on press. A finger changes selection on tap release.
Touch panning and cancelled touches preserve the current selection, including
when the pan starts in another member of the same shared selection. Tap a link
to activate it with the usual pointer evidence.
Dragging within an image selects no text and copies no Source syntax; a tap on a
linked image still activates its link, while a drag cancels that release activation.
Reverse text-image-text drags retain their direction and include image syntax in
Source copy when adjacent text boundaries are selected. Programmatic
`cui_text_view_select` remains the explicit low-level coordinate API and can select
an image slot by itself; that does not describe the styled pointer behavior.

HTML Source fallback to Plain and unavailable HTML source offsets match the frozen
implementation's `effective_format` contract and html5ever's absent source spans;
they are not missing HTML reconstruction features promised by that source.

Mouse multi-click selection now uses the pinned source character classes and 128-scalar word boundary limit. Double-click selects a word without splitting UTF-8 or crossing image runs; triple-click selects an ordinary paragraph or the visual row in an image-flow paragraph. Higher counts use logical-line boundaries. Plain multi-click copy preserves the chosen text override while Source copy retains Markdown markup. Shared selection clears other members, retains focus ownership and preserves the selection after release. Headless tests cover bounded long words, UTF-8 offsets, whitespace/punctuation, image boundaries, paragraph/row copy, text mutation and shared view ownership. Touch gesture selection and complete coverage of every block/run kind remain unfinished.

The website's Markdown example starts with a visible fenced C code block, then shows emphasis, a link, lists, a quote and a table. Select **Scrollable** to constrain the document viewport, or switch **TextView format** to HTML or plain text. Fenced code is parsed and rendered in monospace with the theme's code background; it is separate from the website's copyable C usage excerpt.


## Show a document in a retained Notification

Mount TextView in the Body or Actions slot. Its viewport fits the available
card width and keeps its selection and scroll offset when the card is dismissed.
See [the Markdown checklist](NOTIFICATION_COMPOSITION.md#show-a-markdown-checklist-in-retained-c).

## Scroll a document with the keyboard

In Scrollable mode, press Tab to focus an overflowing document. The focus ring
uses the theme's focus color. Up and Down scroll by the normal line height.
Page Up and Page Down scroll by one viewport. The keys work with hidden bars
and preserve any existing selection.

In a selectable TextView, Control or Command with Home or End jumps to the
start or end of the viewport's scroll range. Unmodified Home and End keep
moving the selection cursor, and Shift still extends the selection. In a
nonselectable TextView, plain Home and End scroll to the edges. A scroll key
uses the current scroll range, including when a resize and the key arrive in
the same frame. If resizing brings the document to the bottom, Up still moves
one line and Down remains unconsumed. A scroll key only consumes the event if
it changes the offset within that range.

Wheel and keyboard scroll events already routed to the document apply in queue
order. When an explicit reveal is pending or a local selection drag is active,
the view applies its keyboard scroll first, then reveal or selection
updates, then wheel input. Initial pointer routing uses the previously displayed
viewport. A nested scrollable can still hand off an event as it finishes.

Links remain separate tab stops with their own activation. The document
itself leaves the Tab order when it fits its viewport, is disabled or is
omitted. Immediate C and retained C use the same behavior.

## Escape inside a surface

If the presented TextView has a selection and the document itself has focus,
Escape collapses the selection. Once that frame is submitted, another Escape
reaches the enclosing Dialog, Sheet or Popover and follows its dismissal policy.
When a link or embedded action has focus, Escape follows the surrounding scope.
Multiple Escapes routed to the same selected document in one input batch can
clear it once. They keep their original target for the duration of that batch.
This also applies to a retained C TextView mounted inside a composed surface.

If you group shared-selection documents within a surface, open the application
group with `cui_begin_focus_scope_v1(ui, group_id,
(cui_focus_scope_options_v1){.pass_escape = true})`. Call
`cui_text_view_selection_update` before submitting the views as usual. The
manager can clear a nonempty shared selection when its owning document has
focus, even if the selected text is in another member.
Once selection clears, the group lets Escape reach the surface.

## Stream motion policy

The frozen `crates/base/src/text/stream_fade.rs` at commit
`87d10ae5e1299d1be18670a37570c5402f952e34` defines words with their trailing
whitespace as reveal units, or individual Chinese/Japanese/Korean scalars.
CUI now exposes this timing through `cui_text_view_motion`,
`cui_text_view_set_motion`, and styled `options.custom_motion/options.motion`.
The default remains 350 ms, no stagger, ease-out cubic. Linear and ease-in-out
cubic are also supported; arbitrary user-defined easing functions are not.

Configure state **before** applying an appended document update. Initial document
loading normally precedes enabling streaming so existing text appears immediately:

This complete headless C11 program needs Core and the TextView components, with
no browser or native font adapter. Its assertions verify stagger timing and
reduced motion; a real host adds event delivery and draw-list painting:

```c
#include "cui/cui_text_view.h"
/* Keep this executable verification example active in release builds too. */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <math.h>

int main(void) {
    static char source[1024], rendered[1024];
    static cui_text_view_mapping mapping[1024];
    static cui_text_view_span spans[256];
    static cui_text_view_block blocks[128];
    static cui_text_view_glyph glyphs[1024];
    cui_text_view_workspace workspace = {
        .source = source, .source_capacity = sizeof source,
        .rendered = rendered, .rendered_capacity = sizeof rendered,
        .mapping = mapping, .mapping_capacity = 1024,
        .spans = spans, .span_capacity = 256,
        .blocks = blocks, .block_capacity = 128,
        .glyphs = glyphs, .glyph_capacity = 1024
    };
    cui_text_view_state state;
    assert(cui_text_view_init(&state, workspace, CUI_TEXT_VIEW_MARKDOWN));
    assert(cui_text_view_set_text(&state, cui_string("Before")) == CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){0});
    assert(ui);
    cui_text_view_motion motion = {
        .duration = 1, .stagger = .2f, .easing = CUI_TEXT_VIEW_FADE_LINEAR
    };
    assert(cui_text_view_set_motion(&state, motion));
    state.stream_fade = true;
    /* A real host sets the context preference from its platform settings. */
    state.reduced_motion = cui_reduced_motion(ui);
    assert(cui_text_view_set_text(&state, cui_string("Before one two")) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_stream_opacity(&state, 7) == 0);
    assert(cui_text_view_stream_opacity(&state, 11) == 0);
    cui_text_view_options options = cui_text_view_default();
    options.width = 300;
    options.stream_fade = true;
    options.custom_motion = true;
    options.motion = motion;
    options.reduced_motion = state.reduced_motion;
    options.dt = .3f;
    cui_theme theme = cui_theme_light();
    assert(cui_begin_frame(ui, 400, 240, .3f));
    assert(cui_text_view(ui, 77, &theme, &state, options));
    cui_draw_list draws = cui_end_frame(ui);
    assert(draws.count && cui_last_error(ui) == CUI_OK);
    /* The component paints first, then advances its clock for the next frame. */
    assert(fabsf(cui_text_view_stream_opacity(&state, 7) - .3f) < .00001f);
    assert(fabsf(cui_text_view_stream_opacity(&state, 11) - .1f) < .00001f);
    cui_set_reduced_motion(ui, true);
    state.reduced_motion = cui_reduced_motion(ui); /* Before the next text update. */
    options.reduced_motion = state.reduced_motion; /* Also forward every frame. */
    assert(cui_text_view_set_text(&state, cui_string("Before one two three")) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_stream_opacity(&state, 7) == 1);
    assert(cui_text_view_stream_opacity(&state, 15) == 1);
    assert(!cui_text_view_advance(&state, 0));
    assert(cui_begin_frame(ui, 400, 240, .3f));
    assert(cui_text_view(ui, 77, &theme, &state, options));
    cui_end_frame(ui);
    cui_destroy(ui);
    return 0;
}
```

Save the complete program as `textview_motion.c`, build the library, then run:

```sh
cc -std=c11 -Wall -Wextra -Wpedantic -Werror -Iinclude textview_motion.c build/libcui.a -lm -o textview_motion
./textview_motion
```

Each changed contiguous run within a paragraph/code/table-cell leaf starts its
own word timing. Unicode whitespace follows the preceding word; leading
whitespace joins the first word. CJK ranges match the pinned source:
Hiragana/Katakana, CJK Extension A/unified/compatibility ideographs, Hangul
syllables, and ideograph extensions U+20000–U+2FA1F. Every byte of a UTF-8 scalar
receives the same birth time. Staggering spans inline formatting within a leaf;
it restarts at block and table-cell boundaries. If the last unit would start
later than the fade duration, the entire changed run fades as one chunk. CUI
uses its existing rendered-byte/format comparison, rather than introducing a
full source leaf-identity tracker; more complex reparses can have different
chunk boundaries from the frozen implementation.

`cui_text_view_stream_opacity` samples the current alpha multiplier without
painting. `cui_text_view_advance` continues to request frames until the last
delayed unit reaches full opacity. A disabled fade, zero duration, replacement,
or reduced motion paints immediately. Replacing text clears unfinished fades
in unchanged prefixes too. Invalid negative/nonfinite durations or stagger and
unknown easing values fail without changing the state. A zero duration clears
pending fades; other policy changes update durations/easing of active fades but
do not reschedule already recorded stagger birth times. Set a policy before
`set_text` for deterministic new-chunk timing. TextView's state clock is advanced
by `options.dt` at the end of component submission, after painting. Supply the
elapsed interval once per frame; do not also call `cui_text_view_advance` for that
same interval. The pure model API may instead advance explicitly when used
without the styled component. `cui_begin_frame`'s dt alone does not advance this
model clock.

TextView does not implicitly copy `cui_reduced_motion(ui)` into its state/options.
Forward the host preference to `state.reduced_motion` before a text update and to
`options.reduced_motion` on each submission. This prevents new fade birth times
while reduced motion is active and immediately suppresses existing fades. A
zero-duration motion clears pending birth times; merely suppressing a fade does
not clear them, so unfinished text may resume fading if the preference is turned
off before its stored deadline. The styled custom policy is
validated before image, link, or composition callbacks run.

Headless tests exercise overlapping word timing, delayed animation completion,
Latin/CJK/Unicode-whitespace scalar boundaries, oversized chunks, easing values,
zero/invalid policies, replacement and reduced motion, Markdown completion,
independent table-cell timings, transactional failed parses, and actual text
command alpha. Complete parser/plugins, touch selection, shaping and other gaps
listed above remain outside this change.

## Callback ownership and timing

`on_link(url, event, link_user)` runs synchronously while the matching link is
painted. It overrides `open_url`; it does not run in addition to the opener.
The event is consumed after callback return. The fallback opener's boolean is
currently ignored: returning false still consumes the invocation and does not
produce a confirmed navigation result. Primary activation and secondary release
are distinct supported paths; selection dragging suppresses link activation.
No callback return cancels a transaction or proves an external URL was opened.

Decoded URI bytes and the event pointer are borrowed only during the callback.
Copy URI bytes into bounded application storage before returning, checking
`url.length` against capacity before copying and adding a terminator if needed.
Do not retain `url.data`; copying `cui_event` alone does not own optional text data.
For example, with a caller-owned `char saved[256]`, accept only
`url.length < sizeof saved`, then `memcpy(saved, url.data, url.length)` and
`saved[url.length] = 0`. Handle oversize input explicitly; never silently truncate
an actionable URI. Copies survive later frames/document replacement independently
of the borrowed workspace.

`cui_text_view_reveal` queues a programmatic range. In scrollable mode submission
adjusts internal scroll and clears the pending request without calling `on_reveal`.
In non-scrollable mode a located range calls `on_reveal(window_line, reveal_user)`
after layout/reduction and before viewport paint, then clears `reveal_pending`.
The callback sees pending=true. Its rectangle uses the retained viewport origin
plus the located current line bounds; it is a host scrolling request, not evidence
that a parent scrolled. Disabled views and inert/layout parent scopes do not cancel
this programmatic service callback. Do not set a replacement reveal from inside
that callback: the outer operation clears pending after return.

Callbacks may copy payloads and set unrelated application flags. Keep the active
view, workspace, shared-selection registrations and context alive; do not reparse,
rebind, destroy or recursively submit them during a callback. Apply document
replacement or omission only after the outer call and renderer consumption.
The view's boolean reports submission success, not link dispatch or selection
change. Selection is already applied to caller-owned offsets; no rejectable
selection event is implied. Bridge factories do not currently wire these C
link/reveal callback hooks.

`test_callback_contracts` in `tests/unit/test_text_view.c` covers reveal timing and
coordinates, internal-scroll silence, disabled/programmatic parent scopes,
link-over-opener precedence, false opener consumption, bounded decoded URI copy
surviving reparse, and deferred omission. This is headless source/command coverage;
it does not prove native URL opening or completion of host scrolling.

## Observe link activations

Pass a `cui_text_view_link_handler` to `cui_text_view_with_link_events`. The
observer runs during submission after the legacy hook and its consumption.
Without a legacy hook, it leaves input unconsumed. Use one handler for each
application side effect. The observer reports activation independently of
navigation and the view's boolean submission result.

The record includes the TextView mount ID, the activated link fragment and
the URI's byte range in the submitted source revision. A wrapped link can
have more than one fragment. Use the owner and source range in application
state. Fragment IDs identify rendered targets and can change when a link wraps
to different lines. Accepted primary, keyboard and accessibility events
include Core activation evidence. Raw secondary releases carry a
separate pointer sample with the actual release data. Check
`CUI_COMPONENT_EVENT_HAS_ACTIVATION` before reading the Core snapshot.
An unmatched release, cancellation, omission or document replacement drops
a pending secondary press. The callback runs once per qualifying event, in
input order within each fragment. Fragments dispatch in submission order.

Copy metadata by value and use the bounded UTF-8 helper for delayed work.
This example keeps the last successfully copied URI for validation by the
application after the frame. The handler pointer, the callback record and
its URI are borrowed.

```c
#include "cui/cui_text_view.h"

typedef struct {
    char uri[256];
    cui_component_event_metadata input;
    bool pending, copy_failed;
} link_action;

static void save_link(const cui_text_view_link_event *event, void *user) {
    link_action *action = user;
    cui_str copy;
    action->copy_failed = cui_component_event_copy_utf8(
        event->uri, CUI_TEXT_VIEW_BYTE_LIMIT - 1,
        action->uri, sizeof action->uri, &copy) != CUI_COMPONENT_EVENT_COPY_OK;
    if (!action->copy_failed) {
        action->pending = true;
        action->input = event->metadata;
    }
}

bool show_notes(cui_context *ui, cui_id id, const cui_theme *theme,
                cui_text_view_state *state, link_action *action) {
    return cui_text_view_with_link_events(ui, id, theme, state,
        cui_text_view_default(),
        (cui_text_view_link_handler){.fn = save_link, .user = action});
}
```

Initialize the TextView state and its bounded workspace before the frame.
For several pending activations use a bounded application queue. Validate
URI schemes and destination policy before opening them. Preserve the document
and context until composition and renderer consumption finish. Selection and
Fit reveal keep their existing APIs. The retained bridge and the five
language builders omit the link observer.
