# Draw V2 in retained C apps

The C bridge can compose its retained tree into Draw V2. SDL apps can let the
bridge query and present through their SDL_Renderer. Apps that own presentation
can receive the same frame's draw list from a `CUI_BRIDGE_BACKEND_NONE` app.
Both entry points are in `<cui/cui_bridge_draw_v2.h>`. Ordinary bridge apps
start in Draw V1.

## Use Draw V2 in an SDL window

Set the mode after creating the app and before stepping or running it. The
bridge queries the initialized renderer at enable time and again after polling
each frame. Passing `0` restores V1. A failed switch preserves the previous
mode. If the renderer cannot support a selected V2 frame, the bridge returns
the error and leaves the selection in place for a later retry.

Save this as `retained_v2.c` to try a native window with a gradient Button.

```c
#include <cui/cui_bridge_draw_v2.h>
#include <stdio.h>

static cui_bridge_status style_save(cui_bridge_app *app, cui_bridge_node save) {
    const cui_background_stop start = {
        cui_background_color_from_srgba8((cui_color){31, 73, 155, 255}), 0};
    const cui_background_stop end = {
        cui_background_color_from_srgba8((cui_color){104, 49, 164, 255}), 1};
    cui_background paint;
    if (!cui_background_make_linear(CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
                                    start, end, &paint))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    return cui_bridge_button_set_background_v1(app, save, CUI_BRIDGE_BUTTON_PAINT_INSTANCE_V1,
                                                &paint);
}

static cui_bridge_status on_frame(void *user) {
    cui_bridge_app *app = user;
    cui_bridge_event event;
    while (cui_bridge_poll_event(app, &event) == CUI_BRIDGE_OK) {
        if (event.type == CUI_BRIDGE_EVENT_CLICK)
            puts("Saved changes");
    }
    return CUI_BRIDGE_OK;
}

int main(int argc, char **argv) {
    if (argc != 2)
        return 2;
    const cui_bridge_options options = {
        .struct_size = sizeof options,
        .abi_version = CUI_BRIDGE_ABI_VERSION,
        .backend = CUI_BRIDGE_BACKEND_SDL,
        .width = 360,
        .height = 200,
        .title_utf8 = "Retained Draw V2",
        .font_path_utf8 = argv[1],
    };
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    cui_bridge_node row, save;
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_sdl_draw_v2(app, 1);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "root", &row);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_node_create(app, row, CUI_BRIDGE_BUTTON, "save", &save);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_text(app, save, "Save changes");
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_button_variant(app, save, CUI_BRIDGE_BUTTON_PRIMARY);
    if (status == CUI_BRIDGE_OK)
        status = style_save(app, save);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_run(app, on_frame, app);
    cui_bridge_destroy(app);
    if (status == CUI_BRIDGE_CLOSED)
        return 0;
    fprintf(stderr, "%s\n", cui_bridge_status_message(status));
    return 1;
}
```

On Linux with the native SDL and text dependencies installed, build and run
from the repository root.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON -DCUI_REQUIRE_NATIVE=ON
cmake --build build --target cui_bridge
cc -std=c11 -Iinclude retained_v2.c -Lbuild -Wl,-rpath,"$PWD/build" -lcui_bridge -o retained_v2
./retained_v2 third_party/inter/Inter-Regular.otf
```

The SDL route uses a bounded CPU frame and uploads it to the SDL_Renderer
window backbuffer. Its availability and limits follow the actual renderer,
output size and display density. [SDL adapter contract](SDL_V2.md)

## Style Button states and joined segments

Use the existing `CUI_BRIDGE_BUTTON_PAINT_*_V1` phases. `INSTANCE` sets the
normal fill. `cui_bridge_button_set_background_v1` copies the brush before
returning, so stack storage is sufficient. The same setter works on a named
Dialog or AlertDialog Footer Button and a Notification action.

`cui_bridge_button_group_set_background_v1` supplies a shared phase for
the group's segments. A Button can override an individual phase. Clearing it
with `NULL` exposes the shared value again. An explicit transparent brush
makes that phase's fill transparent. Gradients follow each segment's bounds and keep
joined edges square. State precedence follows the immediate Button surface.
[Button backgrounds](BUTTON_STYLES.md#set-backgrounds-for-button-states)

The bridge allocates a six-phase palette when a node first receives a brush
and releases it when the last phase is cleared or the node is removed. Joined
groups share one lazily allocated scratch buffer per app. Draw V1 and Draw V2
with backgrounds disabled use the ordinary scalar fill. Paint changes leave
selection, layout and event dispatch on the existing path.

## Style each part of a retained Switch

After creating a Switch, set independent fills for its track and thumb.
The same setter accepts a built-in Settings Switch or a keyed DataTable
Switch. Enable Draw V2 through one of the host paths in this guide.

```c
#include <cui/cui_bridge_draw_v2.h>

static bool style_switch(cui_bridge_app *app, cui_bridge_node control) {
    cui_background track, thumb;
    if (!cui_background_make_linear(
            CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
            (cui_background_stop){{0.10f, 0.28f, 0.82f, 1}, 0},
            (cui_background_stop){{0.37f, 0.13f, 0.78f, 1}, 1}, &track) ||
        !cui_background_make_solid((cui_background_color){1, 1, 1, 1}, &thumb))
        return false;
    return cui_bridge_switch_set_background_v1(
               app, control, CUI_BRIDGE_SWITCH_BACKGROUND_TRACK_V1,
               CUI_STATE_BACKGROUND_SELECTED, &track) == CUI_BRIDGE_OK &&
           cui_bridge_switch_set_background_v1(
               app, control, CUI_BRIDGE_SWITCH_BACKGROUND_THUMB_V1,
               CUI_STATE_BACKGROUND_NORMAL, &thumb) == CUI_BRIDGE_OK;
}
```

The bridge copies each fill. Use `NULL` to clear one part and phase. The
per-node storage is allocated on the first authored fill and released when
the final fill is cleared or the Switch is removed. Draw V1 and V2 frames
without backgrounds use the ordinary fills. Switch change notifications and
Settings reset behavior keep their usual timing. A DataTable cell draws
its own focus cue and suppresses the nested Switch focus fill.
[Switch phase resolution](CONTROLS.md#style-the-track-and-thumb-by-state)

## Style a retained Checkbox indicator

Call `cui_bridge_checkbox_set_background_v1` with the Checkbox handle and a
`CUI_STATE_BACKGROUND_*` phase. It works on ordinary nodes, Settings fields
and keyed DataTable cells. The bridge copies the brush, and `NULL` clears one
phase. On a Draw V2 frame with backgrounds enabled, the fill goes on the
indicator square. The retained Checkbox stores a Boolean. Its ordinary
notification reports the applied value.

```c
#include <cui/cui_bridge_draw_v2.h>

bool style_checkbox(cui_bridge_app *app, cui_bridge_node control) {
    cui_background selected;
    return cui_background_make_solid((cui_background_color){0.20f, 0.18f, 0.68f, 1}, &selected) &&
           cui_bridge_checkbox_set_background_v1(
               app, control, CUI_STATE_BACKGROUND_SELECTED, &selected) == CUI_BRIDGE_OK;
}
```

## Style retained Toggles

Use `cui_bridge_toggle_set_appearance_v1` to choose Ghost or Outline and a
focus paint policy. The legacy policy draws a ring in keyed DataTable cells.
`CUI_BRIDGE_TOGGLE_FOCUS_RING_V1` also enables a visible-focus background.
`CUI_BRIDGE_TOGGLE_FOCUS_NONE_V1` suppresses both focus treatments and keeps
the Toggle keyboard-focusable. Appearance works on Draw V1.

The Draw V2 setter copies one phase for an ordinary Toggle or a keyed
DataTable cell Toggle. Pass `NULL` to clear a phase. The typed Boolean
change queue still reports each applied change. Use the immediate C group
presenter for joined Toggle segments.

```c
#include <cui/cui_bridge_draw_v2.h>

cui_bridge_status style_pin_toggle(cui_bridge_app *app, cui_bridge_node toggle) {
    cui_bridge_status status = cui_bridge_toggle_set_appearance_v1(
        app, toggle, CUI_BRIDGE_TOGGLE_OUTLINE_V1, CUI_BRIDGE_TOGGLE_FOCUS_RING_V1);
    if (status != CUI_BRIDGE_OK)
        return status;
    cui_background fill;
    if (!cui_background_make_solid((cui_background_color){0.70f, 0.84f, 1, 1}, &fill))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    return cui_bridge_toggle_set_background_v1(
        app, toggle, CUI_STATE_BACKGROUND_SELECTED, &fill);
}
```

The appearance and background setters are currently C APIs.
[Immediate C Toggle guide](CONTROLS.md#style-the-toggle-surface-by-state)

## Style retained Radio indicators

Use `cui_bridge_radio_group_set_background_v1` to set one phase for all
current and future options. Use `cui_bridge_radio_set_background_v1` on
a standalone Radio or a direct RadioGroup Item. The Item fill takes precedence
for its phase. Passing `NULL` clears that phase and reveals the shared group
fill when available. Call the setters on the app owner thread between steps.
The bridge copies the brushes, allocates group rendering scratch on demand,
and releases the scratch when the app is destroyed.

```c
#include <cui/cui_bridge_draw_v2.h>

bool style_delivery_radios(cui_bridge_app *app, cui_bridge_node group,
                           cui_bridge_node priority_item) {
    cui_background standard, priority;
    if (!cui_background_make_solid((cui_background_color){0.16f, 0.25f, 0.70f, 1},
                                   &standard) ||
        !cui_background_make_solid((cui_background_color){0.57f, 0.14f, 0.53f, 1},
                                   &priority))
        return false;
    return cui_bridge_radio_group_set_background_v1(
               app, group, CUI_STATE_BACKGROUND_SELECTED, &standard) == CUI_BRIDGE_OK &&
           cui_bridge_radio_set_background_v1(
               app, priority_item, CUI_STATE_BACKGROUND_SELECTED, &priority) == CUI_BRIDGE_OK;
}
```

The fills appear when the frame enables Draw V2 backgrounds. Continue polling
the same applied selection notifications after stepping the app. These
setters are available in retained C. The language builders use the ordinary
indicator fills.
[Immediate C example](RADIO_GROUP.md#style-the-indicators-by-state)

## Style retained Sliders

Use the [shared shadow targets](BRIDGE_PART_SHADOWS.md#slidermodel-track-fill-and-thumb-faces)
for the track, fill and thumb faces in either draw-list version.

Use `cui_bridge_slider_set_palette_v1` to copy a [base palette](SLIDER_PALETTE.md#use-a-palette-on-a-retained-slider)
for the bar, thumb and ring. Use a phase brush to override one of its
painted surfaces when Draw V2 backgrounds are enabled.

Set a phase for any of the typed Slider's `TRACK`, `FILL`, `START_THUMB`
and `END_THUMB` parts with `cui_bridge_slider_set_background_v1`. Create
the control with `cui_bridge_slider_model_create_v1`. Thumb paint goes on
the inner surfaces. The setter copies the brush and `NULL` clears one
phase. Setting paint leaves pending requests and acceptance receipts intact.

```c
#include <cui/cui_bridge_draw_v2.h>

cui_bridge_status style_delivery_slider(cui_bridge_app *app, cui_bridge_node slider) {
    cui_background accent;
    if (!cui_background_make_linear(
            CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
            (cui_background_stop){{0.04f, 0.48f, 0.83f, 1}, 0},
            (cui_background_stop){{0.64f, 0.12f, 0.84f, 1}, 1}, &accent))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    return cui_bridge_slider_set_background_v1(
        app, slider, CUI_BRIDGE_SLIDER_FILL, CUI_STATE_BACKGROUND_NORMAL, &accent);
}
```

Use the existing versioned request API to poll and accept values after
stepping the app. The setter is retained C only.
[Immediate C example](STYLED_SLIDER_MODEL.md#style-the-track-fill-and-thumbs-by-state)

## Style retained Progress

The track and fill accept independent brushes on a `CUI_BRIDGE_PROGRESS`
node. The setter copies the brush. Pass `NULL` to clear the part. Enable
Draw V2 backgrounds in the app before presentation. The themed solid
colors remain available on Draw V1.

```c
#include <cui/cui_bridge_draw_v2.h>

cui_bridge_status configure_upload_bar(cui_bridge_app *app, cui_bridge_node progress) {
    cui_background fill;
    if (!cui_background_make_linear(
            CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
            (cui_background_stop){{0.03f, 0.58f, 0.77f, 1}, 0},
            (cui_background_stop){{0.64f, 0.12f, 0.82f, 1}, 1}, &fill))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_bridge_status status = cui_bridge_progress_set_background_v1(
        app, progress, CUI_BRIDGE_PROGRESS_FILL_V1, &fill);
    if (status != CUI_BRIDGE_OK)
        return status;
    return cui_bridge_progress_set_motion_v1(
        app, progress, CUI_BRIDGE_PROGRESS_ANIMATED_V1, 0.24);
}
```

Motion also works on Draw V1. These settings are available through the C API.
[Progress value and loading guide](PROGRESS.md#retained-c)

## Style a retained Command palette

Use `cui_bridge_command_set_background_v1` on a Command for its normal or
disabled frame fill. Use it on an action Item for its normal, selected or
disabled result fill. The bridge copies each brush. Clearing a phase restores
that phase's theme fill. One Item's style tracks it through filtering and
grouping. [Palette style guide](COMMAND.md#style-the-frame-and-results)

## Present to a software target you own

Use this after creating a bridge app with `CUI_BRIDGE_BACKEND_NONE`, mounting
its root and creating a `cui_software` target sized for the app. Re-query the
target before stepping, including after changes to the target size. The list
borrows commands and resources from the bridge. Render it synchronously
before mutating the app or starting another step.

```c
#include <cui/cui_bridge_draw_v2.h>
#include <cui/cui_software.h>

static bool paint(cui_bridge_app *app, cui_software *renderer, float dt) {
    cui_software_v2_info support = {.size = sizeof support};
    if (cui_software_query_v2(renderer, &support) != CUI_OK)
        return false;
    const cui_frame_v2_options frame = {
        .size = sizeof frame,
        .support = support.draw,
        .required_features = CUI_DRAW_V2_FEATURE_BACKGROUNDS,
    };
    cui_draw_list_v2 draw;
    if (cui_bridge_step_draw_v2(app, dt, &frame, &draw) != CUI_BRIDGE_OK)
        return false;
    return cui_software_render_v2(renderer, &draw, (cui_color){0, 0, 0, 255},
                                  &support.defaults) == CUI_OK;
}
```

Give the target a font when the retained tree emits text, and link
`cui_software` alongside `cui_bridge`. A failed bridge step clears its list.
An admission failure leaves input queued. Once a frame starts, a later draw
error can leave events and UI state changes from the admitted frame. Poll the
ordinary bridge event queue as usual. Drawing or reading the returned list
does not dispatch events.

The language builders expose their existing solid paint APIs. Draw V2 mode
selection and background authoring are currently exposed in C.
