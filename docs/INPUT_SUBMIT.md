# Submit a retained text field

Input and InputGroup can opt into a separate Submit event in retained C,
Python, JavaScript, TypeScript, Go and Rust.
Use it for search, renaming, or adding a record when the focused field receives
Enter. Use the existing Change event when you need to react to applied edits.
A read-only Input can submit its current value. A Form still owns validation
and any larger form action.

A Form uses its actual Input or InputGroup. Settings-owned fields, multiline
editors and other composed or segmented fields keep their own behavior.

## Enable capture in retained C

Call `cui_bridge_input_set_submit_notifications_v1(app, field, 1)` between
steps. The default is off. Pass zero to stop future capture.

For the typed view, include `CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1` in the mask
passed to `cui_bridge_poll_value_notification_v1`. Check the advertised bit
and resolve the setter when loading a provider dynamically. One Submit is
queued per eligible non-repeated Enter, after any edits already applied at
that input position. For plain fields the queue owns the snapshot, which
is copied again into your buffer on successful poll. The input index and modifier
bits belong to the same frame as the notification. The flags qualify the
source, index and availability of text. An available empty string is a valid
submission. Composition, focus, disabled and inert behavior follow the
ordinary Input reducer.

A field queues its Submit records in input order, then its existing
aggregate Change with the final text for a plain field, then any existing
InputGroup addon Click. Password fields omit text in both Submit and Change,
and clear the Submit text-presence flag. An owner can explicitly read the
live password after step. [Password field setup](INPUT.md#mask-a-retained-c-password-field)

Queue exhaustion reports `CUI_BRIDGE_CAPACITY` from the step and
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

## Handle Submit in Python, JavaScript or TypeScript

Probe once with `app.supports_input_submit()` when supporting more than one
bridge version. `field.on_submit(handler)` enables capture and retains the
handler on that field. It runs on the app thread when the builder drains
the queue after a step. The handler receives the same copied
`InputSubmitNotificationV1` as a manual poll, including the text at Enter
and any available keyboard source, frame-local event index and modifiers.
In Python read `event.event_index` and `event.frame_sequence`. In JS and TS
read `event.eventIndex` and `event.frame` (a bigint). An empty submission
contains an empty string.

For manual delivery, use `field.capture_submit()`. After Python `app.step()`,
iterate `app.poll_interaction_notifications_v1()`. After JS or TS
`app.step_only()`, call `app.poll_interaction_notification_v1()` until it
returns `undefined`. Check `event.kind == "input-submit"` to read the typed
record. Manual and callback drains consume the same records. Use one path
for each action. `field.capture_submit(false)` (`False` in Python) stops
future capture while previously queued records remain available.

These examples create a search box and show each submitted query in a status
label. Start with the [Python or Node build and import instructions](BINDING_BUILDERS.md#dependencies-and-compiler).
Run either script without arguments for a headless check. Pass a font path as
the first argument to use an SDL-enabled provider and open the app.

### Python search box

```python
import sys

from cui_bridge import App, column, input, label

font = sys.argv[1] if len(sys.argv) > 1 else None
with App(backend="sdl" if font else "none", font_path=font, title="Search") as app:
    if not app.supports_input_submit():
        raise RuntimeError("This example requires Input Submit support")
    status = label("Press Enter to search")

    def submit(event):
        if event.text is not None:
            status.label(f"Submitted: {event.text}")
            print(f"Submitted: {event.text}")

    query = input("query", "Release notes").on_submit(submit)
    app.mount(column().children(query, status))
    if font:
        app.run()
    else:
        app.step()
        x, y, _, h = app.bounds(query)
        app.queue_pointer("down", x + 10, y + h / 2)
        app.queue_pointer("up", x + 10, y + h / 2)
        app.queue_key("down", "enter")
        app.step()
        assert app.dispatch() == 1
```

### JavaScript search box

```javascript
const assert = require('node:assert/strict');
const {App, column, input, label} = require('@cui/native');

const fontPath = process.argv[2];
const app = new App({backend: fontPath ? 'sdl' : 'headless', fontPath, title: 'Search'});
try {
  if (!app.supports_input_submit()) throw new Error('This example requires Input Submit support');
  const status = label('Press Enter to search');
  const query = input('query', 'Release notes').on_submit(event => {
    if (event.text !== undefined) {
      status.label(`Submitted: ${event.text}`);
      console.log(`Submitted: ${event.text}`);
    }
  });
  app.mount(column().children(query, status));
  if (fontPath) {
    app.run();
  } else {
    app.step_only();
    const {x, y, height} = query.bounds();
    app.pointer('down', x + 10, y + height / 2).pointer('up', x + 10, y + height / 2);
    assert.equal(app.key('down', 'enter').step(), 1);
  }
} finally {
  app.dispose();
}
```

### TypeScript handler

Use the same Node host and replace the field and handler declarations with
the following. The callback argument is inferred when omitted.

```typescript
import {input, label, type InputSubmitNotificationV1} from '@cui/native';

const status = label('Press Enter to search');
const query = input('query', 'Release notes').on_submit((event: InputSubmitNotificationV1) => {
  if (event.text !== undefined) status.label(`Submitted: ${event.text}`);
});
```

## Handle Submit in Go or Rust

In Go, probe `app.SupportsInputSubmit()`. Configure callback delivery with
`field.OnSubmit(handler)` and read `event.Text`, `event.EventIndex` and
`event.Modifiers`. Test the pointers before dereferencing. In Rust, probe
`app.supports_input_submit()` and register the handler with
`builder.on_submit(handler)` or `app.on_input_submit(field, handler)`.
Read `event.text()`, `event.event_index` and `event.modifiers`. Clone a
Rust snapshot if you need it after the handler returns.

For manual polling use `field.CaptureSubmit(true)` in Go or
`builder.capture_submit(true)` in Rust. After Step, read
`PollInteractionNotificationV1` or `poll_interaction_notification_v1` and
look for `InputSubmit`. Pass false to the capture setter to stop recording
future Enters. Pending events remain queued. Use one drain path for each
side effect.

### Go search box

Save this as `main.go` in your Go app. [Go build and provider setup](GO_BUILDERS.md)
Run `go run .` for a headless check, or pass the path of a font to open the
window with a native provider.

```go
package main

import (
	"fmt"
	"os"

	"github.com/mattmezza/cui/bindings/go/cui"
)

func must(err error) {
	if err != nil {
		panic(err)
	}
}

func main() {
	options := cui.Options{Title: "Search"}
	if len(os.Args) > 1 {
		options.Native, options.FontPath = true, os.Args[1]
	}
	app, err := cui.New(options)
	must(err)
	defer app.Close()

	supported, err := app.SupportsInputSubmit()
	must(err)
	if !supported {
		panic("This example requires Input Submit support")
	}
	status := cui.Label("Press Enter to search").Key("status")
	query := cui.Input("query").Text("Release notes").OnSubmit(func(event cui.InputSubmitNotificationV1) {
		if event.Text != nil {
			message := "Submitted: " + *event.Text
			must(status.SetText(message))
			fmt.Println(message)
		}
	})
	must(app.Mount(cui.Column("root").Children(query, status)))
	if options.Native {
		must(app.Run(1.0 / 60))
		return
	}

	must(app.Step(0))
	bounds, err := app.Bounds(query)
	must(err)
	x, y := bounds.X+10, bounds.Y+bounds.Height/2
	must(app.QueuePointer(cui.PointerDown, x, y))
	must(app.QueuePointer(cui.PointerUp, x, y))
	must(app.QueueKey(cui.KeyDown, cui.Enter, 0, false))
	must(app.Step(0))
	_, err = app.Dispatch()
	must(err)
}
```

### Rust search box

Save this as `src/main.rs` in your Rust app. [Rust build and provider setup](RUST_BUILDERS.md)
Run `cargo run` for a headless check. Pass a font path after `--` when using
an SDL-enabled build. The handler writes to application state and the
after-frame hook updates the label.

```rust
use cui_builders::{App, Error, Key, Kind, Phase, Result};
use std::{cell::RefCell, rc::Rc};

fn main() -> Result<()> {
    let font = std::env::args().nth(1);
    let mut app = if let Some(path) = &font {
        App::sdl(480., 240., "Search", path)?
    } else {
        App::headless(480., 240.)?
    };
    if !app.supports_input_submit() {
        return Err(Error::INPUT_SUBMIT_UNAVAILABLE);
    }
    let submitted = Rc::new(RefCell::new(None));
    let pending = submitted.clone();
    let root = app.root(Kind::Column, "root")?;
    let query = app.build_child(root, Kind::Input, "query")?
        .text("Release notes")?
        .on_submit(move |event| {
            if let Some(text) = event.text() {
                *pending.borrow_mut() = Some(format!("Submitted: {text}"));
            }
        })?
        .finish();
    let status = app.build_child(root, Kind::Label, "status")?
        .text("Press Enter to search")?
        .finish();

    let show_submit = move |app: &mut App| {
        if let Some(message) = submitted.borrow_mut().take() {
            app.text(status, &message)?;
            println!("{message}");
        }
        Ok(())
    };
    if font.is_some() {
        return app.run_with(show_submit);
    }

    app.step(0.)?;
    let bounds = app.bounds(query)?;
    let x = bounds.x + 10.;
    let y = bounds.y + bounds.height / 2.;
    app.pointer(Phase::Down, x, y)?;
    app.pointer(Phase::Up, x, y)?;
    app.key(true, Key::Enter, 0, false)?;
    app.frame(0.)?;
    show_submit(&mut app)
}
```

## Verification

Headless coverage exercises opt-in, multiple Enters in one step, repeated-key
suppression, empty values, modifier evidence, callback and manual queue
delivery, and legacy Change and Click ordering. The C tests also cover
read-only, disabled, inert and omitted fields, caller-buffer retries, queue
capacity and stale handles. The binding tests preserve ordinary Change
delivery with older shared providers.
[C tests](../tests/unit/test_bridge_input_submit.c)
· [Python tests](../bindings/python/test_input_submit.py)
· [Node tests](../bindings/node/test/input-submit.test.cjs)
· [Go tests](../bindings/go/cui/input_submit_test.go)
· [Rust tests](../bindings/rust/tests/input_submit.rs)
