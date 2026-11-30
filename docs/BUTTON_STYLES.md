# Bounded Button paint styles

Include `cui/cui_button_styles.h` for `cui_button_styled_ex` and the passive
`cui_button_styled_paint`. These additive APIs use the existing Button paths.
Zero styles preserve legacy pixels and results. Activation callbacks, input,
semantics, sizing and slots retain their contracts. There is no event-facade
or group bridge. This bounded API does not complete arbitrary Styled parity.

The record is named `cui_button_style_paint` because the proposed name
`cui_button_paint` conflicts with the existing legacy C function, which keeps
its name. It contains initialized root box and foreground values. The dropdown
caret retains its independent normal-ink rule.

This real C11 owner example is compiled by the CMake consumer fixture:

```c
#include "cui/cui_button_styles.h"

typedef struct {
    bool selected, disabled;
    unsigned saves;
    cui_color hover, selected_fill, disabled_fill;
} save_owner;

static void save_style(void *user, const cui_button_style_info *info,
                       const cui_button_style_paint *current,
                       cui_button_paint_patch *out) {
    const save_owner *owner = user;
    (void)current;
    if (info->phase == CUI_BUTTON_STYLE_INSTANCE) {
        out->fields = CUI_BUTTON_PAINT_RADIUS;
        out->paint.root.radius = 0;
    } else {
        out->fields = CUI_BUTTON_PAINT_BACKGROUND;
        out->paint.root.background = info->phase == CUI_BUTTON_STYLE_DISABLED
            ? owner->disabled_fill : info->phase == CUI_BUTTON_STYLE_SELECTED
            ? owner->selected_fill : owner->hover;
    }
}

bool save_owner_draw(cui_context *ui, cui_id id, const cui_theme *theme,
                     save_owner *owner) {
    bool activated = cui_button_styled_ex(ui, id, theme, cui_string("Save"),
        (cui_button_options){.selected = owner->selected, .disabled = owner->disabled},
        (cui_button_styles){.instance = save_style, .hovered = save_style,
                           .selected = save_style, .disabled = save_style,
                           .user = owner});
    if (activated)
        ++owner->saves;
    return activated;
}
```

Each handler receives a stable submission snapshot and zeroed output patch.
Only `fields` grants presence: transparent black, zero opacity, zero radius and
zero corners are valid explicit values. Missing bits preserve preceding paint.
Supported fields are background, border color, foreground, radius, corners and
opacity. CORNERS copies `custom_corners` plus radii, including false to restore
uniform radius. OPACITY always enables the supplied value, including zero;
it does not require a `custom_opacity` flag in the patch.

Handlers are synchronous borrowed pure paint calculations. Functions, `user`
and owner data survive submission; nothing is retained across frames. Temporary
`info`, `current`, `out` must not escape. Do not call CUI, queue/consume input,
submit children, mutate owner/options/styles, or reenter submission. The callback
has no context parameter. Update the owner after activation returns or through
existing activation callbacks, never in a style calculation.

Resolution follows Component caller-instance replay:

1. Normal defaults, then instance callback; capture its patch once.
2. Eligible active or hover defaults and callback. Pressed suppresses hover.
3. Selected/open defaults and selected callback, then replay instance values.
4. Disabled defaults and disabled callback, then replay instance values.
5. Loading multiplies resolved root opacity by 0.8 unless disabled.
6. Existing focus paint, then focused callback when focus-visible and ring shown.

Selected/open, disabled and loading suppress pointer callbacks. Selected runs
once when either or both flags are true. Loading can retain selected paint,
does not invoke disabled, and composes explicit opacity (0.5 becomes 0.4).
Disabled skips loading fade. Instance is called once even when replayed twice.
An explicit instance background wins over selected/disabled background patches;
leave its background bit absent to allow those layers to choose different
colors as the example does. This intentionally differs from Base/Checkbox
semantic-state-over-instance order. Loading composition is a documented CUI
rule, not a claim about every GPUI arbitrary opacity conflict. Focus geometry
is unchanged and its existing gates still apply through state transitions.

All root geometry is inspection-only. Width/height, padding/gap, border
thickness/edges, clipping, alignment/offsets, input/semantic flags and every
other unlisted member are ignored in patches. Radii change decoration, not
rectangular hit testing. This keeps paint placement, hit targets, semantic bounds
and content measurement aligned. Fonts, child layout, shadows, gradients,
private compound content styling and unrestricted GPUI modifiers are outside
this API. A callback does not intercept or manufacture activation.

Unknown mask bits or invalid present numeric values discard the whole patch
without setting a Core error; later eligible callbacks still run. Present
radii/corners must be finite and nonnegative; present opacity finite 0..1.
Invalid values in unselected or inspection-only fields are ignored. Presence
is never inferred by diffing values or treating zero as unset.

The passive API paints an independently registered Button without semantics
or input reduction. Existing registration and frame-resource lifetimes still
apply. Style lifetimes end at submission return; text/image renderer lifetimes
remain unchanged.

The standalone fixture compiles this exact example and checks zero/no-op pixel
equivalence, mask presence, replay/eligibility, invalid patches, protected
geometry, software pixels and pointer/keyboard/AT callback order. Its checks
stay active under NDEBUG. Software comparisons omit text rasterization in
portable builds; text colors and placement are checked from real draw commands.

```sh
cmake -S tests/fixtures/button_styles -B /path/to/private-build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS='-Wall -Wextra -Wpedantic -Werror'
cmake --build /path/to/private-build --target test_button_styles button_styles_guide
python scripts/test_local.py --build-dir /path/to/private-build -- -R '^button_styles$'
```

Root owns canonical registration, metadata and SDK/distribution/skill refresh.
Consumers adopting this header must rebuild CUI and bindings from matching
headers/source; there is no promise of compatibility with an older library.

## Choose how keyboard focus appears

Use `cui_button_focus_ex` when a button should show a variant-specific focus
line or an outside ring. The rendering choice keeps the existing layout,
focus-visible policy, hit area, action callback timing and activation result.

```c
#include "cui/cui_button_styles.h"

bool draw_save_button(cui_context *ui, cui_id id, const cui_theme *theme,
                      bool saving) {
    return cui_button_focus_ex(ui, id, theme, cui_string("Save changes"),
        (cui_button_options){.variant = CUI_BUTTON_PRIMARY, .loading = saving},
        CUI_BUTTON_FOCUS_VARIANT);
}
```

- `CUI_BUTTON_FOCUS_VARIANT` tints a Default, Outline or explicitly edged
  border without changing its width. A borderless Ghost gets a one-pixel
  line on its edge. Link and Text reserve the interior for the label and
  paint a line outside it. Other variants use the normal foreground at
  60% alpha for an inset line. The inset and outside gaps scale with the
  theme's base font size and equal two logical pixels at size 16.
- `CUI_BUTTON_FOCUS_OUTER_RING` adds a three-pixel band directly outside the
  box using half the theme focus alpha, alongside any structural border tint.
  The band follows the box corners and ancestor clipping and preserves the
  fill, including translucent fills.
- `CUI_BUTTON_FOCUS_LEGACY` uses the existing paint. All modes honor
  `hide_focus_ring`. A mode outside the enum omits the button for that frame.

In the Button gallery, choose **Variant focus**, **Outer focus ring** or
**Classic focus**, then tab into the preview to inspect the variants. Retained
builders select the same modes for individual Buttons, including named Dialog
and Notification actions. Immediate C ButtonGroup uses the same modes through
`cui_button_group_focus_ex`.
Use `cui_button_group_surface_ex` to apply the same callbacks to individual
segments while keeping their joined corners square.
[Retained builder examples](BINDING_BUILDERS.md#choose-button-focus-paint) ·
[ButtonGroup segment styles](BUTTON_GROUP.md#style-each-segment)
Native assistive-technology and physical GPU validation remain open.

The variant line placements follow the frozen Button and focus-helper sources.
CUI uses the existing focus-visible gate and a uniform spacing for its
outer band. [Reference Button paint](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/button/button.rs#L559-L588) · [Reference focus helper](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/styled.rs#L216-L305)

### Combine a focus treatment with style callbacks

Pass the same mode to `cui_button_styled_focus_ex` for scalar styles or
`cui_button_surface_focus_ex` for scalar styles and shadows. Use
`cui_button_styled_focus_paint` or `cui_button_surface_focus_paint_only` when the
owner has already registered interaction. For the same paint-only route with optional Draw V2
brushes, use `cui_button_surface_paint_only_v2`. The built-in MessageScroller
jump button uses this route. [Jump styling](MESSAGE.md#style-the-built-in-jump-button)

The callback order ends with the built-in focus treatment and then `.focused`.
The callback receives the
resolved box and, in the surface API, the shadow list from the preceding phases.
All phases receive the actual focus-visible flag. `hide_focus_ring` suppresses
focus decoration and the focused callback.

In the focused callback, `CUI_BUTTON_PAINT_BORDER` sets the structural border
color. The mode defines the separate band's color, and the final corner and
opacity values apply to both. An invalid surface patch preserves the
resolved paint and marks its phase in `rejected_phases`. An invalid mode
omits the submission and callbacks. The original style functions use Classic
focus. The Button gallery combines **Surface shadows** with the selected
focus treatment and shows the resulting C example.

Worker validation: strict Release build and eight affected Button tests passed
through the private wrapper. The new fixture also passed AddressSanitizer plus
UndefinedBehaviorSanitizer with leak detection enabled, and the header passed
strict C++11 syntax checking. The test compares legacy descriptor mutation and
per-event callback multiplicity as well as passive zero-style equivalence.

## Shadow-aware Button surface facade

Development additions after alpha.3: use a matching current source checkout and
headers/facades. These APIs are absent from the published alpha.3 packages.

`cui_button_surface_ex` and passive `cui_button_surface_paint_only` are separate
additive C APIs in the same header. Existing styled records, signatures, numeric
rules and callbacks keep their behavior. The surface facade adds an owned fixed
array of at most `CUI_BOX_SHADOW_MAX` (eight) mixed DROP/INSET layers. It adds no
builtin shadow. Gradients, fonts and general border styles remain outside the
patch surface. [Source audit](design/BUTTON_STYLE_COMPLETION.md)

Prepare typed layers outside the pure style callback:

```c
#include "cui/cui_button_styles.h"

typedef struct { cui_box_shadow elevation; } raised_button;

static void raised_style(void *user, const cui_button_style_info *info,
                         const cui_button_surface_paint *current,
                         cui_button_surface_patch *out) {
    const raised_button *owner = user;
    (void)current;
    if (info->phase == CUI_BUTTON_STYLE_HOVER ||
        info->phase == CUI_BUTTON_STYLE_FOCUS) {
        out->fields = CUI_BUTTON_SURFACE_SHADOWS;
        out->value.shadow_count = 1;
        out->value.shadows[0] = owner->elevation;
    }
}

bool raised_button_draw(cui_context *ui, cui_id id, const cui_theme *theme,
                        raised_button *owner, cui_button_surface_status *status) {
    if (!cui_box_shadow_from_css(0, 3, 8, -1, (cui_color){0, 0, 0, 64},
                                CUI_BOX_SHADOW_DROP, &owner->elevation))
        return false;
    return cui_button_surface_focus_ex(ui, id, theme, cui_string("Save"),
        (cui_button_options){0},
        (cui_button_surface_styles){.hovered = raised_style,
            .focused = raised_style, .user = owner},
        CUI_BUTTON_FOCUS_OUTER_RING, status);
}
```

`cui_button_surface_paint` contains initialized scalar `paint`, `shadow_count`
and owned `shadows`; patch scalar bits are the existing six bits, with scalar
values under `out->value.paint`. Root geometry stays inspection-only.
`CUI_BUTTON_SURFACE_SHADOWS` grants complete-list presence: absent inherits the
preceding phase, present zero count clears both DROP/INSET, present nonempty
replaces rather than appends. Zero scalar values remain explicit values.
Every submission recomputes defaults; no callback or list persists next frame.

Phase eligibility/order is the existing styled order above. Disabled clears the
shadow list before its callback, then replays the captured instance patch.
Consequently an explicit instance list (including empty) wins selected and
disabled lists, while an absent instance list allows their own lists. Instance
runs once even if replayed twice. Pointer color defaults leave the list alone;
loading fades the complete root; the focused callback runs after existing focus
paint. Final root corners determine the shadow shape. This does not change the
existing rectangular hit targets or claim complete source focus-ring parity.

Callbacks follow the same borrowed pure-calculation rules above. The facade
copies descriptors before accepted action callbacks, and copies each returned
patch before later phases/content. Do not call CUI from a style calculation;
construct presets/CSS layers beforehand. Content callbacks retain their normal
submission rules. Root decoration encloses actual custom-slot geometry without
submitting children twice or recoloring arbitrary child paint; the caret keeps
its independent normal-ink rule.

The NEW facade bounds present radii/corners to finite `[0,16384]`, opacity to
finite `[0,1]`, count to eight, sigma to `[0,256]`, offsets/spread to
`[-4096,4096]`, with valid DROP/INSET kind. A nonempty list also requires the
effective options-derived root radii to fit the shadow bounds. Unknown bits or
invalid present values discard the whole phase patch, preserve preceding paint,
and continue later eligible callbacks. Unused layer entries, absent values and
inspection-only geometry writes are ignored. Existing styled radius rules remain
finite/nonnegative without this new upper bound. CSS blur radius `[0,512]`
converts explicitly to `sigma = radius / 2` as described in [ELEMENT_SHADOWS.md](ELEMENT_SHADOWS.md).

The optional status output is cleared on entry, even when no submission occurs.
Each rejected callback patch sets `1u << phase` in `rejected_phases`; this reports
authoring errors independently of the ordinary bool activation result. Passing
NULL suppresses this report. Rejected phase patches do not poison the Core frame;
ordinary frame/renderer failures still follow their existing error paths. The
passive API paints an independently registered owner without reducing input or
adding semantics. It does not manufacture action callbacks.

Decoration uses the existing Core copied-layer path and its frame/resource,
clipping, opacity and rendering limits. Layout-only work allocates no shadow
paint. A later named-element setter replaces the list, and a retained bridge
root override is applied after owner paint and also wins. The group uses
`cui_button_group_surface_ex` for per-child callbacks. The retained C
bridge accepts copied values for the same phases.

Focused tests freeze 60 pre-change old-library command/software/event-state
triples across six legacy routes. New tests cover phase replay, explicit clear,
transactional rejection, options-derived shape, eight mixed layers, copied
lifetimes, movement/resize, ancestor clips/opacity, ordinary-only independent
software pixels, passive behavior and descriptor mutation during real accepted
callbacks. Text command content is checked separately from fontless software
paint. Linux portable software proof does not establish hardware GPU, browser
or complete source paint parity.

## Configure copied paint in retained C

Call `cui_bridge_button_set_paint_v1` on a Button handle between steps.
It accepts standalone Buttons, direct ButtonGroup children and named Dialog or
Notification actions. The bridge owns the copied phase until it is replaced,
cleared, or the Button is removed. Use the Selected phase on children of a
selection ButtonGroup. Focus treatment belongs to the group for joined children.
Bridge storage is lazy and bounded to six records per configured Button.
Clearing the last phase frees that storage.

```c
#include <cui/cui_bridge.h>

cui_bridge_status style_view_control(cui_bridge_app *app, cui_bridge_node button) {
    const cui_bridge_button_paint_v1 hover = {
        .struct_size = sizeof hover,
        .schema_version = 1,
        .fields = CUI_BRIDGE_BUTTON_PAINT_BACKGROUND_V1,
        .background_rgba = 0x20658aff
    };
    cui_bridge_status status =
        cui_bridge_button_set_paint_v1(app, button, CUI_BRIDGE_BUTTON_PAINT_HOVER_V1, &hover);
    if (status != CUI_BRIDGE_OK)
        return status;
    const cui_bridge_button_paint_v1 selected = {
        .struct_size = sizeof selected,
        .schema_version = 1,
        .fields = CUI_BRIDGE_BUTTON_PAINT_BACKGROUND_V1 | CUI_BRIDGE_BUTTON_PAINT_FOREGROUND_V1 |
                  CUI_BRIDGE_BUTTON_PAINT_SHADOWS_V1,
        .background_rgba = 0x154467ff,
        .foreground_rgba = 0xffffffff,
        .shadow_count = 1,
        .shadows = {{.offset_y = 1, .sigma = 1, .kind = 1, .rgba = 0x00000066}}
    };
    return cui_bridge_button_set_paint_v1(app, button, CUI_BRIDGE_BUTTON_PAINT_SELECTED_V1,
                                         &selected);
}
```

Set the relevant field bits to replace an inherited value. This includes a
transparent color, zero opacity, square corners, or a present empty shadow
list. Colors use `0xRRGGBBAA`. Use `cui_bridge_box_shadow_from_css_v1` to
convert CSS blur radius to sigma when authoring a shadow. Inset shadows
use kind 1 and drop shadows use kind 0.

The same Button phase order applies. Instance fields replay after selected
and disabled paint. Focus applies last when the focus indicator is visible.
On a joined Button, radius fields can change exposed corners while joins stay
square. The existing root shadow setter overrides the phase's shadow list
and its radii. Resetting that setter reveals the resolved phase shadows again.
Pass `NULL` or a valid record with `fields = 0` to clear a phase. Errors
preserve previous paint. Setting or clearing paint schedules a redraw and
emits no event.

[Retained groups](BUTTON_GROUP.md#retained-action-groups-in-c) ·
[Root shadow precedence](BRIDGE_SHADOWS.md)

## Configure copied paint in Python, JavaScript and TypeScript

Call `button_paint(phase, paint)` on each Button. Specify only the fields the
phase should replace. The six `ButtonPaintPhase` values match retained C.
Colors are packed as `0xRRGGBBAA`. An explicit empty shadow list suppresses
inherited shadows. Pass Python `None`, JavaScript/TypeScript `null`, or an
empty paint value to clear a phase. Older bridges can mount an unstyled Button
normally. Check `app.supports_button_paint()` before supplying a phase if
your app supports older bridges. Use a matching bridge and binding revision.

Python example using an inset shadow on the selected segment. The list is
copied when the `ButtonPaint` value is constructed.

```python
from cui_bridge import App, BoxShadow, ButtonPaint, ButtonPaintPhase, ShadowKind
from cui_bridge import button, button_group, column

with App(backend="none", title="View mode") as app:
    list_view = button("list").label("List")
    grid_view = button("grid").label("Grid")
    if app.supports_button_paint():
        pressed_shadow = BoxShadow.css(0, 1, 2, kind=ShadowKind.INSET)
        for segment in (list_view, grid_view):
            segment.button_paint(ButtonPaintPhase.HOVER, ButtonPaint(background_rgba=0x20658aff))
            segment.button_paint(ButtonPaintPhase.SELECTED, ButtonPaint(
                background_rgba=0x154467ff, foreground_rgba=0xffffffff,
                shadows=(pressed_shadow,),
            ))
    view = button_group("view").label("View mode").children(list_view, grid_view)
    view.selection("single", list_view).on_change(
        lambda event: print("Grid" if event.selected_buttons == (grid_view,) else "List"))
    app.mount(column().children(view)).step()
```

JavaScript example using the same joined control. The builder copies the
options and shadow list when `button_paint` is called.

```javascript
const {App, BoxShadow, ButtonPaintPhase, ShadowKind, button, button_group, column} = require('@cui/native');

const app = new App({backend: 'headless', title: 'View mode'});
try {
  const list = button('list').label('List');
  const grid = button('grid').label('Grid');
  if (app.supports_button_paint()) {
    const pressedShadow = BoxShadow.css(0, 1, 2, 0, 0x00000066, ShadowKind.INSET);
    for (const segment of [list, grid]) {
      segment.button_paint(ButtonPaintPhase.HOVER, {backgroundRgba: 0x20658aff});
      segment.button_paint(ButtonPaintPhase.SELECTED, {
        backgroundRgba: 0x154467ff, foregroundRgba: 0xffffffff, shadows: [pressedShadow],
      });
    }
  }
  const view = button_group('view').label('View mode').children(list, grid)
    .selection('single', list)
    .on_change(event => console.log(event.selectedButtons[0] === grid ? 'Grid' : 'List'));
  app.mount(column().children(view)).step();
} finally {
  app.dispose();
}
```

TypeScript exports the same `ButtonPaintPhase` values and a `ButtonPaint`
interface. Use an ES import from the Node package to access them. To interact
with either example in a native window, use an SDL-enabled bridge, set
`backend` to `"sdl"`, and call `run()` in place of `step()`.
[Build or install the language bindings](BINDING_BUILDERS.md)

## Configure copied paint in Go or Rust

The reporting range examples style joined segments and update a label on
selection. Both examples check the bridge capability at runtime before setting
the hover and selected phases. A segment can use up to eight shadow layers.

Go accepts a sparse `ButtonPaint` value. Use `ButtonPaint` on a builder or
`SetButtonPaint` for an error-returning update between frames. A nil field
inherits. An empty, non-nil `Shadows` slice suppresses inherited shadows.
Pass `ButtonPaint{}` to clear the entire phase.
[Go reporting range source](../bindings/go/examples/button_group/main.go)

```go
selected := uint32(0x154467ff)
text := uint32(0xffffffff)
err := week.SetButtonPaint(cui.ButtonPaintSelected, cui.ButtonPaint{
    BackgroundRGBA: &selected,
    ForegroundRGBA: &text,
})
```

Rust exposes `button_paint` on both `App` and `Builder`. Fields set to
`None` inherit. Use `Some(&[])` for an explicit empty shadow list. The
bridge copies borrowed shadow data during the call. Pass `None` or
`Some(ButtonPaint::default())` to clear the entire phase.
[Rust reporting range source](../bindings/rust/examples/button_group.rs)

```rust
app.button_paint(week, ButtonPaintPhase::Selected, Some(ButtonPaint {
    background_rgba: Some(0x154467ff),
    foreground_rgba: Some(0xffffffff),
    ..Default::default()
}))?;
```

From the repository root, run either example headlessly. Each selects Week
and prints the updated status label.

```sh
(cd bindings/go && go run ./examples/button_group)
cargo run --manifest-path bindings/rust/Cargo.toml --example button_group
```

To use an SDL window, build the native variant and pass `--font` with a TTF
or OTF path. For Go add `-tags cui_native` to `go run`. For Rust add
`--features native` before the argument separator `--`.
[Go host setup](GO_BUILDERS.md) · [Rust host setup](RUST_BUILDERS.md)

## Set backgrounds for Button states

Use `cui_button_surface_ex_v2` to set a solid or two-stop linear gradient on
an immediate C Button. Begin a frame with
`CUI_DRAW_V2_FEATURE_BACKGROUNDS` using the renderer's support query.
See the [software frame example](SOFTWARE_V2.md) and the
[SDL_Renderer opt-in](SDL_V2.md).

```c
#include "cui/cui_button_styles.h"

bool draw_gradient_save(cui_context *ui, cui_id id, const cui_theme *theme,
                        bool saving) {
    cui_background hover;
    if (!cui_background_make_linear(CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
            (cui_background_stop){{0.17f, 0.31f, 0.72f, 1}, 0},
            (cui_background_stop){{0.40f, 0.23f, 0.72f, 1}, 1}, &hover))
        return false;
    return cui_button_surface_ex_v2(ui, id, theme, cui_string("Save changes"),
        (cui_button_options){.variant = CUI_BUTTON_PRIMARY, .loading = saving},
        (cui_button_surface_v2_options){
            .backgrounds = {.hovered = &hover},
            .focus_mode = CUI_BUTTON_FOCUS_OUTER_RING,
        }, NULL);
}
```

The disabled background is independent. An enabled Button resolves a visible
focus override first, then selected/open, pressed, hovered, or normal. An
unspecified enabled state uses the normal override. Loading suppresses press
and hover paint and applies its existing opacity. If no override resolves, or
the frame uses V1 or has backgrounds disabled, the Button uses its ordinary
resolved fill. Set a transparent solid to clear that fill explicitly.

The Button copies descriptors before action callbacks. Invalid descriptors
fall back and set the corresponding bit in the optional `rejected_phases`
status. The normal override uses the instance bit. Surface styles still
control borders, text color, corners, opacity and shadows. The override
replaces only the root fill, using the final box and its resolved corners.
Activation uses the existing synchronous callback and boolean result.

Use `cui_button_group_surface_ex_v2` for joined immediate C segments.
Use `cui_bridge_button_set_background_v1` and
`cui_bridge_button_group_set_background_v1` for copied phase fills in retained C.
The Canvas gallery
offers a **Gradient fills** control with copyable immediate C usage. The
headless Button test checks state precedence, legacy fallbacks, callback
lifetimes and actual software gradient pixels.
[Joined background example](BUTTON_GROUP.md#set-state-backgrounds-on-joined-buttons) ·
[Retained C example](BRIDGE_DRAW_V2.md#use-draw-v2-in-an-sdl-window)
