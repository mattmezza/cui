# Typography roadmap grounded in the current implementation

Audit baseline: `integration/density-reconcile`, commit `b96c6844`. This is a
proposal; the declarations below are illustrative and are not shipped APIs.
No font dependency, production code or renderer was changed for this audit.

The current APIs include [body, heading and code tokens](TYPOGRAPHY_TOKENS.md),
[variable face registration](TYPOGRAPHY.md#register-a-variable-font-once-per-style),
[collection faces and named instances](TYPOGRAPHY.md#select-a-face-from-a-font-collection),
[Linux system lookup](TYPOGRAPHY.md#use-an-installed-system-font-on-linux),
[native cluster letter spacing](LETTER_SPACING.md) and
[linear gradient text](TEXT_GRADIENT.md) in software, SDL_Renderer, SDL_GPU,
Sokol GLCORE and the Canvas gallery. Follow the linked guides for provider
limits and supported configurations. The sketches below record the original
design. The opt-in shaped gallery supports cluster tracking. Matching that
contract in the Canvas profile and exposing per-style numeric weight and
stretch remain open.

## What applications can use today

| Request | Current support and evidence | Remaining work |
| --- | --- | --- |
| Body, heading, mono families | `cui_text_style.family` is an application `uint32_t` ID. `cui_font_register_style` opens/owns a face; `cui_font_set_style` borrows one. See `include/cui/cui_text.h`, `src/text/cui_text.c:family_find`, `docs/TYPOGRAPHY.md`. | Typography tokens supply semantic roles. Explicit collection indices and named instances can select a face from a file or borrowed memory. The optional Fontconfig provider resolves installed families on Linux. Native discovery on macOS and Windows remains open. |
| Weight, italic, monospace | Nine named weights from Thin through Black and independent italic and monospace flags. Native C can install several numeric `wght` coordinates in those slots together and share additional axes such as `wdth`. Exact registered faces drive native measurement and raster. [Set up a family](TYPOGRAPHY.md#use-a-regular-and-condensed-family-in-c) | Per-draw numeric weight and stretch remain outside the style record. |
| Condensed type | Register a static condensed face or a variable instance with a `wdth` axis under a distinct family ID. The retained Table scope now applies it to built-in cells and captions and measures row height with the same face. [Example](TABLE.md#use-a-condensed-face-in-a-retained-table) | An independent same-family stretch key needs a versioned style, provider and draw transport. |
| Size and line height | Float logical sizes; explicit line height or zero for natural measurement. Core interns family, size, style and line height. | Named tokens are available. Continue applying inherited typography to compound controls. |
| Wrap and alignment | `cui_text_paragraph` accepts strict UTF-8, hard breaks, grapheme-safe wrapping and physical or logical alignment. Retained C Label supports all five alignment choices. [Logical alignment](TEXT_ALIGNMENT.md#align-to-the-reading-edge) | Justification. Immediate and retained C have [single-line Label ellipsis](LABEL.md#shorten-a-label-to-one-line) and [multiline previews](LABEL.md#limit-a-wrapping-label-to-a-few-lines). |
| Letter spacing | `cui_text_style.letter_spacing` with explicit provider capability; native contextual measurement, geometry, wrapping, caret and software/SDL rendering share cluster tracking. See `LETTER_SPACING.md`. | Canvas cluster tracking remains open. Native support depends on the configured provider and renderer. |
| Gradient text | Copied linear stops, block or line anchors and glyph masks in software, SDL_Renderer, SDL_GPU, Sokol GLCORE and Canvas. See `TEXT_GRADIENT.md`. | Radial and conic glyph gradients, combined color spans, and broader physical platform acceptance. |

Named-family fallback currently resolves exact family/style, named-family regular,
default-family style, then opened regular. This is variant fallback; missing glyph
fallback is separately configured through the ordered font fallback chain. Neither
mechanism discovers installed OS fonts. Style registration changes require
`cui_text_metrics_changed(ui)` between frames so existing layout caches remeasure.

Core accepts custom styled measurement and metrics callbacks with a shared user
pointer. If the host supplies only legacy measurement, every family can measure
as the same fallback. A convenient API must either require the complete provider
or expose capability failure rather than silently advertise full typography.

The native layout API already retains actual selected faces and exposes positioned
glyphs, visual runs and cluster advances. It accepts paragraph direction and
language at `cui_font_layout_line`; the convenient Core typography entry points do
not expose every one of those shaping inputs. Cluster edges intentionally do not
represent arbitrary caret positions inside ligatures or full editing navigation.
Native contextual behavior also requires the optional bidi build; disabled builds
report unavailable for that functionality. See `include/cui/cui_text.h` and
`tests/packaging/sdk_text_fixture.c` for the existing contract and checks.

Canvas is a separate host implementation: `web/gallery.js:canvasFont` maps IDs to
CSS font stacks and weights 100 through 900 in steps of 100. Measure uses `measureText`, draw uses
`fillText`. Browser system fonts and shaping are distinct from native
FreeType/HarfBuzz. The gallery now consumes the portable linear text paint using
a full contextual line mask; native software/SDL have separate pixel checks.
A browser demo alone cannot prove native text capability.

## Recommended authoring model

First ship semantic tokens on the existing primitives; this is useful without
redesigning native shaping. Keep font resources in the optional text/host layer,
layout contracts in Core, and theme conveniences in base/components. Core must
continue to have no FreeType, HarfBuzz, SDL, browser or Clay types in public APIs.

A proposed public convenience layer can look like this:

```c
/* Proposed API sketch; names and binary layout need review. */
typedef enum { CUI_FONT_BODY, CUI_FONT_HEADING, CUI_FONT_CODE } cui_font_role;
typedef struct {
    cui_text_style face;
    float size;                 /* logical px; finite, positive */
    float line_height;          /* logical px; 0 = selected face natural */
    float letter_spacing;       /* logical px; 0 preserves current shaping */
} cui_typography;
typedef struct {
    cui_typography body, heading, code;
} cui_typography_theme;
/* Resolve role and token first; submit a complete immutable style to Core. */
```

For today's equivalent, applications can keep these token structs locally,
register IDs for each family, and submit `cui_text_ex` with explicit size/height.
Use the landed `cui_text_style.letter_spacing` only after checking the provider
capability as described in `LETTER_SPACING.md`; it is unavailable on Canvas. A future `cui_text_options` submission
should contain resolved typography, wrap policy, alignment and paint, with a
bool/status result for unsupported combinations. Keep legacy APIs as wrappers
with zero tracking, current wrapping and solid paint. Decide token inheritance
explicitly: role defaults at the theme layer, caller overrides resolved once;
avoid changing every frozen component's metrics by implication.

Use an additive versioned descriptor/provider for extended font selection.
The named weights retain their enum IDs. Suggested
extended selection is numeric weight 1..1000, finite positive width percentage
(100 normal), italic flag and family ID, with documented exact/fallback policy.
A font registry can initially map those requests to explicit static files.
Variable axes and optical sizing should follow only after axis identity,
clamping, ownership and cache keys are specified. Registering a condensed static
face under another family is the reliable interim path.

## Tracking must change layout and paint together

The same resolved shape parameters must reach styled measurement, contextual
geometry, wrap candidate widths, selection/hit testing, retained layouts and draw.
### Canvas tracking evidence

In a December 2026 headless Chromium check with the gallery's Geist font at
32 pixels, setting Canvas `letterSpacing` to `2px` increased the measured
advance of `A` by 2 pixels and `AB` by 4. CUI's shaped-cluster contract
expects 0 and 2 pixels respectively. The same Canvas setting increased
the measured advance of `fi` by 5 pixels and left `سلام` unchanged in
that browser and font-fallback configuration. Subtracting a single final
gap would still leave different shaping or spacing in these examples.
A provider for Canvas needs matching measurement, cluster geometry and
paint before it advertises the portable capability.

#### Shared shaper in WASM

The optional shaped gallery runs CUI's HarfBuzz, FreeType and Bidi provider
in the browser. Core measures, wraps and positions text. Canvas composites
CUI's bounded RGBA glyph tiles in draw order with other gallery commands.
The Theme demo exposes letter spacing with the supplied regular and monospace
faces. Arabic uses the supplied fallback. The site shell uses Geist. Pages
defaults to Canvas in its demos and offers shaped text as an opt-in.

With CMake, Ninja, uv and an unpacked
[WASI SDK 34](https://github.com/WebAssembly/wasi-sdk/releases/tag/wasi-sdk-34),
set `CUI_WASI_SDK` to the SDK directory and `CUI_GALLERY_FONTS` to a
directory with `regular.ttf`, `mono.ttf` and `arabic.ttf` (up to 4 MiB each)
and their redistribution notices in `LICENSE.txt`. Always choose regular
default styles for `regular.ttf` and `mono.ttf`. If a file has a `wght`
axis, the Theme preview offers the named weights its range can open.
Add `italic.ttf` for proportional italic, `mono-italic.ttf` for monospace
italic, or both. Each italic file supplies its own available weights. A
static face provides its default weight. Include licenses for all supplied
files. The runtime fetches them from the fingerprinted bundle and borrows
the immutable bytes for its lifetime. CMake pins and verifies FreeType and
HarfBuzz. The module uses standard WebAssembly exception instructions for
FreeType's `setjmp` and `longjmp` paths.

```sh
python scripts/build_web.py --wasi-sdk "$CUI_WASI_SDK" \
  --shaped-fonts "$CUI_GALLERY_FONTS" --output build/shaped-gallery
python -m http.server --bind 127.0.0.1 --directory build/shaped-gallery
```

For one deployment with both renderers, add `--optional-shaped-text` and put
Zig 0.16.0 on PATH or pass `--zig`. Theme and TextView show **Try shaped text**
in this build. The link reloads the preview with `?text=shaped`, which stays
in the address as you browse. **Use Canvas text** returns to the default.
If the optional module or a font fails to load, the gallery explains the
fallback and uses Canvas. The module and all shaped fonts share the
fingerprinted asset path with the standard runtime, but only load for the
shaped preview. Its build receipt sets `CUI_GALLERY_SHAPED_TEXT_OPTIONAL`.
The Pages workflow prepares Linux x86-64 WASI SDK 34.0, Adwaita Sans and Mono
51.0, and Noto Sans Arabic 2.013 with
`scripts/prepare_gallery_shaping.py`. It verifies the SHA-256 of each
archive on every build, including cache hits, and ships the font notices.
Headless Chromium exercises the exact artifact before deployment.

To use the same pinned inputs on Linux x86-64 with Python 3.12 or later:

```sh
python scripts/prepare_gallery_shaping.py --cache build/gallery-shaping-archives \
  --output build/gallery-shaping
python scripts/build_web.py --wasi-sdk build/gallery-shaping/sdk \
  --shaped-fonts build/gallery-shaping/fonts --optional-shaped-text
```

Add `--regex-library "$CUI_WASM_REGEX"` to the build command to enable the
Unicode regex Input demo in each compiled module. A shaped-only build
records `web-default-icons-shaped-regex` and both provider flags. Use the pinned
`wasm32-wasip1` archive from the [WASM regex guide](INPUT_REGEX.md#enable-regex-in-the-wasm-gallery).

Visit `http://127.0.0.1:8000/#Theme` and change Letter spacing. Run
`uv run tests/web/test_shaped_gallery.py --directory build/shaped-gallery`
to check tracked widths, mobile mixed-direction gradient pixels, copied C
and Draw V2 compositing in headless Chromium. The test uses a setup with
Noto Sans Regular, Adwaita Mono Regular and Noto Sans Arabic Regular.

To verify weight and italic, use the variable Adwaita Sans upright and italic
files for `regular.ttf` and `italic.ttf`, the static Adwaita Mono upright and
italic files for `mono.ttf` and `mono-italic.ttf`, and Noto Sans Arabic Regular
for `arabic.ttf`. Build the same way and add `--with-variants` to the browser
test. It checks the available weights, changed glyph pixels and widths,
copied C, family changes and startup rejection of invalid italic bytes.

The companion fixture uses a Latin font with an `fi` ligature and an Arabic
font with joining. Set `CUI_TEST_LATIN_FONT` and `CUI_TEST_ARABIC_FONT`
to those files. Its browser test serves local fonts and WASM over loopback.

```sh
cmake -S tests/web/shaped_text_fixture -B build/shaped-text-wasm -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$CUI_WASI_SDK/share/cmake/wasi-sdk-p1.cmake" \
  -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build build/shaped-text-wasm --target probe -j 2
uv run tests/web/test_shaped_text_wasm.py \
  --wasm build/shaped-text-wasm/probe.wasm \
  --font "$CUI_TEST_LATIN_FONT" --rtl-font "$CUI_TEST_ARABIC_FONT"
```

The check exercises the shaped advances, caret stops and selection ranges
for Latin, ligatures, combining marks, Arabic and mixed direction. It checks
positive and negative spacing, no trailing gap, rejection of reversed cluster
progression, reflow at narrow and wide widths, and the actual Canvas pixels
at DPR 1 and 2. It compares clipped, translucent and overlapping tiles with
the software renderer and checks recovery from a rejected preparation. The
fixture also resizes around glyphs that start fully or partly outside the
viewport. Northstar compares a resized frame with a cold redraw.
In the overlap case the two tiles transfer less than one sixth of the full
frame's RGBA payload. Tile storage is capped at 4 MiB per command and 16 MiB
for tiles prepared for a frame. Capacity or font errors reject the frame
before Canvas paint. The MinSizeRel gallery module measures about 4.57 MB
raw and 1.73 MB gzip, plus about 2.28 MB of raw fonts in the test setup.

The renderer keeps up to 4 MiB of ready-to-draw tiles from the previous frame.
Reuse requires the same device scale and paint inputs, including the line's
position, contextual text, spans and resolved gradient stops. The C renderer
records a conservative ink rectangle before clipping. The browser reuses a
tile through resize if the old and new clips intersect that rectangle in the
same way. Reflow, movement, density changes and clips crossing the rectangle
still prepare the affected tiles again. The supplied font set is fixed for
the renderer lifetime. Navigation clears the cache, and oversized keys
bypass it. Layout and painter-ordered drawing still run each frame.
The shaped profile remains opt-in. **Bilingual Markdown** in TextView shows
how scoped letter spacing changes wrapping and hit geometry with regular
and monospace faces. [TextView guide](TEXT_VIEW.md#apply-typography-to-a-reading-pane)
[Frame submission benchmark](PERFORMANCE.md#shaped-text-in-the-wasm-gallery)

### Original tracking design

The original audit found callbacks could not carry tracking or stretch. Native
tracking now uses the landed style field and explicit provider capability;
`LETTER_SPACING.md` supersedes the tracking proposal below. Numeric stretch
remains proposed.
Do not let Core compute `character_count * spacing` independently of the shaper.

Define tracking between eligible shaped clusters in visual advance order, with
no extra gap after the final eligible cluster. Combining marks must stay attached;
ligatures, Arabic joining, Indic shaping, default-ignorables, tabs and hard breaks
need explicit rules and fixtures. Retain natural shaping for zero tracking.
The landed policy preserves optional and required ligatures; splitting UTF-8 text into independent character draws destroys
contextual shaping. Negative tracking requires an explicit overlap policy and
must not invalidate finite geometry or hit-test ordering assumptions.

Line boxes, ink bounds and advance bounds are distinct. Explicit line height
sets baseline spacing and may be smaller than ink height; it must not stretch
raster glyphs. A gradient anchor must not be inferred from cropped glyph bitmaps.
Cache keys must include all shape parameters, selected face generation, direction,
language and relevant feature settings. Paint changes should reuse geometry.
Font-load/registration changes invalidate metrics; gradient-stop changes do not.

## Original gradient glyph paint proposal

Start with solid and linear gradients; defer radial/conic gradients and CSS string
parsing. A proposed portable `cui_text_paint` is a tagged value containing solid
color or finite start/end points, a bounded copied stop array and an explicit
coordinate space. Use resolved logical coordinates with a documented anchor:
whole paragraph block or each visual line. Make the default paragraph-wide so a
multiline heading has one continuous gradient. Resolve final box/alignment before
publishing commands, and preserve the same anchor on every emitted line.

Specify stop ordering, duplicate-stop hard edges, out-of-range rejection or clamp,
zero-length axis behavior and interpolation/color space. Reuse a documented CUI
color convention rather than claiming exact Tailwind/CSS fidelity by appearance.
Recommend premultiplied-alpha interpolation with explicit color-space selection;
CSS matching must name and test the matching space. Gradient alpha multiplies
coverage and cumulative ancestor opacity exactly once. Current draw colors and
bitmap opacity already absorb ancestor opacity in Core; extending paint requires
one consistent policy for stop alpha and span alpha, not a second backend factor.

Native software currently multiplies glyph coverage by `r->ink.a`; SDL3 caches
coverage textures and applies a single RGB/alpha modulation per glyph
(`backends/software/cui_software.c:glyph`, `backends/sdl3/cui_sdl3.c:glyph`). A
single modulation cannot express a continuous gradient across a glyph. Keep the
coverage cache independent of paint and sample the gradient at each output pixel
in software. For SDL, add a bounded temporary RGBA mask/composite path first or a
proper masked gradient rendering path; changing tint once per glyph is not
sufficient. Cache any painted result by paint, anchor, density and mask revision,
or do not cache it. SDL_GPU/Sokol need equivalent explicit support or observable
unsupported status; do not silently flatten to one color.

Canvas should render a full shaped line mask and apply a gradient in the same
resolved coordinate space using a bounded offscreen surface and compositing.
Preserve context state, clips, logical-to-device scale, baseline and opacity.
Avoid one `fillText` call per letter. If browser and native shaping differ, test
semantic anchor/alpha behavior independently and state the raster difference.
All paths must include italic overhang and fallback glyph ink beyond advance
bounds, respect ancestor clips, bound temporary allocations and handle empty
text/zero bounds without NaNs or accidental giant surfaces.

## Original implementation sequence and acceptance criteria

1. Add a typography example using existing body/heading/mono IDs, registered
   static variants and size/line-height tokens. Cover missing variant/family
   fallback and dynamic registration invalidation. This can deliver immediate
   usability without waiting for tracking or gradients.
2. Add versioned extended shape/provider contracts and shared capability handling.
   Establish real static condensed-face selection before variable-font work.
   Extend cache keys and binding generators together.
3. Implement tracking in one retained native layout path and route measurement,
   geometry, wrapping and paint through it. Add RTL, combining, ligature, Arabic,
   fallback-face, negative/zero tracking and fractional-size tests. Assert caret,
   selection and measured/drawn advances agree.
4. Add paint descriptors and Core lifetime/opacity/anchor tests; implement software
   as the deterministic reference, then SDL3 and headless Canvas. Test a gradient
   inside a single wide glyph, transparent stops, multiline alignment, clipping,
   italic overhang, nested opacity and density 1/1.5/2. Unsupported adapters must
   report capability limitations until implemented.
5. Publish semantic theme roles and ergonomic overrides across components, then
   update generated SDKs/packages. Re-run actual installed library fixtures and
   compare wrappers as well as native text. Preserve all 78 manifest entries.

Native tests use `python scripts/test_local.py --build-dir build` on Linux;
browser tests remain headless. GPU hardware parity remains explicitly deferred
when unavailable under the virtual display. This audit ran no UI or native tests
because it changes proposal documents only.
