# Empty source composition

Audited against frozen GPUI Kit source commit
`87d10ae5e1299d1be18670a37570c5402f952e34`,
`crates/component/src/empty.rs`, including every constructor, setter, renderer,
media variant, parent-child implementation and test.

`cui_empty_ex` composes optional header, optional content, and appended children.
Header independently accepts optional media, title and description. The order is
always media, title, description, content, appended children. Assigning another
slot pointer replaces only that slot. A non-null empty slot retains its container;
a null pointer omits it. All pointers are borrowed for the synchronous call.
Each slot accepts text followed by arbitrary application children; use a callback
for multiple custom children, icon/image/avatar compositions, rows and controls.
Native buttons retain their standard pointer, keyboard, focus and disabled rules.
Callbacks receive a temporary theme carrying their slot's font size and foreground;
do not retain its pointer. Child IDs must be stable and distinct from the internal
IDs derived from the root ID.

Source defaults use an explicit 16 pixel rem, overridable independently of theme
font size. Root grows in both axes, centers children, uses 24 pixel padding and
16 pixel gap. Header and content grow to available width with a 24rem cap and
8/10 pixel gaps. Title uses medium 14 pixel text; description uses muted 14 pixel
text with 22.75 pixel line spacing. Media is an intrinsic column; icon variant is
a centered 32 pixel muted square with large theme radius and 16 pixel inherited
font. An additional 8 pixel media bottom space is represented by an empty spacer
plus the header gap, keeping the normal media-to-title distance at 16 pixels.

The root has **no background and no visible border**. Source sets a dashed border
style/color but no border width. The plain `cui_empty` draws its themed border
and uses a fitting or explicit width.

Call `cui_empty_default_style`, change desired fields, then attach the resulting
style to a root/header/slot. This is independent style replacement with all values
explicit, rather than a CSS cascade. Dimensions of -1 request growth; zero fits
unless fixed flags request an explicit zero. Other negative/nonfinite metrics,
invalid media variants and malformed nonempty spans reject before any callback,
layout or semantic mutation. Callbacks themselves must emit balanced layout and
valid controls; their application side effects cannot be rolled back.

## Share typography with an empty state

Set text defaults on the enclosing box to share family, weight, size, line
height and ink with both variants of Empty. Composed slots center each
wrapped line by default. Set the slot's `box.align_x` to `CUI_ALIGN_START`
or `CUI_ALIGN_END` for physical left or right alignment. A complete slot
style supplies its own face, size, spacing and color. Authored root and
header foregrounds still supply the fallback ink for their ordinary slots.
Run the Empty gallery with **Larger type** to try the same composition at
several widths.

```c
cui_begin_box(ui, 0, (cui_box){.width = 320, .height = 280});
cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
    .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
    .font_size = 20,
    .line_height = 28,
});
const cui_empty_slot title = {.text = cui_string("No activity yet")};
const cui_empty_slot detail = {.text = cui_string("Updates appear after you share the project.")};
const cui_empty_header header = {.title = &title, .description = &detail};
cui_empty_ex(ui, panel_id, &theme, (cui_empty_options){
    .header = &header,
    .accessible_name = title.text,
});
cui_end_box(ui);
```

## Fit a retained empty state beside workspace content

`CUI_BRIDGE_EMPTY_VIEW` uses the plain Empty and inherits the typography of
its Row or Column. Use `cui_bridge_set_visual_size` with a positive width for
a fixed card, `0` to fit the copy and padding, or `-1` to fill a definite
Column or share a definite Row. Use `0` for the height so the copy can wrap.

For an empty state with a separate Retry action, put the card and Button in
a definite Row. Place that Row and the filling document before the footer in
the workspace Column.

```c
cui_bridge_set_visual_size(app, retry_row, -1, 0);
cui_bridge_set_gap(app, retry_row, 8);
cui_bridge_set_visual_size(app, empty_card, -1, 0);
cui_bridge_set_visual_size(app, document, -1, -1);
```

The Row reserves the Button's current width and shares the rest with the
card. The workspace accounts for the wrapped title and description before
sizing the document on the same frame. A definite zero allocation omits
the grown card for that frame. If the width is unresolved, the card fits
its text. [Responsive retained Rows](RESPONSIVE_LAYOUT.md#fill-the-remaining-width-beside-a-fixed-pane)

Visible borders use solid paint. Root XL radius maps to the theme's large
radius. General style refinements, including flex-wrap, text decoration and
inheritance into arbitrary custom children, remain open in the source comparison.

`tests/unit/test_empty_source.c` checks ordering, optional omissions, replacement,
24rem bounds, default paint/metrics, Unicode narrow wrapping, native keyboard and
pointer actions, disabled actions and invalid preflight atomicity. The test is registered in CMake and the standalone distribution includes this API.
