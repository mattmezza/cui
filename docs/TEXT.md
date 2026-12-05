# Styled text and font faces

`cui_text_ex` and `cui_measure_text_ex` take `cui_text_style` with nine named weights, independent italic and monospace flags and an application-defined `uint32_t family` ID. Family zero selects the default. Nonzero IDs identify separately registered families. `cui_text_ex` also accepts an optional logical line height. The older `cui_text`, `cui_text_with_line_height` and `cui_measure_text` APIs use regular text. The style reaches layout measurement and the native draw list. [Weight guide](TYPOGRAPHY.md#choose-a-font-weight)

Set `cui_config.measure_styled = cui_font_measure_styled` and `measure_user = font` when creating a context with a native `cui_font`. These native callbacks take `void *` and match the Core callback signatures directly; do not cast function pointers. If `measure_user` points to an application host struct, extract its font inside correctly typed wrappers; see the complete [typography example](TYPOGRAPHY.md). The renderer must use the same font object. The legacy `measure` callback remains available; if `measure_styled` is absent, layout uses that callback for every style. Native selection uses the exact family/style registration first, then that named family's registered regular face, then the default family's matching style, then the opened regular face. Measurement, font metrics, and drawing use the same selection. CUI does not synthesize bold, italic or monospace glyphs from a regular face.

Use `cui_font_register_style(font, style, path)` to open an actual family or variant face owned by the regular font. Registrations are keyed by family, weight, italic, and monospace. A nonzero family can register its regular style; the default family's regular face remains the one opened by `cui_font_open`. A failed path leaves the previous registration intact; replacing a variant or closing the regular font releases the owned face. `cui_font_set_style(font, style, variant)` borrows a face opened by the caller. Keep borrowed faces alive through every frame that uses them, then close them separately. Call `cui_text_metrics_changed(ui)` between frames after changing registrations so Clay remeasures cached text.

When the native gallery opens the known Noto Sans Regular path, it registers
available Noto Sans weights, Italic and Noto Sans Mono. A custom `--font` or
`CUI_FONT_PATH` selects the app's base family. App registrations supply its
variants, and missing variants follow the normal fallback chain.

`cui_measure_font_metrics(ui, size, style, &metrics)` queries the actual selected face's ascent, nonnegative descent and renderer line height in logical pixels. Set `cui_config.font_metrics = cui_font_get_metrics` with the same `measure_user = font` for the FreeType adapter. Custom hosts supply the optional `cui_font_metrics_fn` callback; it shares the measurement user pointer and receives the complete text style. A missing provider, invalid input or malformed callback result returns false and preserves the output. This API deliberately supplies no guessed baseline from string height. Line spacing can be smaller than ascent plus descent, and callers must account for leading when positioning inline content.

The native gallery and renderer swap examples register the provider. Core tests cover unavailable providers, style and fractional-size forwarding, live metric changes, invalid results and output preservation; native tests compare selected variants to their underlying faces and check metric scaling against measured line height. This is infrastructure for inline-object layout; it does not by itself implement TextView's mixed text/image flow or complete shaping-aware selection.

Use `cui_set_text_line_baseline_provider` after creating a context to describe
where its renderer paints the alphabetic baseline of a line. For the native
FreeType provider that uses `cui_font_measure_styled` and
`cui_font_get_metrics`, install `cui_font_text_line_baseline` with the same
`measure_user` font. The retained SDL bridge installs it automatically.

```c
cui_context *ui = cui_create(config);
if (ui)
    cui_set_text_line_baseline_provider(ui, cui_font_text_line_baseline);
```

A custom provider receives a borrowed, nonempty UTF-8 line and the exact
size, style and requested line height. Return the signed baseline offset
from the submitted line origin in logical pixels. Zero line height requests
natural spacing. The callback runs synchronously and must match the same
renderer and measurement provider used for the frame. It must not mutate
the context or retain the line. Return false when the offset is unavailable.
Set or clear the provider between frames. The public
`cui_measure_text_line_baseline` query leaves its output alone on failure.


For example, choose a stable application ID such as `7`, register its regular
face with `(cui_text_style){.family = 7}`, and register its bold face with
`(cui_text_style){.family = 7, .weight = CUI_TEXT_WEIGHT_BOLD}`. Pass those styles
to both measurement and drawing. Missing variants remain in the named family
when a regular face is registered; CUI does not synthesize variants. Family IDs
are opaque keys, not operating-system font names or automatic font discovery.
The native registry allocates sparse entries for registered IDs and supports the
full nonzero `uint32_t` range. Removing a family's regular registration leaves
its separately registered variants intact. Removing an absent style succeeds.
Native C can [select a collection face or named instance](TYPOGRAPHY.md#select-a-face-from-a-font-collection)
when the host supplies a font file or embedded data. On Linux the optional
[Fontconfig provider](TYPOGRAPHY.md#use-an-installed-system-font-on-linux) can
choose these source files by installed family name.

One caller-opened face can be borrowed by several registrations. Replacing or
removing a borrowed registration does not close that face, and closing the
registration owner leaves borrowed faces alive. Path registration opens an
independent owned face; replacement, removal, and owner close release it. Keep
borrowed faces alive while any measurement or draw can use them, and close them
once separately. Face operations remain confined to the UI thread. Never retain
an owned face pointer beyond its registration lifetime.

Core style interning includes family alongside size, line height, weight, italic,
and monospace, so equal text at equal size in different families has distinct
layout cache keys. After changing any registration, call
`cui_text_metrics_changed(ui)` between frames for every context using the font.
A custom styled measurement provider receives the family unchanged; a legacy
measurement provider may use one fallback face for all families. A custom
renderer or browser host must apply the same family mapping used for measurement.
Zero-initialized styles keep default-family behavior; rebuild consumers after
changing public headers because the style structure has gained a member.

`tests/integration/test_text.c` compares actual proportional and monospace faces
across measurement, font metrics, glyph raster coverage, core layout, fallback,
registration failure, replacement, aliases, and owned/borrowed close lifetimes.
Set `CUI_TEST_FONT` and `CUI_TEST_FAMILY_FONT` to distinct font files when system
fixtures are unavailable. The test returns 77 when no fixture pair is found.


The native integration test also configures Core through wrappers whose shared
user pointer is a host struct containing the font. It checks styled family
forwarding against actual layout/raster output and routes the Core font-metrics
query through that same host. A wrapper's first parameter must remain `void *`;
a function taking `cui_font *` directly is a different C function-pointer type,
even though object pointers can be converted inside the wrapper.

`cui_text`, `cui_text_with_line_height`, and `cui_text_ex` all word-wrap to the
available width of their layout parent. Give the parent a constrained width
(for example, `(cui_box){.width = 240, .fixed_width = true}`) to lay out a
paragraph; a content-sized parent has no narrower width to wrap against. Explicit
line height and font style do not change wrapping. `cui_text_line` preserves a
caller-laid-out line and may overflow its parent, so use a clipping ancestor
when overflow must remain hidden. For strict UTF-8 paragraphs with explicit hard
breaks and optional color spans, `cui_text_paragraph_colored` selects word wrapping
with its `wrap` argument.

## Choose how a paragraph wraps

Use `cui_text_paragraph` for word wrapping, explicit breaks only, or
wrapping at any grapheme or shaped-cluster boundary. This example wraps a
long reference in a narrow pane without inserting a hyphen or changing the
display text.

```c
cui_begin_box(ui, cui_id_from(ui, "reference"), (cui_box){.width = 148, .clip = true});
bool shown = cui_text_paragraph(ui, cui_string("Delivery ref shipment-2026-1202"),
    (cui_text_paragraph_options){
        .font_size = 16,
        .line_height = 22,
        .wrap = CUI_TEXT_WRAP_ANYWHERE,
        .paint.color = {28, 35, 48, 255},
    });
cui_end_box(ui);
```

- `CUI_TEXT_WRAP_WORDS` is the zero-initialized policy. It prefers word breaks
  and checks the word again at the start of the next line. A word that still
  exceeds the width breaks at a grapheme or shaped-cluster boundary.
- `CUI_TEXT_WRAP_NONE` keeps explicit breaks and blank lines. Clip the parent
  if an unwrapped row can overflow.
- `CUI_TEXT_WRAP_ANYWHERE` fills each row before breaking, including inside
  words. Graphemes and clusters reported by the font provider stay intact.
  An individual cluster can still overflow a very narrow pane.

Place the paragraph in a width-constrained column. In a row, give the
paragraph its own column with an allocated width. Line choices and alignment
use that column's inner width in the current frame. The options also accept
a font style, physical or logical line alignment, and solid ink with optional
original-byte color spans or a glyph gradient. CUI copies the submitted text
and paint data. Check `shown` and the normal end-of-frame error status.
[Wrapping contract](UNICODE_WRAP.md) · [Text alignment](TEXT_ALIGNMENT.md) · [Gradient text](TEXT_GRADIENT.md)

## Keep rendering when a glyph is missing

With native bidi text enabled, CUI tries the primary face and its registered
fallbacks in order for each script and direction run. If none covers a run
completely, the default policy reports `CUI_TEXT_LAYOUT_MISSING_GLYPH`.
Measurement and rendering of that text can fail.

An app that displays user text can opt into placeholders on its root font
before creating the context and renderer. Use this same font for layout and
paint.

```c
cui_font *font = cui_font_open(font_path);
if (!font)
    return false;
if (!cui_font_set_missing_glyph_policy(font, CUI_FONT_MISSING_GLYPH_PLACEHOLDER)) {
    cui_font_close(font);
    return false;
}
```

The app still gets its first complete registered fallback. In an uncovered run,
the primary face's supported glyphs stay visible and its glyph zero
(`.notdef`) stands in for missing coverage. Its appearance and advance come
from the font. The original UTF-8 bytes and cluster offsets stay available to
selection and hit testing. Register fallbacks to supply the actual glyphs.

Use `CUI_FONT_MISSING_GLYPH_ERROR` to restore strict handling. Change policy
between frames and call `cui_text_metrics_changed(ui)` on each context that
uses the font. Existing layout snapshots keep their resolved shape. Builds
without bidi reject the policy setter and keep legacy rendering. Invalid
text, failed font loads and other render errors still propagate.

Software and the SDL software host have headless coverage for contextual
text with placeholders. Retained apps can use the same policy from C, Python,
JavaScript, TypeScript, Go or Rust. The bridge invalidates text metrics after
changing the policy or registering fallbacks. WASM Canvas uses browser font
stacks. [Binding setup](BINDING_BUILDERS.md#keep-native-frames-rendering-with-missing-glyphs) ·
[Font fallback](BIDI_SHAPING.md#explicit-caller-registered-font-fallback)

## Embed fonts in a native executable

`cui_font_open_memory(const void *data, size_t size)` opens the first face in
an in-memory font using the native `cui_text` adapter. It performs no font file
I/O and does not copy the bytes. This supports fonts compiled directly into
an executable, with no font files to install beside it.

For example, generate a C header from a font you have permission to redistribute:

```sh
python3 - <<'PYFONT'
from pathlib import Path
font = Path("assets/App-Regular.ttf").read_bytes()
with Path("app_font.h").open("w") as out:
    out.write("static const unsigned char app_font[] = {\n")
    for start in range(0, len(font), 16):
        out.write(",".join(str(b) for b in font[start:start + 16]) + ",\n")
    out.write("};\n")
PYFONT
```

Include the generated header in one C source file:

```c
#include "cui/cui_text.h"
#include "app_font.h"

/* During application initialization: */
cui_font *font = cui_font_open_memory(app_font, sizeof app_font);
if (!font) {
    /* Report initialization failure. */
    return 1;
}
/* Use font for native measurement and rendering as with cui_font_open(). */
/* After destroying the UI and any retained text layouts: */
cui_font_close(font);
```

The buffer is borrowed and must stay immutable and valid until the actual face
is released. A layout can retain a face after `cui_font_close`, so a dynamically
allocated buffer must also outlive those layouts. A `static const` array stays
valid for the entire process and needs no separate cleanup. NULL, zero-length,
oversized, or invalid font data returns NULL.

Embed bold, italic, and fallback fonts as separate arrays, open each with
`cui_font_open_memory`, and register their handles with `cui_font_set_style` or
`cui_font_set_fallbacks`. These registrations borrow handles; keep the faces
alive while registered and close them separately after use. File-based and
memory-based faces can be mixed.

Embedding increases executable size; large multilingual fallback sets may be
better shipped separately. Check each font's redistribution and embedding
license. Embedding assets is independent of static linking: link CUI and its
native dependencies statically as well if your distribution requires that.
This API concerns native fonts; browser font loading continues to use the web host.

## Native variable fonts

Load a fixed instance of an OpenType variable font with
`cui_font_open_with_axes` or `cui_font_open_memory_with_axes`. Owned style
registration also accepts axes. This path uses the native adapter's FreeType
2.9 or later and its existing HarfBuzz dependency. The versioned retained
C entry point is available on SDL.
[Native and retained examples](TYPOGRAPHY.md#register-a-variable-font-once-per-style)

Use `cui_font_register_weight_variants` for a family that uses several weights
from one variable file. It installs one fixed face per requested named weight,
using the numeric `wght` coordinate and any axes shared by the group. Opening
all faces succeeds before any existing slot is replaced. The matching
`cui_font_register_memory_weight_variants` owns the opened faces and borrows
the immutable bytes, including while a shaped layout retains a face after
replacement or close. Refresh affected contexts with `cui_text_metrics_changed`
between frames. [Set up regular and condensed families](TYPOGRAPHY.md#use-a-regular-and-condensed-family-in-c)

## Native letter spacing

See [Letter spacing](LETTER_SPACING.md) for the opt-in cluster tracking API,
provider capability checks, ABI rebuild requirement, negative-spacing policy,
and renderer and binding limits. Native software, SDL_Renderer, SDL_GPU and
Sokol GLCORE support tracking with the Bidi provider. Canvas tracking remains open.
