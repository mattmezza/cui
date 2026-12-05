# Typography controls

`cui_text_ex` combines a logical pixel font size, an optional logical line height,
a color, and `cui_text_style`. Styles offer nine named weights from Thin to
Black, independent italic and monospace flags, and an explicit family ID.
Use `cui_text_line` for unwrapped text with the same controls. The basic
`cui_text` API uses the default family's regular face and its measured height.
Font size and line height are independent: use the selected face's actual font
metrics when alignment requires its ascent, descent, or leading.

For reusable application styles, use the shipped header-only
[`cui_typography_roles` and `cui_typography_token` helpers](TYPOGRAPHY_TOKENS.md).
They resolve caller-owned body, heading and code defaults into a copy that can be
overridden locally; they do not mutate the theme or a global current style:

```c
#include "cui/cui_typography.h"

cui_typography_token title;
if (cui_typography_resolve(&roles, CUI_TYPOGRAPHY_HEADING, &title)) {
    title.align = CUI_TEXT_ALIGN_CENTER;
    bool submitted = cui_typography_text(ui, cui_string("Workspace"), title, ink);
    (void)submitted; /* Handle failure and end-frame diagnostics in the host. */
}
```

Here `roles` and `ink` are application-owned values; call inside an active frame.
Resolution validates only the selected role and preserves output on failure.
See the token guide for a full role initializer, color spans, exact native-face
registration, and wide/narrow composed tests. Use `cui_typography_text_painted`
for [linear gradient glyph paint](TEXT_GRADIENT.md) on supported renderers.
Tokens can carry cluster tracking on supported providers and select a
registered native variable-font instance by its style key. [Tracking in tokens](TYPOGRAPHY_TOKENS.md#add-tracking-to-a-typography-role)

## Choose a font weight

| Standard weight | C constant |
| --- | --- |
| 100 Thin | `CUI_TEXT_WEIGHT_THIN` |
| 200 Extra Light | `CUI_TEXT_WEIGHT_EXTRA_LIGHT` |
| 300 Light | `CUI_TEXT_WEIGHT_LIGHT` |
| 400 Regular | `CUI_TEXT_WEIGHT_NORMAL` |
| 500 Medium | `CUI_TEXT_WEIGHT_MEDIUM` |
| 600 Semibold | `CUI_TEXT_WEIGHT_SEMIBOLD` |
| 700 Bold | `CUI_TEXT_WEIGHT_BOLD` |
| 800 Extra Bold | `CUI_TEXT_WEIGHT_EXTRA_BOLD` |
| 900 Black | `CUI_TEXT_WEIGHT_BLACK` |

Use the named constant in `cui_text_style.weight`. The original enum IDs
retain their meaning. Use `cui_text_weight_number` for numeric comparisons and
CSS output. It returns zero for an invalid ID.

```c
/* During host setup, with the same font used by measurement and drawing. */
cui_text_style display = {.family = 12, .weight = CUI_TEXT_WEIGHT_BLACK};
bool loaded = cui_font_register_style(font, display, "fonts/Inter-Black.ttf");
/* After a successful registration on an existing context, between frames. */
if (loaded)
    cui_text_metrics_changed(ui);
/* During frame submission. */
cui_text_ex(ui, cui_string("Workspace overview"), 32, theme.text, 38, display);
```

Native rendering selects the registered face for the requested family, weight,
italic and monospace combination. Register actual font files for the variants
your app uses. For a missing variant, CUI applies the existing family fallback
chain. Retained C uses the matching `CUI_BRIDGE_FONT_WEIGHT_*` constants in
`cui_bridge_set_text_defaults_v2` and `cui_bridge_register_font_face_v1`.
Use a matching library build when requesting an added weight.

The standard WASM Theme gallery uses the corresponding CSS weight for both
measurement and paint. Its appearance follows the browser's available font
faces. The opt-in shaped build uses the weights and italic faces supplied
with your font bundle. [Build the shaped gallery](TYPOGRAPHY_ROADMAP.md#shared-shaper-in-wasm)
A distinct family ID can select an actual condensed face for a portion of a UI.
The retained release queue uses this pattern with its own size and line height.
[Condensed Table example](TABLE.md#use-a-condensed-face-in-a-retained-table)
[DataTable typography](TABLE.md#share-typography-with-a-datatable)
[DescriptionList typography](DESCRIPTION_LIST.md#fit-project-details-to-a-pane)
[Settings typography](SETTINGS.md#set-typography-for-the-preferences-pane)
[Tree typography](TREE.md#fit-the-file-tree-to-its-pane)
[Native face fallback](TEXT.md)

## Register a variable font once per style

Use the same variable font file for several text styles. Each registration
opens an independent instance with the requested OpenType axis coordinates.
Here, a single family gets a normal body face and a tighter display face.

```c
#include "cui/cui_text.h"

bool install_workspace_type(cui_font *font, cui_context *ui, const char *path) {
    const cui_text_style body = {.family = 12};
    const cui_text_style heading = {.family = 12, .weight = CUI_TEXT_WEIGHT_EXTRA_BOLD};
    const cui_font_axis axes[] = {
        {CUI_FONT_AXIS_TAG('w', 'g', 'h', 't'), 810},
        {CUI_FONT_AXIS_TAG('w', 'd', 't', 'h'), 85},
    };
    if (!cui_font_register_style(font, body, path))
        return false;
    bool ok = cui_font_register_style_with_axes(font, heading, path, axes,
                                                sizeof axes / sizeof axes[0]);
    /* The body registration succeeded even if the heading failed. */
    cui_text_metrics_changed(ui);
    return ok;
}
```

Choose a file whose `wght` and `wdth` ranges include these values. The named
C weight selects the style slot. The axis value selects the actual weight
in that file. Omitted axes use the font's defaults. Use a second family ID
when a regular and a condensed face need the same weight, italic and
monospace settings. Assign these IDs in text styles, typography tokens or
box defaults.

For a root face, use `cui_font_open_with_axes` or
`cui_font_open_memory_with_axes`. Embedded bytes follow the existing
memory font lifetime. Keep the same font owner for measurement and paint.
Replace a face between frames and call `cui_text_metrics_changed` on
each context using it. A previously captured native layout retains the
instance it shaped with and can still be painted. For each registration, a
missing axis tag, duplicate tag, nonfinite value, out-of-range value,
unsupported font or failed open leaves the previous face installed.
At most 32 axes are supported per instance.

Use a matching italic file when copying an italic style from the shaped
Theme preview into a native app. Register the same weight as the snippet.

```c
const cui_text_style emphasis = {.weight = CUI_TEXT_WEIGHT_BOLD, .italic = true};
const cui_font_axis axis = {
    CUI_FONT_AXIS_TAG('w', 'g', 'h', 't'), (float)cui_text_weight_number(emphasis.weight)
};
bool installed = cui_font_register_style_with_axes(font, emphasis, "fonts/italic.ttf", &axis, 1);
/* For a fixed-weight italic font, use cui_font_register_style instead. */
```

### Use a variable font in retained C

SDL apps can load the same display face in one call. Include
`cui/cui_bridge.h` for the bridge and `cui/cui_text.h` for the tag macro.

```c
const cui_bridge_font_axis_v1 heading_axes[] = {
    {CUI_FONT_AXIS_TAG('w', 'g', 'h', 't'), 810},
    {CUI_FONT_AXIS_TAG('w', 'd', 't', 'h'), 85},
};
cui_bridge_status loaded = cui_bridge_register_font_face_with_axes_v1(
    app, 12, CUI_BRIDGE_FONT_WEIGHT_EXTRA_BOLD, 0, 0, "fonts/Workspace-Variable.ttf",
    heading_axes, sizeof heading_axes / sizeof heading_axes[0]);
```

Use family 12 and `CUI_BRIDGE_FONT_WEIGHT_EXTRA_BOLD` on the containing
Row or Column. Check `loaded` before using the face. The bridge refreshes
metrics on success. Its 64-slot limit applies to both static and variable
registrations together. Axis coordinates are fixed for the lifetime of the
face. Per-draw variation, browser variation controls and high-level
language wrappers remain open.
[Scoped retained typography](#share-defaults-in-a-retained-ui)

The native text adapter uses FreeType to select the design instance before
constructing its HarfBuzz shaper. It then uses that instance for shaping and
rasterization. [FreeType variation API](https://freetype.org/freetype2/docs/reference/ft2-multiple_masters.html) · [HarfBuzz FreeType integration](https://harfbuzz.github.io/integration-freetype.html)

## Select a face from a font collection

Use `cui_font_open_face` to open an explicit face in a TTC or OTC file.
Collection indices start at zero. The named instance index starts at one.
Pass zero for the selected face's default coordinates. Indices come from
the font package or a host font resolver. The existing open and registration
APIs still select face zero and default coordinates.
[FreeType face selection](https://freetype.org/freetype2/docs/reference/ft2-face_creation.html)

To use the second face as a monospace style with the same native measurement
and paint provider, register it under your application's code family.

```c
#include "cui/cui_text.h"

const cui_text_style code = {.family = 7, .monospace = true};
const cui_font_face_index source = {.collection_index = 1};
if (cui_font_register_style_face(font, code, "fonts/Workspace.ttc", source, NULL, 0))
    cui_text_metrics_changed(ui);
```

Use `cui_font_open_memory_face` for embedded collections. Keep the bytes
alive until the face and any layouts retaining it are released. Supplying
explicit axis coordinates overrides those axes in the selected instance.
Other axes retain that instance's coordinates.

In retained SDL C, call `cui_bridge_register_font_face_with_axes_v2` with
the same collection index and named instance. For the second face with
default coordinates, the equivalent setup is:

```c
#include "cui/cui_bridge.h"

cui_bridge_status loaded = cui_bridge_register_font_face_with_axes_v2(
    app, 7, CUI_BRIDGE_FONT_WEIGHT_NORMAL, 0, 1,
    "fonts/Workspace.ttc", 1, 0, NULL, 0);
```

A failed registration leaves the current face in its style slot. The SDL
bridge owns the newly opened face, refreshes metrics on success and keeps its
existing 64-slot limit. Use collection and named-instance selection from
native C. High-level language helpers remain open.

## Use an installed system font on Linux

Enable the optional Fontconfig provider to resolve installed family names,
including the system's `sans-serif`, `serif` and `monospace` aliases.
Build with the FreeType, HarfBuzz and Fontconfig development packages
available to `pkg-config`.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_FONTCONFIG=ON
cmake --build build --target cui_system_fonts
```

Link `cui_system_fonts` in CMake, or use
`pkg-config --cflags --libs --static cui-system-fonts` with an installation
that includes the adapter. From the extracted native source bundle, use
`make CUI_BUILD_FONTCONFIG=1` to build and link the same provider.

Set up a resolver once, select faces, and assign the faces to your application's
own family IDs. This example installs the system monospace face as a code style
in the font used by your native renderer.

```c
#include "cui/cui_system_fonts.h"

bool install_code_face(cui_font *font, cui_context *ui) {
    const cui_text_style code = {.family = 7, .monospace = true};
    cui_system_fonts *fonts = cui_system_fonts_create();
    if (!fonts)
        return false;
    cui_system_font_match *match = cui_system_fonts_match(
        fonts, (cui_system_font_request){
            .family = "monospace",
            .style = code,
            .policy = CUI_SYSTEM_FONT_ALLOW_SUBSTITUTION,
        });
    cui_system_fonts_destroy(fonts);
    const bool installed = cui_system_font_register(match, font, code);
    cui_system_font_match_destroy(match);
    if (installed)
        cui_text_metrics_changed(ui);
    return installed;
}
```

With `CUI_SYSTEM_FONT_REQUIRE_FAMILY` (the default), the resolver chooses
the closest style within the installed family. Use
`CUI_SYSTEM_FONT_ALLOW_SUBSTITUTION` for generic aliases and fallback
families. An explicit `weight` from 1 to 1000 or a positive `width_percent`
asks Fontconfig for the closest supported numeric weight or stretch.
Resolution carries through any selected collection index, named instance
and variation coordinates. For exact design coordinates, open the font
file directly with the [collection and axis APIs](#select-a-face-from-a-font-collection).
CUI uses the selected face and coordinates for shaping and painting.
The same explicit glyph fallback settings still apply.

Open a matched source as an independent root with `cui_system_font_open`.
For retained SDL C, get the borrowed path, indices and axes with
`cui_system_font_match_source` and pass them to
`cui_bridge_register_font_face_with_axes_v2`. Copy each axis tag and value
into a `cui_bridge_font_axis_v1` array. Retain the match through that call.
Opened faces and style registrations have independent lifetimes. A matched
file can still fail to open, for example if it was removed after lookup.
A failed style registration preserves the old face. Recreate the resolver
to see Fontconfig configuration or installed-font changes.
[Fontconfig reference](https://fontconfig.pages.freedesktop.org/fontconfig/fontconfig-devel/)

System lookup is available in native C on Linux. macOS, Windows, browser
and high-level language lookup remain open.

## Share size and color with a box

In immediate C, set text defaults on an open box to share a font size and solid
foreground with its descendants. This example aligns an icon and label and
gives them matching 28-pixel styles.

```c
#include "cui/cui_components.h"
#include "cui/cui_icon.h"

void sync_label(cui_context *ui, const cui_theme *theme) {
    cui_begin_box(ui, cui_id_from(ui, "sync-row"),
                  (cui_box){.row = true, .align_y = CUI_ALIGN_CENTER, .gap = 8});
    cui_set_text_defaults(ui, (cui_text_defaults){
        .font_size = 28, .custom_color = true, .color = theme->info});
    cui_icon_named(ui, cui_id_from(ui, "sync-icon"), theme, cui_string("check"),
                   (cui_icon_options){0});
    cui_label(ui, theme, cui_string("Sync complete"));
    cui_end_box(ui);
}
```

Icons use the scoped size and tint as fallbacks. Labels including
`cui_label_source` pick up both defaults. Rich labels use a natural line height
when inheriting size and keep their highlight and secondary colors. Plain typed
Kbd hints use both defaults. Keycap and literal hints keep their own styles.
A Spinner uses the scoped tint and keeps its configured size. Component-specific
explicit values override the defaults.
Command applies the size to its search field, result rows and headings.
The foreground applies to query text and ordinary item labels.
[Command example](COMMAND.md#inherit-size-and-foreground-from-the-containing-box)

For nested boxes, a zero font size or `custom_color = false` inherits the
corresponding field from the enclosing box. Setting defaults again replaces
the current box's refinements. Core copies the values during submission,
including for nested absolute boxes and portals, and closing the box restores
the surrounding defaults. Use `cui_get_text_defaults` to opt a custom component
into the same behavior. The setter accepts finite logical sizes from 0 to 4096.
Explicit `cui_text` calls take their arguments directly.

## Share typography with a box

Use `cui_set_text_defaults_v2` to set a font family, weight, italic or
monospace mode, letter spacing, or line height on the same scope. Include
each field you set in `fields`. This allows a child box to override weight
while inheriting family and line height from its parent.

```c
cui_begin_box(ui, heading_id, (cui_box){.width = -1, .gap = 8});
bool styled = cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
    .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
              CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
    .style = {.family = heading_family, .weight = CUI_TEXT_WEIGHT_SEMIBOLD},
    .font_size = 24, .line_height = 32
});
(void)styled;
cui_label(ui, &theme, cui_string("Recent projects"));

cui_begin_box(ui, note_id, (cui_box){.width = -1});
bool regular = cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
    .fields = CUI_TEXT_DEFAULT_WEIGHT,
    .style = {.weight = CUI_TEXT_WEIGHT_NORMAL}
});
(void)regular;
cui_label(ui, &theme, cui_string("Updated just now"));
cui_end_box(ui);
cui_end_box(ui);
```

Register `heading_family` with the host font provider before the frame.
Check the setter's result when constructing a scope from application input.
Family zero selects the default family. A listed zero font size restores
the component's default size. A listed zero line height selects the natural
height. A listed false italic or monospace value resets that style. The
setter copies the values and replaces this box's refinements. An omitted
field inherits from the parent, and an empty descriptor restores the parent.
Use the older size-and-color setter to change just those two properties
without discarding other style refinements on the same box.

Both Label APIs, plain typed Kbd hints, integrated single-line Input, Styled
Textarea, single-line Input Group, NumberInput and Command use the full scope. Rich Label
options override the corresponding inherited defaults when they supply
nonzero size, line height, family, weight or tracking, or enable italic or
monospace. For a local reset to regular or natural style, use a nested scope.
A rich label keeps its secondary and highlight colors. Nonzero tracking
requires a provider with the letter-spacing capability. Independently
painted gradients use the explicit text paint APIs. Input and Textarea resolve
their component sizes before applying a scope to edit geometry.
[Input](INPUT.md#use-the-boxs-typography) ·
[Textarea](TEXTAREA.md#share-a-writing-style-with-the-containing-box) ·
[Input Group](FORMS.md#share-typography-across-the-field-and-addons) ·
[NumberInput](NUMERIC.md#share-typography-with-a-quantity-field) ·
[Command](COMMAND.md#inherit-size-and-foreground-from-the-containing-box)

[Stepper](STEPPER_NAVIGATION.md#share-typography-with-step-captions) applies the
scope to captions and status text in immediate and retained C. Wrapped lanes
use those metrics for their current width.

Built-in Button labels and text adornments use the same face for measuring,
ellipsizing and painting. ButtonGroup segments and dialog action Buttons use
the same typography, with their own variant colors.
[Button scope example](BUTTON.md#share-typography-with-the-surrounding-ui)

Checkbox, Switch, Toggle and Radio use the box's typography for their
built-in labels. RadioGroup descriptions also inherit the face and line
height. Named control sizes set label size, while state colors come from
the control. A styled Toggle can grow to fit a wrapped label.
[Choice scope example](CONTROLS.md#share-typography-across-choice-controls)

Dock uses the scope for plain titles across the tab strip and single-panel
headers. Shortened single-panel labels keep their full accessible names.
[Dock title example](DOCK.md#share-typography-with-panel-titles)

Built-in List, Select, Combobox and flat Menu rows use the box's typography.
Select and Menu triggers and multi-selection chips share the face and line
height. An open popup recomputes how many rows fit from the current viewport.
[Picker typography](CHOICE.md#share-typography-with-built-in-option-labels)

TextView inherits the font face and lets its theme-based style inherit size,
line height and ordinary foreground. Markdown and HTML still apply markup
styles. Immediate and retained C can set a separate monospace family for
inline code and code blocks. TextView uses the resolved family's glyph
advances for selection and hit testing. A scrollable TextView with line
anchoring also preserves its reading position across font and line-height changes.
[TextView reading position](TEXT_VIEW.md#keep-the-current-line-visible-as-text-reflows)
[TextView reading pane](TEXT_VIEW.md#apply-typography-to-a-reading-pane)

Message's built-in slots use the containing box's font and line height.
Bubble sizing measures the same face that paints, and metadata and filled
bubbles retain their semantic colors.
[Conversation example](MESSAGE.md#share-typography-across-a-conversation)

Alert and Bubble inherit face, font size and line height for their built-in
text and use the severity foreground.
[Status message example](ALERT_BUBBLE_GUIDE.md#share-typography-with-status-messages)

Composed Dialog and AlertDialog use this scope for their built-in Title and
Description. Explicit slot size and foreground take precedence. AUTO
layout updates before placement when the copy wraps.
[Composed dialog typography](DIALOG_COMPOSITION.md#share-typography-with-a-composed-dialog)

The built-in captions in Styled Sheet and the simpler Styled surfaces reflow
at the current panel width when typography is scoped. Close has a separate
lane. [Responsive Sheet heading](SURFACES.md#reflow-a-sheet-heading-with-scoped-typography)

Form labels, required marks, help and validation use the current face and line
height. Form keeps its role colors and sizes the supporting copy relative to
the scoped base size.
[Responsive form example](FORMS.md#reflow-a-form-and-share-its-typography)

Calendar and the calendar inside a Styled DatePicker use the box's typography.
Labels fit their day cells and heading lanes while preserving the date targets.
[Calendar typography](CALENDAR_PRESENTATION.md#share-typography-with-a-calendar-or-picker-popup)

[Letter spacing](LETTER_SPACING.md) · [Gradient text](TEXT_GRADIENT.md)

The Theme gallery's **Solid text** sample uses this scope on a Label.
Change **Typography line height** to set the line box as a multiple of the font
size. The copied C uses logical units, so **Loose · 2×** at size 24 writes
`.line_height = 48`.

The paragraph samples expose **Word wrap**, **Wrap anywhere**, and **No soft
wrap**. They pass the selected `cui_text_wrap_mode` to
`cui_text_paragraph`. **No soft wrap** still honors explicit breaks. The
gallery clips overflowing ink to the sample pane.
[Paragraph layout and examples](TEXT.md#choose-how-a-paragraph-wraps)

The text-family choices there are mapped by the Canvas host.
Select **Mixed Arabic and English** or its gradient variant to see a
left-aligned paragraph with Arabic, English, and punctuation across lines.
Canvas paints each line with its paragraph's first strong direction.
Soft wrapping and U+2028 preserve that direction. A hard paragraph break
starts a new direction calculation, and an isolated run cannot set the
surrounding paragraph direction. The draw command's physical alignment
still sets the horizontal anchor. The preview grows to fit the wrapped text
at large sizes. Browsers without the CSS direction selector use a
left-to-right base direction.

Canvas shapes each visible line in isolation. Full paragraph shaping across
line boundaries, contextual caret and selection geometry, and cluster letter
spacing remain open for the browser renderer.
For the paragraph APIs, Canvas measures an intact line as one run before wrapping.
A soft-wrapped row's draw width, alignment and line gradient use that row's
Canvas advance. Core checks apparent overflows with bounded run measurements,
so kerning can keep a word on the current row. It splits an estimated row
further if its measured width exceeds the pane.
[Wrapping and host measurement](UNICODE_WRAP.md)
[Unicode paragraph direction](https://www.unicode.org/reports/tr9/#P2) ·
[Canvas text preparation](https://html.spec.whatwg.org/multipage/canvas.html#text-preparation-algorithm)

### Share defaults in a retained UI

Set defaults on a retained **Row** or **Column**. The app copies the
settings and applies them on the next step. Nested containers inherit fields
they leave unspecified. Label, plain typed Kbd hints, Input, Textarea,
single-line Input Group, Button, Checkbox, Switch, Toggle, Radio, RadioGroup,
Form, Sheet, Command and fitted Attachment metadata use their supported typography
in a submission box. Retained Carousel and VirtualList Item captions use
the same scope within their assigned extents. Resizable measures the current
scoped Item title before allocating the pane's filling viewport.
Icon reads size and tint. Both Spinner presentations follow
the tint and keep their own size. Per-Icon size and tint options and rotating
Spinner's explicit tint still take priority. A Badge indicator keeps its
semantic paint while its contents can inherit. A Row or Column created as an Attachment
slot or a Carousel control slot can also supply local defaults.

The legacy retained C setter and the five language builders set size and
foreground independently. The last argument in C distinguishes inheritance
from explicit transparent tint. Each call replaces the local size and tint
and keeps any other local typography set by V2.

```c
/* app, status_column and status_row are already created. */
cui_bridge_set_text_defaults_v1(app, status_column, 24, 0x3060b0ff, 1);
cui_bridge_set_text_defaults_v1(app, status_row, 0, 0xe09020ff, 1);
/* Clear the row's refinements to inherit both from the column. */
cui_bridge_set_text_defaults_v1(app, status_row, 0, 0, 0);
```

| Language | Set a scope | Run the authored example from a checkout |
| --- | --- | --- |
| Python | `column().text_defaults(24, 0x3060b0ff)` | `PYTHONPATH=bindings/python CUI_BRIDGE_LIBRARY="$PWD/build/libcui_bridge.so" python bindings/python/examples/text_defaults.py` |
| JavaScript | `column().textDefaults(24, 0x3060b0ff)` | `node bindings/node/examples/text-defaults.cjs` |
| TypeScript | `column().textDefaults(24, 0x3060b0ff)` | `node bindings/typescript/examples/text_defaults.ts` |
| Go | `column.TextDefaults(cui.TextDefaults{FontSize: 24, ColorRGBA: &tint})` | `cd bindings/go && go run ./examples/text_defaults` |
| Rust | `app.text_defaults(column, TextDefaults { font_size: 24., color_rgba: Some(0x3060b0ff) })?` | `cd bindings/rust && cargo run --offline --example text_defaults` |

The examples render a nested workspace status UI. They start headless. Follow
the [language build guides](BINDING_BUILDERS.md) to build or select the bridge
and Node addon. The TypeScript command uses Node with built-in type stripping.
Python, Node, Go and Rust offer a native window option in their source examples.
For mixed provider versions, call `supports_text_defaults()` in Python, JS/TS
or Rust, or `SupportsTextDefaults()` in Go, before authoring this option. An
older provider can still mount and render a tree with these settings omitted.

### Try font families in the browser

Open the Theme gallery and choose **Geist** or **Geist Mono** under **Text
font family**. The preview uses the same bundled variable font for measuring
and drawing, including gradient text. Each family becomes selectable after
its font loads. Both files provide normal faces across the weight scale. The
browser synthesizes italic when requested.

Compare **Noto Sans** and **Noto Sans Condensed** at the same size and weight
to see how the `wdth` axis changes the glyphs and their measured advances.
The Theme preview loads one Latin subset on demand. It offers the condensed
choice when both Canvas measuring and gradient painting can use the variable
width. Other scripts use the browser's font fallback.
[Noto Sans axes](https://fontsource.org/fonts/noto-sans/about)

Choose **Vertical gradient per line** to restart a downward ramp at each wrapped
row. The usage panel copies the current family, size, weight, italic setting and
paint mode into C. The family numbers used in the gallery belong to its host.
Register the corresponding faces under IDs of your choice for native use and
use those IDs in the copied code.

### Use a regular and condensed family in C

Register two family IDs against the same variable font at different widths.
Use the Noto Sans variable font file with `wdth` and `wght` from the
[Noto Sans project](https://github.com/notofonts/latin-greek-cyrillic).
This helper installs all the weights used at each width during native font setup.

```c
#include <cui/cui_text.h>

bool register_noto_width(cui_font *font, uint32_t family,
                         const char *path, float width_percent) {
    const cui_font_axis width = {CUI_FONT_AXIS_TAG('w', 'd', 't', 'h'), width_percent};
    const cui_font_weight_variant weights[] = {
        {CUI_TEXT_WEIGHT_NORMAL, 400},
        {CUI_TEXT_WEIGHT_SEMIBOLD, 625},
        {CUI_TEXT_WEIGHT_BOLD, 750},
    };
    return cui_font_register_weight_variants(font, path, (cui_font_weight_variants){
        .family = family,
        .weights = weights,
        .weight_count = sizeof weights / sizeof weights[0],
        .axes = &width,
        .axis_count = 1,
    });
}
```

With a [configured native font host](TEXT.md), call
`register_noto_width(font, 6, path, 100)` for the main UI and
`register_noto_width(font, 7, path, 75)` for condensed text. Use
`(cui_text_style){.family = 7, .weight = CUI_TEXT_WEIGHT_SEMIBOLD}` with
`cui_text_paragraph` or a [scoped typography token](TYPOGRAPHY_TOKENS.md).
That style selects the condensed 625 face for both measurement and paint.
Use a second registration with `.italic = true` and your italic font file
if the family needs matching italic styles.

Each call installs the complete group or preserves all existing registrations.
The numeric `axis_value` belongs to the loaded face. Styles select that face by
family, named weight, italic and monospace. Use the font's supported `wght`
values and supply any additional axes once for the group. For a collection,
set `.face` to select a collection face or named instance. Family zero's
upright proportional regular face is the original `cui_font_open` face.
After successful registration on an existing context, call
`cui_text_metrics_changed(ui)` between frames on each affected context.

`cui_font_register_memory_weight_variants` accepts embedded immutable font
bytes. Keep those bytes alive through the lifetime of every face and shaped
layout that uses them. The native C font provider exposes group registration.
For retained SDL bridge applications, use the per-style
`cui_bridge_register_font_face_with_axes_v2` entry point.

### Select faces and formatting in retained C

Use `cui_bridge_set_text_defaults_v2` on a Row or Column to set family, weight,
italic, monospace, letter spacing and line height in addition to size and
foreground. Use zero to select the component's own size, default family,
regular weight, natural line height or no added tracking as applicable. Set
italic and monospace to zero to turn them off. A zero RGBA value is transparent.
Omitted fields inherit. Pass NULL to clear all local refinements. Set these
values between steps. A rejected setter leaves the previous scope active. With
the headless provider, letter spacing must be zero. SDL with a tracking-capable
text provider can measure and draw nonzero letter spacing.

Register a face once per family and variant on the SDL app's owning thread.
Use the same application-defined family ID in the scope and registration. The
default regular face comes from app creation. Each app can own up to 64 other
face combinations. A failed replacement keeps the existing face. When a face
combination is missing, the font provider uses a fallback variant.

```c
#include <cui/cui_bridge.h>

cui_bridge_status set_heading_type(cui_bridge_app *app, cui_bridge_node heading,
                                  const char *headline_font) {
    const uint32_t headline = 7;
    cui_bridge_status status = cui_bridge_register_font_face_v1(
        app, headline, CUI_BRIDGE_FONT_WEIGHT_BOLD, 0, 0, headline_font);
    if (status != CUI_BRIDGE_OK)
        return status;
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_WEIGHT |
                  CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .family = headline,
        .weight = CUI_BRIDGE_FONT_WEIGHT_BOLD,
        .font_size = 24,
        .line_height = 32
    };
    return cui_bridge_set_text_defaults_v2(app, heading, &type);
}
```

The [workspace example](../bindings/bridge/examples/typography.c) pairs a
headline face with body text and a multiline note. Its button changes the
headline size and reflows the layout while keeping the note's text. From the
repository root, use the SDL dependencies in the [native start guide](NATIVE_APP_STARTER.md)
and run the following commands.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON -DCUI_BUILD_NATIVE=ON
cmake --build build --target bridge_typography_example
./build/bridge_typography_example --native third_party/inter/Inter-Regular.otf third_party/inter/Inter-Bold.otf
```

To compare variable font widths in a native window, download
`NotoSans[wdth,wght].ttf` and pass its path after the body font.
[Google Fonts Noto Sans files](https://github.com/google/fonts/tree/main/ofl/notosans)

```sh
./build/bridge_typography_example --native-width third_party/inter/Inter-Regular.otf '/path/to/NotoSans[wdth,wght].ttf'
```

Use **Use condensed heading** to change the width axis from 100 to 75 while
keeping the size and weight. Resize the window to see the heading wrap in the
available width. The heading can use up to three visual rows. Changing the
size or face preserves edits in the note. The example registers two family IDs
with `cui_bridge_register_font_face_with_axes_v1` and uses the body face as a
glyph fallback.

Run the executable without arguments for a headless layout and click check.
Python, JavaScript, TypeScript, Go and Rust currently expose the V1 size and
foreground subset. Registration and V2 authoring are available to C callers.

## Use multiple font families

Family IDs are application-defined `uint32_t` keys. Zero retains the default
family. Register regular and variant faces for a named family on the same
`cui_font` used by the context's measurement callbacks and renderer:

```c
const uint32_t editorial = 7;
cui_text_style body = {.family = editorial};
cui_text_style title = {.family = editorial, .weight = CUI_TEXT_WEIGHT_BOLD};
/* Check registration results and supply application-owned font paths. */
bool ready = cui_font_register_style(font, body, body_path) &&
             cui_font_register_style(font, title, bold_path);
if (ready) {
    cui_text_metrics_changed(ui); /* Between frames, before the next layout. */
    /* Inside the next frame: */
    cui_text_ex(ui, cui_string("Editorial heading"), 30, ink, 36, title);
}
```

Registration is per call, so a successful regular registration remains if the
following bold registration fails. For an atomic application font switch, prepare
a separate font object and its registrations, then update the wrapper host
and renderer references together between frames and invalidate affected contexts.
If the context uses the font directly as its fixed `measure_user`, recreate that
context to bind another font, or change registrations on the existing font.
Keep the old font alive until its outstanding draw lists have been consumed. Fonts and paths are explicit resources; these APIs do not
fetch fonts, discover installed families, or synthesize bold or italic faces.
An unset named-family variant uses that family's regular face. Unknown families
fall back to the default family's requested style and then its regular face.
For user text, native C hosts can register script fallbacks and opt into the
selected primary font's missing-glyph placeholder once those fallbacks are
exhausted. [Configure glyph coverage](TEXT.md#keep-rendering-when-a-glyph-is-missing)

The native `cui_font_measure`, `cui_font_measure_styled`, and
`cui_font_get_metrics` functions already accept `void *` as their first
parameter and match the corresponding `cui_config` callback types. Direct
assignment is valid when `measure_user` is the font itself. No function-pointer
cast is needed. If your user pointer contains application state instead, use
wrappers that extract its font, as in this complete C11 program:

```c
#include "cui/cui_text.h"

typedef struct {
    cui_font *font;
} text_host;

static cui_size text_measure(void *user, cui_str text, float size) {
    text_host *host = user;
    return cui_font_measure(host->font, text, size);
}
static cui_size text_measure_styled(void *user, cui_str text, float size,
                                    cui_text_style style) {
    text_host *host = user;
    return cui_font_measure_styled(host->font, text, size, style);
}
static bool text_metrics(void *user, float size, cui_text_style style,
                         cui_font_metrics *out) {
    text_host *host = user;
    return cui_font_get_metrics(host->font, size, style, out);
}

int main(int argc, char **argv) {
    /* Paths: default regular face, editorial regular face, editorial bold face. */
    if (argc != 4)
        return 1;
    text_host host = {.font = cui_font_open(argv[1])};
    if (!host.font)
        return 1;
    cui_text_style body = {.family = 7};
    cui_text_style title = {.family = 7, .weight = CUI_TEXT_WEIGHT_BOLD};
    if (!cui_font_register_style(host.font, body, argv[2]) ||
        !cui_font_register_style(host.font, title, argv[3])) {
        cui_font_close(host.font);
        return 1;
    }
    cui_context *ui = cui_create((cui_config){
        .measure = text_measure,
        .measure_styled = text_measure_styled,
        .font_metrics = text_metrics,
        .measure_user = &host
    });
    if (!ui) {
        cui_font_close(host.font);
        return 1;
    }
    if (!cui_begin_frame(ui, 600, 300, .016f)) {
        cui_destroy(ui);
        cui_font_close(host.font);
        return 1;
    }
    cui_text_ex(ui, cui_string("Editorial heading"), 30,
                (cui_color){20, 20, 20, 255}, 36, title);
    cui_text_ex(ui, cui_string("Body copy"), 16,
                (cui_color){20, 20, 20, 255}, 24, body);
    cui_draw_list draws = cui_end_frame(ui);
    int status = draws.count && cui_last_error(ui) == CUI_OK ? 0 : 1;
    /* A real host paints draws with host.font before ending its lifetime. */
    cui_destroy(ui);
    cui_font_close(host.font);
    return status;
}
```

Save the complete program as `typography.c`. With the default native library
build and existing FreeType/HarfBuzz development packages, compile it with:

```sh
cc -std=c11 -Wall -Wextra -Wpedantic -Werror -Iinclude typography.c build/libcui_text.a build/libcui.a $(pkg-config --cflags --libs freetype2 harfbuzz) -lm -o typography
./typography /path/default-regular.ttf /path/editorial-regular.ttf /path/editorial-bold.ttf
```

Link the optional native `cui_text` adapter and Core; its FreeType/HarfBuzz
requirements are described in [TEXT.md](TEXT.md). This example submits a draw
list; the application supplies its renderer and window/event loop. The host
struct and font must outlive the context's measurement callbacks and every draw
that uses them. A custom renderer maps the complete style, including family,
to the same faces used for measurement. Reuse stable family IDs, and call
`cui_text_metrics_changed` between frames in every affected context after
changing registrations.

See [TEXT.md](TEXT.md) for ownership, fallback ordering, native registration,
thread confinement, and headless test fixture details. These controls are text
primitives; they do not imply that every component has a per-control family
option or that TextView supports arbitrary family changes within a shaped run.
