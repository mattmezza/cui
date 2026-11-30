# Owned Slider palette values

Development source only: these APIs were added after v0.1.0-alpha.3 and are
absent from its published packages. Use matching headers and implementation.

`include/cui/cui_slider_palette.h` supplies context-free C values. It does not
change existing Slider rendering, input, state, semantics or theme ABI. Use it as a
pure value API for inspecting and copying palettes. To paint with a palette,
assign it to `style.palette` on the [typed Styled Slider options](STYLED_SLIDER_MODEL.md).
A gradient thumb requires Draw V2 backgrounds.

```c
#include <cui/cui_slider_palette.h>
cui_slider_palette palette;
if (cui_slider_palette_preset_get(0, &palette)) {
    /* Owned values for application inspection; no implicit paint mutation. */
    bool valid = cui_slider_palette_valid(&palette);
    (void)valid;
}
```

## Use a palette on a retained Slider

Include `cui/cui_bridge_draw_v2.h` and pass a palette to
`cui_bridge_slider_set_palette_v1` on a handle created with
`cui_bridge_slider_model_create_v1`.

```c
#include <cui/cui_bridge_draw_v2.h>

cui_bridge_status use_slider_palette(cui_bridge_app *app, cui_bridge_node slider,
                                     size_t preset) {
    cui_slider_palette palette;
    if (!cui_slider_palette_preset_get(preset, &palette))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    return cui_bridge_slider_set_palette_v1(app, slider, &palette);
}
```

The setter copies the bar, thumb and ring and preserves the Slider's value,
requests and focus. Pass NULL to restore the app theme. Resolve presets using
the CUI library or supply your own straight linear RGB and alpha values.
The [controlled C example](../bindings/bridge/examples/slider_model.c)
uses a custom solid palette.

Enable Draw V2 backgrounds to paint the full gradient thumb. Draw V1 and
V2 frames with backgrounds disabled use its first stop's color. The owned
gradient is available again in a compatible frame. A [per-part phase brush](BRIDGE_DRAW_V2.md#style-retained-sliders)
wins for the surface it styles. Disabled sliders keep their track and fill
and omit thumb paint. Language builders retain their existing theme styling.

## Sources and identity

`cui_slider_palette_builtin_get` resolves four CUI skins (Light, Dark, High
Contrast, Terminal). `cui_slider_palette_from_theme` uses any caller theme's
`primary`, `on_primary`, `focus` as bar, solid thumb and ring. These are encoded
sRGBA8 bytes: RGB uses the sRGB transfer decode, alpha remains straight. Other
theme fields, including `dark`, do not infer source-preset identity. A custom
Aurora-colored theme still produces a solid thumb.

The 38 named presets use the same index/name order as `cui_theme_preset_get`, but
resolve their original tokens independently of that byte-valued theme adaptation.
Recognized `slider.background` falls back to resolved primary; the differently
spelled `slider.bar.background` is ignored by the pinned source schema. Thumb
falls back to primary foreground, ring to source base.blue. All pinned entries
explicitly supply these fallback tokens. Source representative colors select the
first stop when the token is a gradient. Aurora Light's thumb remains an owned
LINEAR brush: 180 degrees, source projection, SRGB interpolation, stop positions
0/1, colors #FFFFFF and #F8FAFC. It is never flattened into a fallback byte color.

## Color and brush contract

Colors are straight linear RGB and alpha in [0,1]. Hidden RGB survives alpha0.
The source-HSLA constructor applies the pinned shader's normalized HSL formula,
without sRGB transfer decoding or byte quantization. It bounds floating-point
roundoff at unit-gamut edges; GPU-f32 bit identity is not promised. This is a
different conversion from the encoded custom-theme byte constructor.

SOLID validates only `solid`; inactive gradient fields may contain arbitrary
values. LINEAR ignores `solid` and validates both owned stops, positions [0,1],
angle [0,360], interpolation space and `CUI_SLIDER_BRUSH_SOURCE_038` projection.
Equal/reversed positions retain their authored order; 360 aliases 0. SRGB means
linear RGB to encoded sRGB, straight component interpolation, then transfer
decode back to linear RGB; OKLAB means linear RGB to Oklab interpolation and
back. Alpha interpolates independently; premultiplication follows evaluation.
This differs from CSS premultiplied-stop interpolation.

For a rectangle W,H, source projection uses d=(sin(angle),-cos(angle)), scales
its Y by H/W when W>H, otherwise X by W/H, and computes
`t=.5+dot(P-center,d)/(length(d)*(abs(dx)>abs(dy)?W:H))`. Stop positions then map
and clamp that coordinate. This describes owned semantics for a future consumer;
this slice implements no sampling, zero-size geometry handling or rendering.

Constructed records zero inactive fields. Values contain no pointers, allocation,
context, frame state or borrowed lifetime. Copies remain usable independently of
the source theme. A valid value does not prove a currently painted part exists.
Null outputs, invalid builtin/index (including SIZE_MAX) leave output untouched;
invalid preset names are empty strings. Invalid source-HSLA inputs fail atomically.

## Evidence and scope

Pinned source/schema/default/shader URLs, hashes and exact interpretation are in
[the reviewed design](design/SLIDER_PALETTE_VALUES.md) and
[the whole-feature audit](design/SLIDER_THEME_COMPLETION.md). The canonical raw
palette SHA256 is `03de5a483daab83ed983495963a560d70f8ea7db3fd079bf4a69a4df0e2f77c0`.
`generate_slider_palettes.py --check` verifies source pin, preset order and output
freshness; unreviewed brush syntax fails rather than approximating it.

`tests/unit/test_slider_palette.c` checks conversions, four builtins, custom
identity, active/inactive validation and atomic failures. An independent oracle
in `tests/test_slider_palette_oracle.py --probe PATH` parses pinned raw tokens
without importing the generator and compares actual C values for all 38 entries,
including every owned Aurora brush field. Selective and umbrella distribution
fixtures check public-header implementation/linkage. These checks require no
native window. All five focused tests passed under the private-display wrapper: pure C values,
independent 38-preset runtime oracle, generation freshness, selective distribution
and umbrella distribution. The build uses C11 with warnings treated as errors.
