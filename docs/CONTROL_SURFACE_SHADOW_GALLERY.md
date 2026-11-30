# Control surface shadow gallery

Development additions after alpha.3: use a matching current source checkout and
headers/facades. These APIs are absent from the published alpha.3 packages.

On Button, Checkbox, Radio, Switch and Slider routes, **Surface shadows** enables
an additive example. It starts off on each route. With shadows off, the
controls use their ordinary presentation. Button collection mode retains its existing route and disables this
standalone demonstration. Component size, design scale, disabled state, alignment
and existing event handlers remain available.

Button's Run action uses `cui_button_surface_ex`: normal DROP, a larger hovered
DROP, pressed INSET and an explicit empty list while disabled. The pure callback
checks `info.disabled` even in its instance phase: the captured instance patch
replays after disabled, so clearing only in a disabled callback would be wrong.
Activation still uses the existing `on_click` exactly once. No shadow is implicit
when the feature is off.

Checkbox uses its named-parts facade. Its separate **Gradient fills** option
uses the same indicator geometry for checked and mixed marks, and works
with the shadow option. [Indicator fill example](CONTROLS.md#checkbox-indicator-fills)
RadioGroup uses named indicators alongside its motion state. **Gradient fills**
sets a different selected fill for each group option and also works with the
controlled standalone Radio. Use the arrow keys to move the selected fill
between group options. [Radio fill example](RADIO_GROUP.md#style-the-indicators-by-state)
Switch uses the public track/thumb
IDs; thumb DROP remains clipped by the track. Slider places an INSET layer on
its track. **Gradient fills** uses the typed Slider's separate part palettes.
Choose Range to see both independently styled thumbs.
[Slider fill example](STYLED_SLIDER_MODEL.md#style-the-track-fill-and-thumbs-by-state)
Indicator
radii follow current size/design metrics and actual shape; shadow radii are
clamped by Core to the current caster bounds. Identity is not a presence check:
submit first, then check the current-frame setter before end_frame.

The copyable snippet contains real public-header C functions and follows the
selected size/design tokens. Application state remains caller-owned. The examples
use built-in control artwork; they introduce no text glyph icons. These C
callbacks and named-part seams do not imply corresponding language-builder
callback support. All 78 component/portal/glyph/binding shadow coverage remains
open beyond the explicitly implemented and tested slices.

The integrator built the combined WASM source at `a07bd7ce` and passed all ten
component/viewport cases, including actual pixel differences, state/input checks
and strict C11 compilation of copied usage snippets. Hosted integration and public
deployment of these additions remain pending. Reproduce the focused headless check:

```sh
nice -n 19 taskset -c 0 python tests/web/test_control_surface_shadow_gallery.py \
  --directory /home/matteo/.cache/cui-current-validation/web \
  --report /home/matteo/.cache/cui-current-validation/control-surface-shadow-gallery.json
```

The fixture compares actual canvas pixels with the legacy route at unchanged
bounds, checks Button hover/press/disabled policy, performs real component
clicks/Slider key input, checks values and design sizes, and restores the off
route. Wide/DPR1 and narrow/DPR2 cases are included. `--compile-usage` additionally
syntax-checks copied snippets with strict C11; it requires the integrator to
allocate a compiler slot. GPU/desktop tests are unnecessary and are not proof
provided by this fixture.
