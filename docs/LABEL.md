# Source label contract

The additive `cui_label.h` API complements the legacy `cui_label` plain text wrapper.
`cui_label_prepare` produces caller-owned display bytes and sorted nonoverlapping
color spans. `cui_label_source` copies those bytes into Core frame storage.
Initialize options to zero and provide `primary`. `has_secondary` adds exactly
one ASCII space even if either string is empty. Secondary text and its preceding
space use theme muted foreground. Matches override either foreground with theme
info (the semantic blue). `custom_color` changes primary foreground. A supplied
`color` is inert unless `custom_color` is true; zero initialization uses theme text.
Caller-selected error presentation uses `custom_color = true` and `color = theme.danger`.
Secondary text stays muted and matches override either foreground, including
matches that cross the primary/secondary separator. Masked bullets use the selected
base foreground uniformly and never emit secondary/highlight spans. Font size,
weight, italic, monospace and family are forwarded. With no size scope, line
height defaults to 20 logical pixels, matching the source's 1.25rem at its 16px
root size.

Both immediate Label routes accept [box text defaults](TYPOGRAPHY.md#share-size-and-color-with-a-box).
An inherited font size uses the measured natural line height unless the caller
sets one. Scoped color supplies the primary foreground and keeps the secondary
and highlight colors. `cui_label_prepare` uses explicit options and theme
values because it runs independently of any box.

The frozen `crates/component/src/label.rs:53-59,61-91,192-215` has no disabled or
error state flags; it accepts inherited Styled text color. Its website error
example (`website/component/label.md:231-233`) selects `theme.destructive` through
`.text_color(...)`. C's caller color option covers that presentation rather than
adding an invented validation/disabled API. Required/optional markers likewise
remain ordinary secondary text. `test_label_source` checks prepared spans and real
Core draw commands for default and caller error foregrounds, muted secondary text,
a Unicode highlight crossing the separator, alpha preservation, default theme font
and 20px line metrics, and masked display/semantic privacy with a custom color.

Matching uses Unicode 17.0.0 default, locale-independent lowercase, including
one-to-many mappings and contextual Greek final sigma. Full matching finds all
overlapping occurrences; prefix matching considers only the start. Empty matches
are inert. Matching performs no normalization or full case folding: sharp-s and
SS are distinct. Lowercase positions map back to original UTF-8 scalar boundaries,
so expanding mappings and byte-width changes cannot split a scalar or shift later
matches. This deliberately repairs the source implementation's reuse of lowercase
byte offsets and original search length, which can miscolor or split Unicode text.
A match covering part of an expanded lowercase scalar colors that whole scalar.

Masking emits one U+2022 bullet per Unicode scalar of the combined text, including
the separator. It emits no highlight spans, and neither draw paragraph nor optional
semantic name contains original bytes. Inputs remain owned by the caller; this API
is not a secret-storage or memory-erasure facility. Optional `semantic_id` creates
a label node; `control` sets Core controls and focus_target relations. Masked nodes
are marked secret. Applications set the controlled widget's `labelled_by` relation
when they need that reverse accessibility relation.

All input strings require strict UTF-8. Prepare rejects invalid arguments, overflow,
allocation failure and insufficient capacity without changing text, spans or the
result structure. Output buffers must not overlap each other or input strings.
The text output is length-delimited with no NUL terminator. Span capacity is bounded
by Core's 4096 span maximum. Renderer failures are returned; an allocation failure
inside Core after beginning an optional semantic box can leave an empty box.

Rendering now submits a complete colored text paragraph through Core, wraps at
its current-frame parent width, and stacks hard paragraphs and empty lines.
CRLF is one break; LF, CR, NEL, paragraph separator and the Core information
separators also start new paragraphs. U+2028 starts a visual line while preserving
the full original bidi paragraph for shaping. Spans crossing either explicit or
automatic line boundaries are clipped and rebased to each draw command's original
UTF-8 paragraph. Blank and trailing lines contribute their configured line height.
`no_wrap` disables automatic wrapping while retaining explicit line breaks.
Masking occurs before line layout, so original paragraph separators become bullets
and reveal neither source text nor original newline structure.

The frozen Label source uses StyledText from its pinned gpui-pre 0.3.8 dependency.
That measured layout chooses the definite current parent width when normal white
space is enabled. The additive Core paragraph API supplies that available-width
behavior without relying on previous-frame label bounds. The prior single-line
and hard-separator rejection restrictions are removed.

Core now uses the pinned measured wrapping candidates, including punctuation,
Unicode word ranges and fallback inside long tokens. Trailing spaces remain in
the preceding visual row. Unicode 17 graphemes and provider shaping clusters
are kept intact during fallback; this deliberately strengthens the source's
individual-glyph fallback. See [the wrapping contract](UNICODE_WRAP.md) for the
exact policy, resource limits and measurement-only host limitations.
`alignment` supports physical left (default), center and right, plus logical
Start and End per visual row,
using current-frame available width. See [the alignment contract](TEXT_ALIGNMENT.md).
Arbitrary GPUI style refinement remains incomplete. Root-relative rem scaling
must be supplied through line_height when the application's root size differs
from 16. The legacy wrapper remains unchanged.

The general `cui_text_paragraph_colored` Core API validates all UTF-8 and full-text
color spans before publication. Invalid input and conservative storage/element
preflight failures publish no layout. Per-draw clipped spans require bounded frame
storage during final layout; exhaustion empties the draw list under Core's usual
capacity-error contract. The pre-existing unwrapped contextual APIs retain their
validation rules. `test_contextual_wrap_source` covers paragraph-relative spans,
Unicode separators, empty lines, current-frame reflow, measurement identity and
preflight failures. With `CUI_TEST_WRAP_RENDERER` it additionally renders colored
wrapped text through the real software font renderer and verifies a copied draw
snapshot after frame invalidation.

## Inherit typography from the container

Ordinary and rich Labels inherit the current box's size, solid foreground,
family, weight, italic, monospace, tracking and line height. Rich Labels can
refine those defaults with their own presentation options and keep the
secondary and highlight colors. Set a nested box's fields explicitly to
restore regular weight or the natural line height.
[Scoped typography](TYPOGRAPHY.md#share-typography-with-a-box)

## Align a retained Label at its allocated width

Use `cui_bridge_label_configure_layout_v1` to wrap a retained C Label and align
each visual line. This example centers a heading in the width left by its
siblings. The bridge copies the configuration.

```c
const cui_bridge_label_layout_v1 layout = {
    .struct_size = sizeof layout,
    .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
    .alignment = CUI_BRIDGE_LABEL_ALIGN_CENTER_V1,
    .width = -1,
};
cui_bridge_status status = cui_bridge_label_configure_layout_v1(app, heading, &layout);
```

Set `width` to `-1` to grow, `0` to fit, or a positive logical width up to
4096. Use `CUI_BRIDGE_LABEL_ALIGN_START_V1` or `CUI_BRIDGE_LABEL_ALIGN_END_V1`
to follow each paragraph's reading direction. A blank line takes the
scoped line height. Use `CUI_BRIDGE_LABEL_NO_WRAP_V1` to keep hard breaks
while skipping automatic wrapping. Use `CUI_BRIDGE_LABEL_WRAP_ANYWHERE_V1`
to fill each row up to the last grapheme or shaped-cluster boundary that fits.
Choose one wrap flag, or leave both clear for word wrapping. With a growing
or fixed width, set `CUI_BRIDGE_LABEL_CLIP_V1` to clip paint to the Label's
bounds. Immediate C can choose the same policies with `cui_text_paragraph`.
Content-sized parents reserve the complete visual rows before positioning
following controls. To fit a fixed-height region, put the content in a scroll
viewport or use a [line-limited preview](#limit-a-wrapping-label-to-a-few-lines).
[Paragraph wrapping guide](TEXT.md#choose-how-a-paragraph-wraps) You can
combine the two flags for a fixed-width title that keeps its original lines.
A direct growing Label in a definite retained Row can share width with a growing
TextView or other supported panes. A fitting Label can also sit beside a growing
TextView. The Row measures the widest hard line using the current typography,
including letter spacing when the provider supports it. A text or font change
resizes the sibling on the same frame. [Shared row sizing](RESPONSIVE_LAYOUT.md#fill-the-remaining-width-beside-a-fixed-pane)

Put a Label above a height-filling TextView, DataTable or Sidebar in a
definite Column. The Column reserves the heading's current wrapped height
before assigning space to the workspace. An ordinary Label keeps its usual
word wrapping. For a paragraph Label, use a positive fixed width or give
a fitting or growing Label a definite positive inner Column width.
[Shared column sizing](RESPONSIVE_LAYOUT.md#fill-the-height-between-a-toolbar-and-a-status-bar)
A growing Label in a measured action Row also contributes its current
wrapped height. Plain and configured fitting Labels can share the width
left by measurable actions, editor fields, popup triggers and status items.
Shorter captions keep their natural width. Plain captions also preserve the
width needed by their longest word.
[Action row guide](RESPONSIVE_LAYOUT.md#fit-an-action-row-above-a-growing-workspace)
Group plain or fitting wrapping Labels in a content-sized Column to keep
a title and subtitle together beside an action. The Column keeps its
natural width when it fits and wraps both Labels on the same resize frame.
[Stacked text in an action Row](RESPONSIVE_LAYOUT.md#fit-a-stacked-header-or-footer-to-its-content)

Call on the owner thread between steps. Pass `NULL` to restore the default
text layout. Labels remain passive. The high-level language builders expose
the ordinary Label. [Runnable C workspace](../bindings/bridge/examples/responsive_workspace.c)

## Paint a retained heading with a gradient

Pass a copied gradient to `cui_bridge_label_set_text_gradient_v1`. This
example paints each visual line from blue to purple.

```c
const cui_bridge_text_gradient_v1 gradient = {
    .struct_size = sizeof gradient,
    .schema_version = CUI_BRIDGE_TEXT_GRADIENT_V1,
    .anchor = CUI_BRIDGE_TEXT_GRADIENT_LINE_V1,
    .stop_count = 2,
    .x1 = 1,
    .stops = {{0, 0x2457c5ff}, {1, 0x9a2d9bff}},
};
cui_bridge_status status = cui_bridge_label_set_text_gradient_v1(app, heading, &gradient);
```

`CUI_BRIDGE_TEXT_GRADIENT_BLOCK_V1` shares a single color field across all
the heading's lines, including blank lines. Use `.y1 = 1` with `.x1 = 0`
for a top-to-bottom gradient. Paint uses the selected Label width, wrapping,
clipping and alignment along with the inherited typography. A plain Label
with a gradient uses a fitting, left-aligned wrapping paragraph. Pass
`NULL` to return to solid text. The setting emits no events.

The copied paint record uses 96 bytes per configured Label. The native
SDL renderer supports the effect. If you step the retained app and render
its draw list yourself, use a [renderer that supports linear text paint](TEXT_GRADIENT.md#renderer-support).
[Runnable C workspace](../bindings/bridge/examples/responsive_workspace.c)

## Shorten a label to one line

Use `cui_text_ellipsis_v2` for a filename or title in a constrained row. This
example reserves 240 logical pixels and aligns text to the reading start.

```c
#include "cui/cui_text_overflow.h"

const cui_text_ellipsis_options_v2 preview = {
    .width = 240,
    .font_size = 16,
    .line_height = 24,
    .alignment = CUI_TEXT_ALIGN_START,
    .paint.color = theme.text,
};
(void)cui_text_ellipsis_v2(ui, cui_id_from(ui, "filename"),
                          cui_string("Workspace release notes and team review checklist.md"),
                          preview);
```

Use a positive fixed width or `-1` to grow into the available space. A zero
line height uses the font's measurement. The first hard line uses the
current width. Additional hard lines or horizontal overflow add a marker at
the preview's reading end. Start, End and the marker placement follow the
first paragraph's direction. U+2028 starts a new visual line in the same
paragraph, so an opening line of digits can inherit the direction of text
that follows. A paragraph break resets direction. The prefix ends at a
grapheme boundary. The prefix and marker shape separately. If the marker alone exceeds
the width, the line stays blank. The component copies the full UTF-8
accessible name along with the painted line and any gradient stops.
[Unicode paragraph direction](https://www.unicode.org/reports/tr9/tr9-51.html#P2)

In retained C, configure a growing or fixed Label and choose the same
alignment. Ellipsis reserves a single line in a definite Column. It clips
automatically and takes the scoped type settings and optional copied gradient.

```c
const cui_bridge_label_layout_v1 preview_layout = {
    .struct_size = sizeof preview_layout,
    .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
    .alignment = CUI_BRIDGE_LABEL_ALIGN_START_V1,
    .flags = CUI_BRIDGE_LABEL_ELLIPSIS_V1,
    .width = -1,
};
cui_bridge_status status =
    cui_bridge_label_configure_layout_v1(app, heading, &preview_layout);
```

Choose ellipsis, no auto-wrap or wrap anywhere as mutually exclusive
policies. High-level language bindings expose their ordinary Label builders.

## Limit a wrapping label to a few lines

Use `cui_text_clamp` for a summary that can wrap while keeping a card or
workspace header compact. The input width is the current definite width
in logical pixels. Call during a frame with the same width you use for the
card's content area.

```c
#include "cui/cui.h"

(void)cui_text_clamp(ui, cui_id_from(ui, "summary"),
    cui_string("Review shared access and ask the team to confirm the release notes."),
    (cui_text_clamp_options){
        .width = 240,
        .font_size = 16,
        .line_height = 24,
        .max_lines = 2,
        .alignment = CUI_TEXT_ALIGN_START,
        .paint.color = theme.text,
    });
```

Set `max_lines` between 1 and 64. Word wrapping is the default.
`CUI_TEXT_WRAP_ANYWHERE` can split long words at safe cluster boundaries.
Empty rows count toward the limit. If more rows follow, the final visible
row ends in an ellipsis at its reading edge. The component retains the
full accessible name. A marker that cannot fit leaves that row blank.
The final prefix and marker shape separately. If bounded measurement
cannot fit a prefix, the final row shows the marker alone. A gradient
can use the visible block or line as its anchor.

A retained C Label uses the same policy with the V2 layout record. For a
growing preview, mount it directly in a definite Column or in an ordinary
Row that resolves the Label's width. A positive `width` fixes the preview's
width. The Column can reserve the current preview height before it lays out
a filling viewport.

```c
const cui_bridge_label_layout_v2 summary_layout = {
    .struct_size = sizeof summary_layout,
    .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V2,
    .alignment = CUI_BRIDGE_LABEL_ALIGN_START_V1,
    .width = -1,
    .max_lines = 2,
};
cui_bridge_status status =
    cui_bridge_label_configure_layout_v2(app, summary, &summary_layout);
```

The retained Label uses scoped typography and optional gradient paint.
Use `NULL` to reset or a V1 record to choose another policy. The higher-level
language bindings expose the ordinary Label builder.

## Pinned Unicode provenance

Generated tables in `src/components/cui_label.c` derive from official Unicode 17:

- https://www.unicode.org/Public/17.0.0/ucd/UnicodeData.txt
  SHA256 `2e1efc1dcb59c575eedf5ccae60f95229f706ee6d031835247d843c11d96470c`
- https://www.unicode.org/Public/17.0.0/ucd/SpecialCasing.txt
  SHA256 `efc25faf19de21b92c1194c111c932e03d2a5eaf18194e33f1156e96de4c9588`
- Vendored `third_party/unicode/17.0.0/DerivedCoreProperties.txt`, pinned by its
  adjacent manifest, supplies Cased and Case_Ignorable properties.

Generation reads field 13 (simple lowercase mapping) from UnicodeData, overrides
with unconditional SpecialCasing lowercase mappings, and extracts the two sorted
property range sets. Final_Sigma is implemented contextually; language-dependent
Turkish, Azeri and Lithuanian conditions are excluded by default lowercasing.

The following notice applies to these generated Unicode data tables:

UNICODE LICENSE V3

COPYRIGHT AND PERMISSION NOTICE

Copyright © 1991-2026 Unicode, Inc.

NOTICE TO USER: Carefully read the following legal agreement. BY
DOWNLOADING, INSTALLING, COPYING OR OTHERWISE USING DATA FILES, AND/OR
SOFTWARE, YOU UNEQUIVOCALLY ACCEPT, AND AGREE TO BE BOUND BY, ALL OF THE
TERMS AND CONDITIONS OF THIS AGREEMENT. IF YOU DO NOT AGREE, DO NOT
DOWNLOAD, INSTALL, COPY, DISTRIBUTE OR USE THE DATA FILES OR SOFTWARE.

Permission is hereby granted, free of charge, to any person obtaining a
copy of data files and any associated documentation (the "Data Files") or
software and any associated documentation (the "Software") to deal in the
Data Files or Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, and/or sell
copies of the Data Files or Software, and to permit persons to whom the
Data Files or Software are furnished to do so, provided that either (a)
this copyright and permission notice appear with all copies of the Data
Files or Software, or (b) this copyright and permission notice appear in
associated Documentation.

THE DATA FILES AND SOFTWARE ARE PROVIDED "AS IS", WITHOUT WARRANTY OF ANY
KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT OF
THIRD PARTY RIGHTS.

IN NO EVENT SHALL THE COPYRIGHT HOLDER OR HOLDERS INCLUDED IN THIS NOTICE
BE LIABLE FOR ANY CLAIM, OR ANY SPECIAL INDIRECT OR CONSEQUENTIAL DAMAGES,
OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS,
WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION,
ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THE DATA
FILES OR SOFTWARE.

Except as contained in this notice, the name of a copyright holder shall
not be used in advertising or otherwise to promote the sale, use or other
dealings in these Data Files or Software without prior written
authorization of the copyright holder.
