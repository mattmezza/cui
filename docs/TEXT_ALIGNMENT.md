# Contextual paragraph text alignment

`cui_text_paragraph_colored_aligned` accepts physical Left, Center and Right, plus
logical Start and End. It accepts the same text, style,
wrapping and full-text color spans as `cui_text_paragraph_colored`, followed by a
`cui_text_align`. It reserves an available-width paragraph box and positions every
final visual row independently within that box. The width comes from this frame's
layout, including the parent's padding; it does not read previous-frame bounds.

Center uses half the remaining row width. Right uses all of it. An overflowing row
receives a negative center/right offset, as in the pinned source. Empty and trailing
lines retain their normal height without producing a text command. Left and
Right always use physical edges. Original
paragraph bytes, bidi context, selected byte ranges and intersected color spans
are unchanged. The resulting draw command bounds carry the final aligned origin,
so existing renderer, clip and copied-snapshot consumers receive that position.
No geometry session is retained or newly acquired for alignment itself.

`cui_label_options.alignment` forwards the same choice. Zero initialization keeps
the existing left/default path, including the legacy paragraph box sizing. Center
and the other explicit alignments expand the optional semantic wrapper to available width, so adding
a semantic ID does not change the text's alignment. Masked labels continue to
submit only bullet bytes, without highlight spans or original semantic names.

Retained C can opt a Label into the same per-row alignment, including reflow
when siblings take more or less space. A fixed or growing Label can clip its
text to its allocated bounds. [Retained Label layout](LABEL.md#align-a-retained-label-at-its-allocated-width)

## Align to the reading edge

Use logical Start in a width-constrained column when user text can begin in
either direction. End chooses the opposite edge.

```c
bool shown = cui_text_paragraph(ui, document, (cui_text_paragraph_options){
    .font_size = 16, .line_height = 24, .wrap = CUI_TEXT_WRAP_WORDS,
    .alignment = CUI_TEXT_ALIGN_START, .paint.color = theme.text,
});
```

Start uses the right edge for RTL paragraphs and the left edge for LTR
paragraphs. Core reads the first strong Unicode 17 character outside directional
isolates and defaults to LTR when there is none. Soft wraps and U+2028 share
the enclosing paragraph's direction. A hard paragraph break starts a new
direction decision. Use the physical Left or Right when the UI has an
explicit reading edge independent of the text.
[Unicode Bidirectional Algorithm, P2 and P3](https://www.unicode.org/reports/tr9/tr9-51.html#P2)

Start and End work with a C typography token and retained C Label layout.
The Theme gallery offers both in the mixed Arabic and English example, with
the corresponding option in the copyable C. High-level language builders
have yet to expose these options. Alignment places the row using the host's
measured advance. Glyph shaping still depends on the host.

The old paragraph API, ordinary `cui_text`, contextual line APIs and legacy Label
wrapper keep their existing behavior. Applications can still align whole boxes
through `cui_box`; text alignment is distinct because rows may have unequal widths.
Scrolling/clipping owners retain Core's existing sizing conventions; applications
that permit oversized scroll content should supply its intended inner width.

The physical alignment reference is frozen GPUI Kit commit
`87d10ae5e1299d1be18670a37570c5402f952e34`, `crates/component/src/label.rs:192-215`:
Label forwards its inherited Styled refinement to its containing div. The frozen
website documents `.text_center()` and `.text_right()` at
`website/component/label.md:36-49`; the actual story exercises both at
`crates/story/src/stories/label_story.rs:193-195`. Its pinned gpui-pre 0.3.8
StyledText renderer forwards `text_style.text_align` to wrapped line painting;
`src/text_system/line.rs:954-976,1000-1005` defines the signed row-width offset.
Start and End extend those physical choices with CUI's paragraph-direction
policy. Justification and platform pixel equivalence remain open.

`test_text_alignment_source` checks both physical and logical choices at changing current-frame
widths, wrapped and unwrapped unequal rows, hard breaks, blank/trailing lines,
padding, original RTL paragraphs and intersected spans, copied command lifetimes,
invalid alignment/UTF-8 rejection, capacity failure and next-frame recovery,
legacy origin preservation, secondary/highlight colors, and masked semantic Label
alignment. Logical cases include neutral text, nested and unmatched isolates,
directional marks and hard and soft breaks. Headless Chromium checks both
logical edges in the real WASM gradient preview at desktop and mobile widths.
