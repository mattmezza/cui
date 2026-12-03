# SDL system appearance observation

`cui_sdl3_appearance` returns a copied, portable `cui_platform_appearance` on
 the main thread. Creation queries the real SDL system theme and starts revision
at 1. `cui_sdl3_poll` consumes system-theme notifications, re-queries SDL, increments
the revision (saturating at UINT64_MAX), and requests Core redraw. Idle polling
keeps the revision stable. Notifications contain no theme payload; repeated
notifications may produce the same appearance with a new revision. Poll retains
its usual continue/quit return contract. No callback or UI pointer is retained.

`CUI_APPEARANCE_SYSTEM_THEME` indicates API/notification availability, including
when the answer is `CUI_SYSTEM_APPEARANCE_UNKNOWN`. Unknown does not mean light:
the application must choose its own fallback or retain its last known choice.
The SDL notification reports the color scheme. Applications can observe contrast
and motion separately through the optional Linux settings observer below. The
adapter returns snapshots for the application to apply.

SDL has a process-global event queue. The backend which polls a notification
consumes it; this is not per-window multicast. Applications with several SDL
backends should designate an event owner and distribute its copied appearance
snapshot to other windows. Revisions are local to each backend instance and reset
on recreation; do not compare them across instances or after saturation.

A native Theme application can map the observation explicitly:

```c
/* After normal cui_sdl3_poll(host, ui), on the main thread. */
cui_platform_appearance appearance;
if (cui_sdl3_appearance(host, &appearance) &&
    appearance.revision != last_observation_revision) {
    last_observation_revision = appearance.revision;
    if (appearance.appearance != CUI_SYSTEM_APPEARANCE_UNKNOWN)
        preferences.dark = appearance.appearance == CUI_SYSTEM_APPEARANCE_DARK;
    /* Application revision also accounts for explicit preference changes. */
    if (preferences.revision != UINT64_MAX) preferences.revision++;
    cui_theme_host_update(&resolved, &registry, selection, preferences, 16);
}
```

Initialize the caller's revision sentinel to zero for first resolution; define
an explicit unknown fallback in `preferences.dark`. `selection.mode` may remain
`CUI_THEME_FORCE_LIGHT`/`CUI_THEME_FORCE_DARK`: observation updates the system
preference input but does not overwrite that selection. Registry/Theme headers
and linkage are only needed by the application using this example.

Provenance: repository SDL fetch pin
`7f3ae3d57459e59943a4ecfefc8f6277ec6bf540`,
[SDL video source](https://github.com/libsdl-org/SDL/blob/7f3ae3d57459e59943a4ecfefc8f6277ec6bf540/src/video/SDL_video.c)
updates system state before sending the notification;
[pinned event definitions](https://github.com/libsdl-org/SDL/blob/7f3ae3d57459e59943a4ecfefc8f6277ec6bf540/include/SDL3/SDL_events.h)
provide a common event without appearance data.
[Official API documentation](https://wiki.libsdl.org/SDL3/SDL_GetSystemTheme)
requires main-thread use and SDL 3.2.0 or newer. Validation uses installed SDL
3.4.18. Driver/desktop support varies; this does not claim every OS discovers a
known theme, or validate a physical desktop preference change.

`tests/integration/test_sdl3_appearance.c` uses actual SDL dummy/software drivers,
compares the initial observation with `SDL_GetSystemTheme`, queues two real SDL
notifications, and checks monotonic revision/redraw, idle stability, null-output
atomicity and destruction/recreation. It does not fabricate light/dark data.
## Linux contrast and reduced motion

Configure the root CMake build with `-DCUI_BUILD_LINUX_PREFERENCES=ON` to enable
the observer in the Linux SDL3 adapter. This requires the GIO development
package (`gio-2.0` through pkg-config). The desktop session needs a Settings
portal that publishes the applicable `org.freedesktop.appearance` keys.
The feature is off by default. Installed static consumers using
`pkg-config --libs --static cui-sdl3` obtain the extra GIO link flags from that
build's package metadata.
[XDG Settings portal](https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.Settings.html)

Call `cui_sdl3_observe_accessibility_preferences_v1(host)` once on the main
thread after creating the adapter. It starts a worker with a private connection
to the session bus. The worker reads the current settings and listens for
updates. Query its copied state on the main thread after polling:

```c
cui_platform_accessibility_preferences_v1 system;
if (cui_sdl3_accessibility_preferences_v1(host, &system)) {
    if (system.known & CUI_SYSTEM_PREFERENCE_HIGH_CONTRAST)
        preferences.high_contrast = system.high_contrast;
    if (system.known & CUI_SYSTEM_PREFERENCE_REDUCED_MOTION)
        preferences.reduced_motion = system.reduced_motion;
}
cui_set_reduced_motion(ui, preferences.reduced_motion);
```

Here `preferences` is the application's `cui_theme_host_preferences`. If it
changes, increment its revision and call `cui_theme_host_update` to resolve the
palette and theme motion tokens. The example below keeps the last known value
for each field when that field becomes unknown. The application can also supply
its own defaults or overrides.

A successful start can initially produce a snapshot with an empty `known` mask.
Only inspect fields tagged in that mask. Missing keys and portal loss can leave
settings unknown. The observer follows the portal's rule that unrecognized
numeric values carry no preference. A snapshot starts at revision 1 and
increments on changes to knownness or values, saturating at `UINT64_MAX`.
Treat the copy as the latest snapshot because several updates can occur between
two polls. Getter failure leaves the output unchanged. On builds without the
option the observer calls return `false`.

A changed snapshot queues an SDL wake event. The owning adapter's poll requests
a redraw, including after `SDL_WaitEvent(NULL)` wakes. Use the same event-owning
adapter to observe and poll, and distribute the copy to any other windows. The
adapter cancels pending reads and stops the worker at destruction or when
`cui_sdl3_stop_observing_accessibility_preferences_v1` is called on the owner
thread. Stopping discards the snapshot and pending wakes. Restarting reuses the
window's wake event and starts a fresh revision. The window owns the optional
observer state from the first start attempt until destruction. The SDL host
keeps its V1 layout. Portal restarts can be observed within the current session
bus.

## Compiled native consumer

`examples/system_theme/main.c` is a complete application, defaulting to Follow
System with a light fallback for an initially unknown appearance. Later unknown
observations retain the last known preference. Two custom named themes are loaded
through the actual ThemeSet importer into owned bounded registry entries. Sidebar,
content, palette status and three real buttons expose Follow System, Always Light
and Always Dark. Notifications update the system preference while retaining an
explicit mode choice; selecting Follow System later uses the newest observation.
Application state must stay at a stable address because its registry borrows inline
entry storage. State transitions reject stale generations, invalid enums and
revision overflow without applying partial changes.

The static scene blocks on `SDL_WaitEvent(NULL)` when Core needs no redraw. SDL
leaves the notification queued for the adapter to dispatch; there is no periodic
polling spin. A finite `--frames` mode deliberately renders consecutive frames
for reproducible smoke/capture and does not wait. An application adding timed
animations must replace indefinite waiting with its earliest animation deadline.
With Linux preference observation enabled, a high-contrast request applies
CUI's high-contrast palette while keeping the selected light/dark mode. The
original selection applies again when the request clears. Reduced motion updates
both the theme's motion tokens and the Core context. When the adapter has no
answer, the example retains its existing setting.

Build and run the example with optional observation enabled:

```sh
cmake -S . -B build -DCUI_BUILD_LINUX_PREFERENCES=ON
cmake --build build --target cui_system_theme
build/cui_system_theme --font third_party/inter/Inter-Regular.otf
```

`tests/integration/test_system_theme_app.c` compiles the same original example
state/frame functions with its native entry point disabled. It tests actual
Core button activation, palette changes, unknown/stale/invalid observations,
explicit modes, reduced motion and bounded revision failure. The headless
translation links to `cui` and can run under WASI.
`tests/integration/test_sdl3_linux_preferences.c` runs a fake Settings portal on
a private session bus with SDL's dummy video driver. It verifies the initial
read, live updates, wake-up, invalid or missing settings, reconnection and
destruction during startup. Real desktop preference changes remain to be tested.

At the adapter revision saturation boundary, the example still accepts a changed
appearance with the same UINT64_MAX observation revision. Identical saturated
observations remain idle. The separate application preference revision is checked
before every transition; if that sequence itself reaches UINT64_MAX, further
changes reject atomically and the native entry point exits with its update error.
Repeated equal appearances at saturation cannot reveal distinct OS notifications.

## Retained C apps

Call `cui_bridge_follow_system_theme_v1` on the owner thread after creating an
SDL app. Pass one light preset index and one dark preset index. The existing
`cui_bridge_theme_preset_count` and `cui_bridge_theme_preset_name` enumerate
presets; `cui_theme_preset_is_dark` classifies them in C. For an app that stores
its palette pair in settings, a single function can wire the three appearance choices.

```c
#include <cui/cui_bridge.h>

enum appearance_choice { FOLLOW_SYSTEM, ALWAYS_LIGHT, ALWAYS_DARK };

cui_bridge_status apply_appearance(cui_bridge_app *app, enum appearance_choice choice,
                                   uint32_t light_preset, uint32_t dark_preset) {
    switch (choice) {
    case FOLLOW_SYSTEM:
        return cui_bridge_follow_system_theme_v1(app, light_preset, dark_preset);
    case ALWAYS_LIGHT:
        return cui_bridge_set_theme_preset(app, light_preset);
    case ALWAYS_DARK:
        return cui_bridge_set_theme_preset(app, dark_preset);
    }
    return CUI_BRIDGE_INVALID_ARGUMENT;
}
```

Both `cui_bridge_step` and `cui_bridge_run` apply the observed palette before
building the frame. The app needs no extra timer, callback or poll. The existing
`cui_bridge_get_theme_preset` returns the selected index, which the app can
display alongside its persisted appearance choice. A newly enabled Follow System uses
the light preset when SDL reports an unknown scheme. Once enabled, an unknown
observation holds the current direction, including when updating the palette pair.
A successful explicit palette selection cancels Follow System, including when
selecting the current index. Invalid pairs and unavailable observations
leave the app's configuration intact.

### Follow contrast and reduced motion

On Linux, enable `CUI_BUILD_LINUX_PREFERENCES` and opt in on the owner thread
between frames. The two flags work independently.

```c
cui_bridge_status status = cui_bridge_follow_system_accessibility_v1(
    app, CUI_BRIDGE_SYSTEM_HIGH_CONTRAST | CUI_BRIDGE_SYSTEM_REDUCED_MOTION);
```

High contrast temporarily applies CUI's built-in high-contrast palette. Explicit
preset changes and Follow System light/dark updates can continue while it is
active. The latest selected preset resumes when high contrast clears.
`cui_bridge_get_theme_preset` keeps reporting that selection. Reduced motion
updates the Core context for controls that honor its motion preference.

`cui_bridge_get_active_system_accessibility_v1` returns the bits currently
applied. Each preference starts off while its setting is unknown, then keeps
its last known value through a temporary portal outage. Pass zero to stop
following both settings, restore the selected palette and release the observer.
Unsupported nonzero requests return `CUI_BRIDGE_BACKEND_UNAVAILABLE`.
The bridge applies updates before composition in both `cui_bridge_step` and
`cui_bridge_run`.

Build the retained example, then change the desktop settings while its window
is open. Focus the name input to see the caret respond to reduced motion.

```sh
cmake -S . -B build -DCUI_BUILD_BRIDGE=ON -DCUI_BUILD_LINUX_PREFERENCES=ON
cmake --build build --target bridge_system_preferences_example
build/bridge_system_preferences_example third_party/inter/Inter-Regular.otf
```

Tests verify the C policy headlessly and use a private session bus with real
SDL to check manual steps and the run loop. Physical desktop verification
remains open. Python, JavaScript, TypeScript, Go and Rust builders expose manual
palette choices. System preference opt-ins are C APIs.
