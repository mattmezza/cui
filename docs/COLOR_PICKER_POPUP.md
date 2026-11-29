# Choose a color with a palette and hex field

Use `cui_color_picker_popup` in an immediate C frame to open a palette from a
Button. A swatch click or a complete hex value followed by Enter applies the
selection. Hovering or typing a valid value updates the preview. Escape and a
primary press outside the panel close it and return focus to the trigger.

Keep this state at a stable address for the life of the view. Initialize it
before the first frame and destroy the entry after consuming the last draw list.
Pass the host viewport in logical pixels on each submission.

```c
#include "cui/cui_color_picker_popup.h"

typedef struct {
    cui_color_picker_popup_state picker;
    cui_color_hsla_value accent;
} preferences;

bool preferences_init(preferences *prefs) {
    *prefs = (preferences){0};
    return cui_color_hsla_entry_init(&prefs->picker.entry, prefs->accent)
        == CUI_COLOR_HSLA_ENTRY_OK;
}

static void apply_accent(void *user, const cui_color_picker_popup_commit_event *commit) {
    preferences *prefs = user;
    prefs->accent = commit->value;
}

void preferences_draw(preferences *prefs, cui_context *ui, const cui_theme *theme,
                      cui_rect viewport, bool disabled) {
    const cui_color_hsla palette[] = {{.62f, .8f, .56f, 1}, {.42f, .7f, .35f, 1}};
    (void)cui_color_picker_popup(ui, cui_id_from(ui, "accent"), theme,
        cui_string("Accent color"), &prefs->picker,
        (cui_color_picker_popup_options){.viewport = viewport, .width = 240,
            .design_size = CUI_DESIGN_BASE, .disabled = disabled,
            .placeholder = cui_string("Choose an accent"),
            .palette = palette, .palette_count = sizeof palette / sizeof *palette},
        (cui_color_picker_popup_handler){.on_commit = apply_accent, .user = prefs});
}

void preferences_destroy(preferences *prefs) {
    cui_color_hsla_entry_destroy(&prefs->picker.entry);
}
```

Set `palette = NULL` and `palette_count = 0` for theme colors, or supply up to
`CUI_COLOR_PICKER_POPUP_MAX_SWATCHES` normalized HSLA values. Each swatch has its
own Tab stop and accessible hex name. Use `design_size` for the Button and
hex field, and `clipboard` for the host's existing Input clipboard provider.
Opening focuses the hex field. Enter on an incomplete draft leaves the panel
open and increments `rejected_submits`.

To clear the selection, call
`cui_color_hsla_entry_sync(&prefs->picker.entry, (cui_color_hsla_value){0}, true)`
between submissions, after consuming the previous draw list. Check the return
value before changing the application model. A present value with alpha zero
is still a selection. Swatch commits preserve the supplied HSLA floats.
Submitting hex parses the displayed bytes into a new value.

Read `result.commit` or use `on_commit` for side effects. Pick one path.
Both describe the same applied value and preserve copied evidence where it
was available. An optional `on_open_change` runs before `on_commit` after
the closing scope has been withdrawn. Copy a payload by value to use later.
Disabled and omitted views withdraw the popup silently. A new opening
restores the draft from the committed value. For swatch allocation failure,
the popup stays open and reports the outcome. Text queued after that swatch
is skipped for the submission.

The immediate C popup provides the palette and hex presentation. The HSLA
channel tab and retained C composition are open. Existing inline HSV/RGBA
controls and language builders remain available. The browser screen sampler
is a separate host integration. See the [public header](../include/cui/cui_color_picker_popup.h)
and [HSLA model guide](COLOR_HSLA_ENTRY.md).
