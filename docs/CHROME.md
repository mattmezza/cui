# Window and pane chrome

`cui_status_bar` pins the left and right regions to their respective ends.
The center is centered in
the remaining space when both ends are present, right-aligned with only a left
region, and left-aligned otherwise. Regions accept borrowed text or arbitrary
callbacks with stable unique IDs. Callbacks receive 12px muted text defaults at
the standard density and retain ownership of their input and semantics.

The default bar has an independent `status_bar` background and
`status_bar_border`, an upper 1px border, 8px horizontal and 4px vertical padding,
and 8px gaps. Spacing scales with the theme's base font density. `style` replaces
the outer box; explicit content spacers remain. It is a passive group, not a
live announcement region; custom interactive children keep their own Tab stops.

Headless tests cover all four end-presence combinations, two same-frame widths,
all four themes, callback sizing/semantics, and duplicate-ID rejection.
The outer bar clips overflow. Custom content can cross its own region
boundary. Independent region clips and incremental style overrides remain
open.

## Share typography with window and status chrome

Set box text defaults on the surrounding Row or Column. Built-in labels in
both bars use its family, weight, italic, monospace, size, line height and
foreground. Letter spacing needs a provider that supports cluster tracking.
The scoped StatusBar wraps labels at the available width and grows for the
resulting lines in the current frame. Its default foreground is muted.

```c
#include "cui/cui_chrome.h"

void render_editor_status(cui_context *ui, const cui_theme *theme, uint32_t family) {
    const cui_chrome_item branch = { .id = cui_id_from(ui, "status-branch"),
                                     .text = CUI_STR("main") };
    const cui_chrome_item sync = { .id = cui_id_from(ui, "status-sync"),
                                   .text = CUI_STR("Syncing pending workspace changes") };
    const cui_chrome_item line = { .id = cui_id_from(ui, "status-line"),
                                   .text = CUI_STR("Ln 42, Col 8") };
    cui_begin_box(ui, 0, (cui_box){ .width = -1 });
    cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
        .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                  CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
        .style = { .family = family, .weight = CUI_TEXT_WEIGHT_SEMIBOLD },
        .font_size = 20, .line_height = 28,
    });
    cui_status_bar(ui, cui_id_from(ui, "editor-status"), theme,
                   (cui_chrome_region){ &branch, 1 },
                   (cui_chrome_region){ &sync, 1 },
                   (cui_chrome_region){ &line, 1 },
                   (cui_status_bar_options){ .name = CUI_STR("Editor status") });
    cui_end_box(ui);
}
```

Retained C uses `cui_bridge_set_text_defaults_v2` on the containing Row or
Column. Custom item callbacks receive the usual theme and can read the text
scope through `cui_get_text_defaults_v2`. Try **Shared typography** on
StatusBar or TitleBar in the gallery.

## Use a StatusBar below a growing viewport

Create the StatusBar and a viewport such as a TextView as direct children of
a retained Column with a definite width and height. The root Column gets both
dimensions from the window. A nested Column can fill a definite parent.

```c
/* viewport is a TextView and status is a StatusBar, created in that order. */
cui_bridge_set_visual_size(app, viewport, -1, -1);
cui_bridge_set_gap(app, column, 8);

cui_bridge_node sync;
if (cui_bridge_node_create(app, status, CUI_BRIDGE_ITEM, "sync", &sync) == CUI_BRIDGE_OK) {
    cui_bridge_set_text(app, sync, "Syncing pending workspace changes");
    cui_bridge_set_step_status(app, sync, 1); /* center; 0 is left, 2 is right */
}
```

The status labels wrap at their current allocated widths. The Column reserves
space for the tallest status label before sizing the viewport. Shorter labels
keep their natural width where space permits, and window resize or a label
update adjusts both sizes on the same frame. The viewport keeps its handle and
focus while it has room to render.

To add a caption above the StatusBar, put both inside a footer Column. Make
the footer and viewport siblings in the page Column. Give the footer a
definite width and a content-sized height. For a footer that spans the page,
call `cui_bridge_set_visual_size(app, footer, -1, 0)`. The page accounts for
the footer's padding and gap as well as the bar's wrapped height. For custom
immediate-mode item callbacks, the caller still owns the enclosing layout.

## Title Bar

`cui_title_bar` uses the source's fixed 34px height, 12px leading inset (80px
for native traffic lights), full-height 34px window-control slots, small window
SVGs, and vertical background gradient. The gradient starts at 55% title-bar /
45% application background and ends at the title-bar color; immutable bitmap
underlays preserve its position beneath children on the first frame. Fullscreen
native content receives the extra 12px leading inset. Multiple content items
share free space between them.
With scoped typography, built-in labels are single-line and the title lane
clips at its current bounds. The default bar remains 34px tall. Set a taller
`style` box for type that needs more vertical room.

A portable `cui_window_host` in the core platform interface reports decoration,
maximized/fullscreen state and supported actions. Browser, server-decorated and
native-traffic-light hosts omit duplicate window controls. Client-decorated hosts
render only supported controls. The optional close callback overrides host close.
Buttons expose explicit accessible names and keyboard activation. Title-area
pointer capture requests one move on the first motion, clears on release/cancel
or an outside press, and leaves child controls independent. Double clicks use
configurable time/distance thresholds because portable events do not yet carry
native click-count/preferences. Client-decoration secondary clicks request the
host window menu. The return value reports a performed action.

The SDL adapter exposes `cui_sdl3_window_interface` and
`cui_sdl3_set_decorated`. Window close requests stop the next poll without
invalidating the current frame. A decorated Cocoa window reports native
traffic lights. Borderless windows report client decorations, so the CUI
TitleBar shows the available window controls and uses the ordinary title
inset. Dummy/offscreen hosts expose only close. Native minimize, maximize and
restore may complete asynchronously. Non-Cocoa native hosts map title-bar
double-click to maximize/restore. The X11 test uses live SDL window flags and
injects the driver name for Cocoa and dummy cases. It checks title position
and control presence as decoration changes.

In the gallery, select **Native traffic lights** and clear **Fullscreen** to
try the simulated controls. They change the preview's window state.

Remaining TitleBar gaps: SDL does not expose drag initiation or a system-window
menu through this bridge; a host can provide those callbacks. macOS traffic-light
placement and system double-click preferences, Windows native hit-test control
areas, and window-manager-specific capabilities are not fully integrated. The
close override is portable rather than Linux-only. Custom box style replaces the
outer source style rather than implementing arbitrary incremental refinements.
Physical Cocoa traffic lights and platform window-manager behavior remain open.

### Place a TitleBar above a filling document

Create a `CUI_BRIDGE_TITLE_BAR`, a `CUI_BRIDGE_TEXT_VIEW` and a
`CUI_BRIDGE_STATUS_BAR` in that order inside a definite retained Column. Add
one `CUI_BRIDGE_ITEM` to the TitleBar for the window title. Set the TextView
to take the space between the bars.

```c
cui_bridge_set_visual_size(app, document, -1, -1);
cui_bridge_set_gap(app, page, 8);
```

The Column reserves 34 logical pixels for the TitleBar plus the StatusBar's
current wrapped height. The document takes the remaining height on the first
frame and on every resize. To display a wrapping subtitle below the title,
place both in a header Column sized `(-1, 0)`. The page reserves the title,
subtitle and header gap together at the current width.
