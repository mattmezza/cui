# Submit a retained text field

Input and InputGroup can opt into a separate Submit event in retained C.
Use it for search, renaming, or adding a record when the focused field receives
Enter. Use the existing Change event when you need to react to applied edits.
A read-only Input can submit its current value. A Form still owns validation
and any larger form action.

Call `cui_bridge_input_set_submit_notifications_v1(app, field, 1)` between
steps. The default is off. Pass zero to stop future capture. A Form uses the
handle of its actual Input or InputGroup. Settings-owned fields, multiline
editors and other composed or segmented fields keep their own behavior. The
Python, JavaScript, TypeScript, Go and Rust submit bindings remain open.

For the typed view, include `CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1` in the mask
passed to `cui_bridge_poll_value_notification_v1`. Check the advertised bit
and resolve the setter when loading a provider dynamically. One Submit is
queued per eligible non-repeated Enter, after any edits already applied at
that input position. The value is an owned copy in the queue and is copied
again into your buffer on successful poll. The input index and modifier
bits belong to the same frame as the notification. The flags qualify the
source, index and availability of text. An available empty string is a valid
submission. Composition, focus, disabled and inert behavior follow the
ordinary Input reducer.

A field queues its Submit records in input order, then its existing
aggregate Change with the final text, then any existing InputGroup addon
Click. Queue exhaustion reports `CUI_BRIDGE_CAPACITY` from the step and
keeps the enqueued prefix. Applied edits survive that error. Removing a field
drops its pending records under the normal stale-origin rule.

Choose one drain path. Extended legacy polling can return
`CUI_BRIDGE_EVENT_SUBMIT` for opted-in fields with the same copied string.
The Click-only poll, original V1 poll and typed masks without the Submit bit
consume and skip those records. Every view drains the same FIFO. Reading a
record performs no input action and invokes no callbacks.
[Full queue contract](BRIDGE_VALUE_NOTIFICATIONS.md)

## Run an editable search field

This program creates an Input and drains the negotiated queue after each
step. With no arguments it runs headless and prints `Submitted: Release notes`.
With a font path as its first argument, it uses an SDL-enabled provider to
show a window. Click the field, edit it, and press Enter to see each submitted
value. [Compiler and native dependencies](BINDING_BUILDERS.md#dependencies-and-compiler)

Save the C example as `input_submit.c`. From the repository root on Linux,
build and link it with the same bridge headers and library.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target cui_bridge
cc -std=c11 -Wall -Wextra -Iinclude input_submit.c -Lbuild -lcui_bridge -o input_submit
LD_LIBRARY_PATH="$PWD/build" ./input_submit
```

```c
#include <cui/cui_bridge.h>
#include <stdio.h>
#include <stdlib.h>

static void check(cui_bridge_status status) {
    if (status != CUI_BRIDGE_OK) {
        fprintf(stderr, "%s\n", cui_bridge_status_message(status));
        exit(EXIT_FAILURE);
    }
}

static cui_bridge_status drain(void *user) {
    cui_bridge_app *app = user;
    cui_bridge_notification_v1 event;
    uint32_t required;
    char text[4097];
    for (;;) {
        cui_bridge_status status = cui_bridge_poll_value_notification_v1(
            app, sizeof event, CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1,
            &event, text, sizeof text, &required);
        if (status == CUI_BRIDGE_EMPTY)
            return CUI_BRIDGE_OK;
        if (status != CUI_BRIDGE_OK)
            return status;
        if (event.kind == CUI_BRIDGE_NOTIFY_SUBMIT &&
            event.payload_kind == CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT &&
            (event.payload.input_submit.flags & CUI_BRIDGE_INPUT_SUBMIT_HAS_TEXT_V1))
            printf("Submitted: %s\n", text);
    }
}

int main(int argc, char **argv) {
    const int native = argc > 1;
    const cui_bridge_options options = {
        .struct_size = sizeof options,
        .abi_version = CUI_BRIDGE_ABI_VERSION,
        .backend = native ? CUI_BRIDGE_BACKEND_SDL : CUI_BRIDGE_BACKEND_NONE,
        .width = 480,
        .height = 240,
        .title_utf8 = "Search notes",
        .font_path_utf8 = native ? argv[1] : NULL,
    };
    if (!(cui_bridge_notification_value_payloads_v1() & CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1))
        return EXIT_FAILURE;
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    check(status);

    cui_bridge_node root, label, field;
    check(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", &root));
    check(cui_bridge_node_create(app, root, CUI_BRIDGE_LABEL, "prompt", &label));
    check(cui_bridge_set_text(app, label, "Search notes"));
    check(cui_bridge_node_create(app, root, CUI_BRIDGE_INPUT, "search", &field));
    check(cui_bridge_set_text(app, field, "Release notes"));
    check(cui_bridge_input_set_submit_notifications_v1(app, field, 1));

    if (native) {
        check(cui_bridge_run(app, drain, app));
    } else {
        check(cui_bridge_step(app, 0));
        cui_bridge_rect r;
        check(cui_bridge_node_bounds(app, field, &r));
        check(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, r.x + 10, r.y + 10));
        check(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, r.x + 10, r.y + 10));
        check(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0));
        check(cui_bridge_step(app, 0));
        check(drain(app));
    }
    cui_bridge_destroy(app);
    return EXIT_SUCCESS;
}
```
