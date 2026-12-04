# Clipboard

Use Clipboard to give a field or item its own copy button. It accepts fixed
text or reads the current value at activation. The themed button displays a
checkmark for two seconds after a successful write. Its accessible description
and optional tooltip say “Copied” during that interval. The accessible name
stays stable.

## Copy the current value

Register your application's `cui_platform` once with
`cui_set_edit_clipboard(ui, &platform)` before running the frame loop. The
platform needs `CUI_PLATFORM_CLIPBOARD` and `clipboard_set`. SDL apps can obtain
the interface through `cui_sdl3_clipboard_interface()`. The same registration
also serves ordinary editing shortcuts.

```c
#include "cui/cui_clipboard.h"

typedef struct {
    cui_clipboard_state clipboard;
    cui_hover_state tooltip;
    cui_str share_url;
    cui_clipboard_status last_copy;
} workspace_share;

static bool current_url(void *user, cui_str *value) {
    workspace_share *share = user;
    *value = share->share_url;
    return value->length != 0;
}

static void copy_finished(void *user, const cui_clipboard_event *event) {
    workspace_share *share = user;
    share->last_copy = event->status;
}

void draw_share_button(cui_context *ui, const cui_theme *theme, cui_rect viewport,
                       workspace_share *share) {
    cui_clipboard(ui, cui_id_from(ui, "copy-workspace-url"), theme, &share->clipboard,
                  (cui_clipboard_options){
                      .copy = {.get_value = current_url, .on_result = copy_finished,
                               .accessibility_label = cui_string("Copy workspace URL"),
                               .user = share},
                      .design_size = CUI_DESIGN_BASE,
                      .tooltip_state = &share->tooltip,
                      .tooltip_options = {.viewport = viewport, .width = 180},
                      .tooltip = cui_string("Copy workspace URL")});
}
```

Zero-initialize `workspace_share` and keep it alive across frames. Point
`share_url` at the current URL before submitting the button. For a constant,
set `.copy.value` and omit `get_value`. An explicit `.copy.platform` can
override the context clipboard for one control. Set `.copy.feedback_seconds`
to customize the delay. Use `copy_icon` and `copied_icon` for other named icons.
For custom children or an appearance built with `cui_button_paint`, submit
`cui_base_clipboard` inside the layout box with the same ID. The base control
registers the Button role and owns activation. Paint its current `copied` state
and keep children passive inside the trigger.

## Results and lifetime

Pointer, keyboard and targeted accessibility activation use the ordinary
Button input dispatcher. The control consumes admitted activations separately
from write success. After a successful write or while a write is pending,
further activations are consumed without sending another request. Disabled,
inert and absent controls never start writes. Only valid, NUL-free UTF-8 up to
64 KiB is accepted. Empty text is allowed if the provider accepts it.

Each write is observed as a commit on success or a lifecycle event on
failure. A synchronous provider and its result observer run during submission.
The supplier's value must remain readable through both calls. The observer
can copy the synchronous success value with `cui_component_event_copy_utf8`.
Options and userdata are borrowed for the submission. Each frame result reports
attempt and completion counts and the last reported status in that submission.
Reading it never repeats a side effect. Use either the callback or the result
for a given application side effect. Callbacks can update ordinary app state.
Recursive submission, context destruction and freeing active storage are
unsupported.

For a browser or another asynchronous host, set `.copy.write` to a writer
that copies request bytes before returning `CUI_CLIPBOARD_PENDING`. Save the
ticket with that owned request. On the UI thread between frames, call
`cui_clipboard_complete(state, ticket, success)` and wake the UI loop if it
returns true. The next eligible submission observes that completion once,
with the original activation evidence and byte count. No value bytes are
stored in the control for deferred delivery. If that submission also starts
a new write, its request status becomes the result's last status.

A missing, disabled or inert submission retires an outstanding write when
the control next submits. Call `cui_clipboard_cancel` when removing a control
if you also want to reject late completion immediately. This retires the ticket
and feedback in CUI. The host owns any cancellation of the clipboard operation.
Stop delivery before freeing or reinitializing the state, and submit it in one
context once per frame. Native loops should use `cui_get_redraw_schedule` and
include the time spent waiting in the next frame delta so the checkmark can
expire while idle.

The gallery adapts the immediate C API to browser permissions. Read clipboard
contents through the host service.

## Copy a workspace link in retained C

Create a `CUI_BRIDGE_CLIPBOARD` child in a Row, Column or supported slot, such
as a Notification’s Actions. Set the accessible name and tooltip with
`cui_bridge_set_text`, and give it the copy value with
`cui_bridge_clipboard_set_value_v1`. The bridge owns that string and reads it
on activation, so a model update can replace it between steps. Set the design
size and cursor through the shared bridge setters. SDL supplies the clipboard
on a native bridge app. The trigger becomes available once you set a value.
An explicitly empty value clears the clipboard when the host accepts it.

A Clipboard in a definite Row reserves its square trigger at the current
design size before a growing sibling wraps. This also works inside a fitting
Column. Showing the tooltip or copied checkmark leaves the trigger width fixed.
[Retained Row layout](RESPONSIVE_LAYOUT.md#fill-the-remaining-width-beside-a-fixed-pane)
Place a Clipboard directly below a filling preview in a definite Column to
reserve its trigger height as the window resizes.
[Standalone actions](RESPONSIVE_LAYOUT.md#use-standalone-actions-beside-a-filling-viewport)

Enable `cui_bridge_clipboard_set_capture_v1` to observe results. Pass
`CUI_BRIDGE_COLLECTION_CLIPBOARD_V2` to
`cui_bridge_poll_collection_notification_v2` after the step. A successful
write reports `CUI_BRIDGE_NOTIFY_COMMIT`, and a failure reports
`CUI_BRIDGE_NOTIFY_LIFECYCLE`. The `clipboard` payload carries status, byte
count and available input source and index. Its text is always empty. Older
polls skip the Clipboard records. A removed node’s queued results are discarded.
If the FIFO fills, the step returns `CUI_BRIDGE_CAPACITY`. The host write and
its visual feedback still follow the clipboard provider’s result.

The [workspace share example](../bindings/bridge/examples/clipboard_share.c)
opens a native window with a filling workspace-link preview and updates its
status label from the typed copy result.
Build the example from a source checkout with the
[native prerequisites](NATIVE_APP_STARTER.md#prerequisites) and an SDL-enabled
bridge. Pass a local font file when you launch it.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON -DCUI_BUILD_NATIVE=ON
cmake --build build --target bridge_clipboard_share_example
./build/bridge_clipboard_share_example /path/to/font.ttf
```

The immediate C API also supports custom artwork, a custom trigger body and
deferred providers. Dedicated Python, JavaScript, TypeScript, Go and Rust
Clipboard builders remain open.
