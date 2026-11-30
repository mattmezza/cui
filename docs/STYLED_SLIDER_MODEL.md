# Typed Styled Slider in C

Include `cui/cui_styled_slider_model.h`. This additive facade uses the existing
controlled [Base model](BASE_SLIDER_MODEL.md) and the owned
[style resolver](SLIDER_STYLE_VALUES.md). Legacy float/double Slider APIs and all
old records remain unchanged. Visible Aurora Light gradients require V2 painting,
and vertical registered-scroll layout remains unsupported. The
[optional Linux adapter](NATIVE_ACCESSIBILITY.md#numeric-slider-actions) exposes
typed Slider values to AT-SPI. Python has a
[controlled bridge subset](PYTHON_SLIDER_MODEL.md) with its own records.

Start with the complete, windowless
[controlled application](../examples/styled_slider_model_controlled.c). It contains
real application storage, checked init/default construction, callback, composition
and main; accepts two ordered key proposals externally, demonstrates actual hover
motion and advances the Core clock to a settled idle deadline. Reuse callback and
compose in your own native/browser host. This example does not create a window,
install a renderer or expose the direct C style/motion structs through bindings.
The separate Python and Node/TypeScript bridge subsets use their own owned records and narrower options.

From the repository root, with a C11 compiler, CMake≥3.20, Ninja and Python3
([dependency guide](DEPENDENCIES.md)), build and run only this example:

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_NATIVE=OFF
cmake --build build --target test_styled_slider_example --parallel 1
./build/test_styled_slider_example
```

On Windows the Ninja executable has the `.exe` suffix. Expected output is
`Selection [0.250, 0.500]; accepted 2 requests`. It is windowless, so direct
execution is safe; other native automated tests still use the private-display
`python scripts/test_local.py --build-dir build` wrapper. Native dependencies,
a font and a display are unnecessary for this target.

```c
cui_theme theme = cui_theme_light();
cui_styled_slider_model_options_v1 style;
cui_styled_slider_model_state_v1 presentation;
if (!cui_styled_slider_model_options_from_theme_v1(
        &theme, 16, CUI_SLIDER_MODEL_HORIZONTAL, &style) ||
    !cui_styled_slider_model_state_init_v1(sizeof presentation, &presentation)) {
    /* Application handles invalid construction. */
}
```

The constructor copies custom-theme palette values (no preset inference),
full radius0 for a square theme or9999 otherwise, and spring_control. Horizontal
defaults to parent fill; vertical to fixed120px. The axis argument selects defaults
only; the existing Base options remain orientation authority. Rem16 gives a24px
hit cross extent,6px track,16px outer thumb and14px inner surface. Padding1,
axis offset−8, cross offset−5 and maximum pointer-ring width3 are literal pixels.
They deliberately remain uncentered at other rem values. Select a named palette
explicitly with `cui_slider_palette_preset_get`; do not infer it from theme bytes.

Options and presentation state are owned, pointer-free exact version1/sizeof
records. Wrong tags/sizes, unknown flags/masks, nonzero reserved words or invalid
active values reject before input/state/UI/callbacks. Nested style.flags must be0:
the facade derives ACTIVE from admitted own drag and DISABLED from Base options.
The independent pure resolver still accepts explicitly authored style flags.
Inactive fields follow their respective style/support contracts. Spring response
and damping are finite/nonnegative, epsilon finite/positive; travel=false or
response0 snaps. Initialize reducer state separately with its existing helper.
Reinitialize both states when recreating a context; IDs and frame counts are local.

The existing Base handler is synchronous and retains all original-order typed
Single/Range/double/domain/input evidence. It never accepts owner values for you.
`current` stays the entry snapshot; `requested` intent evolves across events.
Callback/userdata may update external owner state and enqueue application work,
but must not mutate active UI/reducer/presentation/options/string storage or
recursively submit. Paint uses ongoing drag preview and otherwise confirmed entry;
external acceptance appears on the next submission. CANCEL may carry an old
kind/domain and must not be blindly accepted. Styled does not change Base's
pointer-down proposal, keyboard, touch cancellation or request-phase policies;
source behavior exceptions remain in the linked Base contracts.

`cui_styled_slider_model_part_id_v1(owner, thumb, part)` returns pure identity for
SURFACE, POINTER_RING or FOCUS_RING, deriving through the Base thumb helper.
Root/track/fill/outer thumb IDs keep the existing Base getter. Nonzero identity
does not establish presence: Single omits START, disabled omits visual thumb
children, zero inner extent omits surface, zero pointer-ring width omits its box,
and unfocused/hidden focus omits focus decoration. Decorative boxes add no
semantics, capture or input consumption. Track corners can override independently;
fill/outer/inner retain full radius. Disabled keeps transparent outer semantic
geometry, while track/fill preserve their palette. Readonly/handlerless/zero-span
retain visible thumb and eligible hover/focus but never fabricate drag proposals.

Actual clipped/occluded prior-thumb hover or the final admitted logical own drag
retargets its interruptible pointer-ring spring. Track hover alone does not. Same
batch up/cancel cannot leave pressed stuck. Visible progress clamps to[0,1] while
internal motion can overshoot. The ring is a fractional outward border of width3p;
its alpha is REPLACED by .5p, not multiplied by authored ring alpha. Core applies
ancestor opacity once. Existing Core truncates the resulting alpha byte after
that multiplication; the facade does not apply or round it again. Keyboard-visible focus gets a separate2px border with2px
gap, using the authored ring alpha; HIDE_FOCUS suppresses it. It does not animate
the pointer ring. REDUCED_MOTION or Core reduced motion snaps motion to target.

Scheduling uses `result.next_wake_seconds`, an absolute accumulated Core clock
deadline, zero when idle. Wait until that deadline in your host's frame scheduler
and supply actual elapsed dt to the next begin. The facade does not spin an
unconditional invalidate loop. Only use draw/deadline after successful end_frame.
Initial geometry, inert/layout-only, modal-blocked or recovery-only calls return
no wake and do not advance presentation state. Sequence0 is never converted to
an invented generation. Omission/owner/recovery gaps reset cold; Single clears
START, which initializes cold on returning to Range. Admitted disabled calls reset
cold; nonadmitted calls preserve state. Clock reversal never integrates negatively.

SOLID_V1 encodes straight-linear RGB to sRGBA8 with independent half-up alpha
quantization. Visible LINEAR thumbs return UNSUPPORTED before Base submission,
state changes, input consumption or callbacks. An explicitly masked solid override
is allowed, including transparent. Disabled/layout-only/zero-inner-area geometry
needs no invisible gradient rendering. No gradient is flattened to a byte color.

BACKGROUND_V2 requires a copied declaration from an actual initialized consumer
queried before begin and a matching feature-admitted Core V2 frame. The facade
checks known size/ABI/output/features/budgets, then uses the checked Core setter
inside each inner surface. It cannot inspect remaining frame capacity or verify
a host's claim through a Core capability query. Query an initialized
[Draw V2 renderer](BRIDGE_DRAW_V2.md). Software, SDL_Renderer and the WASM
gallery support backgrounds. A later capacity, layout or renderer
failure can occur after callbacks: no already delivered request/input/owner effect
is rolled back. CORE_FAILURE returns no wake and does not publish staged motion;
a later end failure cannot roll back earlier state. Rebuild from a healthy frame.

## Style the track, fill and thumbs by state

In a frame that enables Draw V2 backgrounds, call
`cui_styled_slider_model_events_v2` with a `cui_styled_slider_backgrounds`
record. Each part can use the shared normal, hovered, pressed, focused or
disabled phase. Use the ordinary theme options for geometry and ring paint.

```c
#include <cui/cui_styled_slider_model.h>

cui_styled_slider_model_result_v1 draw_delivery_range(
    cui_context *ui, cui_id id, cui_slider_model_value_v1 value,
    cui_slider_model_state_v1 *model, const cui_slider_model_options_v1 *options,
    cui_styled_slider_model_state_v1 *motion,
    const cui_styled_slider_model_options_v1 *style, cui_slider_model_handler_v1 handler) {
    const cui_background fill = {
        .kind = CUI_BACKGROUND_LINEAR,
        .model = CUI_BACKGROUND_CSS,
        .space = CUI_BACKGROUND_SRGB,
        .angle_degrees = 90,
        .stops = {{{0.04f, 0.48f, 0.83f, 1}, 0}, {{0.64f, 0.12f, 0.84f, 1}, 1}}};
    const cui_styled_slider_backgrounds backgrounds = {
        .parts = {[CUI_SLIDER_BACKGROUND_FILL] = {.normal = &fill}}};
    return cui_styled_slider_model_events_v2(
        ui, id, value, model, options, motion, style, handler, &backgrounds, NULL);
}
```

Track and fill share the Slider's hover, active drag and visible thumb focus.
A thumb uses its own hover and focus, and its pressed phase applies during its
own drag. When authored, visible focus takes precedence over pressed and hover.
The normal phase is the fallback for eligible controls. Disabled track and fill
use their disabled phase or the theme. Custom thumb fills replace the inner
surfaces. Single mode omits the start thumb, and disabled mode omits both thumb
surfaces. Keep the existing rings and reduction to communicate focus and capture.
`SELECTED` has no Slider meaning. If supplied, it sets that phase bit in the
optional rejection array. Invalid brushes are also reported there per part.

Brush values are copied before the synchronous handler runs. The handler
continues to receive the same proposals and the submitted value still controls
the idle paint. Draw V1 and V2 frames without backgrounds fall back to the
ordinary style. [Retained C example](BRIDGE_DRAW_V2.md#style-retained-sliders)

## Browser gallery authoring

The Slider gallery uses this controlled facade for Single/Range, horizontal or
vertical, reverse and linear/log input. The owner policy control explicitly
accepts or rejects UPDATE proposals; the preview shows confirmed owner and copied
current/requested/phase. Mode/domain/axis changes synchronize the demo owner,
retain the reducer for captured CANCEL delivery and reset only presentation.
CANCEL is not blindly accepted. Progress retains its independent legacy route.

The copy panel is a complete C initialization/callback/composition example:
`web/modules/slider_usage.js`. Keep the application record across frames,
render the completed draw list, then schedule its absolute Core-clock deadline.
The browser maps that deadline to its monotonic host clock and coalesces it with
other wakes; reduced motion and settled state return zero. No manual animation
loop is required. With **Gradient fills**, the gallery opts into Draw V2 and
offers a copyable example that paints separate track, fill and thumb surfaces
in either orientation. The gallery supports vertical layout outside registered
scroll views. The separate Python and Node/TypeScript bridge subsets do not
expose arbitrary C Styled style/state objects. The [Rust subset](RUST_SLIDER_MODEL.md)
uses copied bridge records with the same limitation; dynamic and matching
bundled-static Linux1.99.1 checks passed, with MSRV1.85.1 pending.

The separate [Node/TypeScript bridge-owned controlled subset](NODE_SLIDER_MODEL.md)
also supplies copied requests and explicit full-pair receipt acceptance; it does
not bind direct C custom Styled style or motion records.
