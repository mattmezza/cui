# Date locales and direct year selection

Calendar and DatePicker now expose an interactive year header. Activate it to
choose from a 20-year grid (four columns, five rows), page backward/forward in
20-year steps, choose a year, then a month and an actual day. Selecting the year
or month navigates without changing the selected date. A date in 1980 takes
three year-page clicks from the gallery's 2026 starting year, instead of hundreds
of month steps. The final page ends at 9999 and has one blank cell; year zero is
never selectable. Navigation uses icon chevrons, not text `<`/`>` characters.

The gallery adds a Date locale selector for Calendar and DatePicker. Its default
is ISO (legacy). Built-in locale tables provide English US, English UK, Italian,
French, German, Spanish and Japanese month/weekday labels, week starts, numeric
date ordering and accessible control labels. US starts on Sunday and formats
MM/DD/YYYY; UK/Italian/French/Spanish start on Monday and format DD/MM/YYYY;
German uses DD.MM.YYYY; Japanese starts on Sunday and uses YYYY/MM/DD.
The dates remain Gregorian model values, independent of presentation.

## Public API

Choose an explicit borrowed locale in Calendar options:

```c
cui_calendar_options options = {
    .locale = cui_date_locale_builtin(CUI_DATE_LOCALE_IT)
};
cui_calendar(ui, calendar_id, &theme, &calendar_state, &selection, options);
```

Or supply the same options to DatePicker:

```c
cui_date_picker_options options = {
    .calendar = {.locale = cui_date_locale_builtin(CUI_DATE_LOCALE_EN_GB)},
    .viewport = {0, 0, width, height}
};
cui_date_picker(ui, trigger_id, &theme, cui_string("Date"), &picker_state,
                &selection, options);
```

A NULL locale preserves the existing ISO trigger/day labels and caller's
`first_weekday` (including zero-initialized Sunday). With an explicit locale, its
week start wins unless `first_weekday_override` is true. For example, set the
flag plus `.first_weekday = 6` for Saturday. Existing zero initializers and
Calendar state initialization remain valid.

`cui_date_format_locale(date, locale, buffer, capacity)` returns the required
byte length excluding NUL, and NUL-terminates byte truncation when capacity is
small (a truncated custom UTF-8 separator may end mid-codepoint). Capacity
zero may use a NULL buffer. An invalid date returns zero and clears a supplied
buffer. `cui_date_locale_builtin()` returns NULL for an unknown enum value.

Custom `cui_date_locale` tables and their strings are caller-owned and borrowed.
Keep them alive while options reference them. Supply UTF-8 `months[12]` and
`weekdays[7]` (Sunday-indexed), week start, numeric `order` and a literal
`separator`. Missing labels fall back to English. Calendar, year/month choice
and four navigation labels can also be customized. A zero order is ISO; supported
other orders are month/day/year, day/month/year and year/month/day. The separator
is literal text. Supply suitable fonts for Japanese or custom labels. Locale
selection is explicit and uses Gregorian dates.

## Localize a retained picker or calendar in C

Use `cui_bridge_set_date_presentation_v1` between steps on the owning thread.
Calendar and DatePicker accept any of the seven built-in locales and apply its
week start, day labels, and Calendar navigation and month names. DatePicker can
also use a custom date pattern for the trigger. Zero pattern length uses the
locale's numeric format.

```c
const cui_bridge_date_presentation_v1 display = {
    .struct_size = sizeof display,
    .schema_version = CUI_BRIDGE_DATE_PRESENTATION_VERSION_V1,
    .locale = CUI_BRIDGE_DATE_LOCALE_DE_V1,
    .pattern = "%d. %b %Y",
    .pattern_length = sizeof "%d. %b %Y" - 1
};
cui_bridge_status status = cui_bridge_set_date_presentation_v1(app, picker, &display);
```

The setter copies the counted pattern bytes. Invalid settings leave the
previous presentation intact. Pass `NULL` to restore ISO presentation.
Updates preserve the date, current Calendar view and popup openness.
Selection notifications still copy canonical ISO text and Gregorian values.
Set a stable accessible trigger name with `cui_bridge_set_text`. The displayed
date or range also becomes the trigger's accessible description.

Use `cui_bridge_set_design_size` for the DatePicker trigger and
`cui_bridge_set_visual_size` to make room for longer date labels.
`CUI_BRIDGE_DATE_PRESENTATION_MINIMAL_V1` uses ghost paint.
`CUI_BRIDGE_DATE_PRESENTATION_HIDE_FOCUS_RING_V1` changes ring visibility and
keeps keyboard focus. Calendar accepts the locale only. Custom locale tables
use immediate C. The language builders expose typed single dates.

```sh
cmake --build build --target bridge_date_picker_popup_example
./build/bridge_date_picker_popup_example --range --de
# Launch the native window with an SDL-enabled build and a suitable font.
./build/bridge_date_picker_popup_example --range --de /path/to/font.ttf
```

The example shows a German Calendar and range trigger. Its summary label shows
the canonical ISO event text. [Runnable C example](../bindings/bridge/examples/date_picker_popup.c)

## Let users type a date

Use `cui_date_entry` alongside a single-date picker. They share the caller's
committed date. The entry has its own focus, editing history and stable ID. The
gallery's **Type a date** checkbox shows this composition. Pick German, enter
`29.2.1980` and press Enter to select February 29, 1980.

```c
#include "cui/cui_picker_events.h"

/* Initialize picker with cui_date_picker_init once for this UI context. */
void render_birth_date(cui_context *ui, const cui_theme *theme,
                       cui_date_picker_state *picker, cui_date_selection *date,
                       cui_rect viewport, const cui_platform *clipboard) {
    const cui_calendar_options calendar = {
        .locale = cui_date_locale_builtin(CUI_DATE_LOCALE_DE),
        .minimum = {1900, 1, 1}, .maximum = {2026, 12, 31}
    };
    cui_date_entry_result edit = cui_date_entry(
        ui, cui_id_from(ui, "date-text"), theme, cui_string("Birth date text"),
        &date->start, (cui_date_entry_options){.calendar = calendar, .clipboard = clipboard},
        (cui_date_selection_handler){0});
    if (edit.changed)
        cui_calendar_init(&picker->calendar, date->start);
    cui_date_picker(ui, cui_id_from(ui, "date-picker"), theme, cui_string("Choose birth date"),
        picker, date, (cui_date_picker_options){.calendar = calendar, .viewport = viewport});
}
```

The field accepts four ASCII year digits and one or two month/day digits in the
locale's numeric order. The literal separator must match. A NULL locale uses
ISO, such as `1980-02-29`. The custom locale separator can occupy up to 16 UTF-8
bytes, with no ASCII digits or control characters. Use `cui_date_parse_locale`
to parse the same syntax without submitting UI. A failed parse leaves its date
output unchanged.

Enter checks the full draft, Gregorian calendar, bounds and the optional
disabled-date predicate. On rejection the draft stays editable, the committed
date stays in place, and the field exposes a visible and semantic explanation.
Set `invalid_message` or `unavailable_message` in the entry options to localize
this feedback. The option strings are borrowed during submission. Set
`design_size` to use the same named scale as Input and the Calendar trigger.
The next edit clears the explanation. A changed caller value, changed numeric
locale or omitted frame resets the draft and history. Pass the host clipboard
to enable the normal Input copy and paste path. The context releases the draft
when it collects the field after omission or destruction.

`submission` describes the last Enter and the two counts include all accepted
and rejected attempts in that frame. A same-date submission counts as accepted.
An optional `cui_date_selection_handler` runs after field submission and after
the caller's date is updated. It runs at most once for a net change and carries
the last value transition's Enter metadata. The payload is copyable and its end
date is zero. Handler and userdata are borrowed during submission. Use either
the handler or `changed` for each application side effect. The general [date
observer lifetime rules](PICKER_EVENTS.md) apply.

## Pair a retained DatePicker with a text field

Enable the field on a mounted `CUI_BRIDGE_DATE_PICKER`. It appears above the
Calendar trigger and follows its width, shared size and built-in numeric locale.
The trigger can use its own display pattern.

```c
const cui_bridge_date_picker_entry_config_v1 field = {
    .struct_size = sizeof field,
    .schema_version = CUI_BRIDGE_DATE_PICKER_ENTRY_VERSION_V1,
    .name = "Travel dates",
    .name_length = sizeof "Travel dates" - 1
};
cui_bridge_status status = cui_bridge_date_picker_set_entry_v1(app, picker, &field);
```

Press Enter to apply a valid date. In range mode, enter two dates separated by
` .. ` and press Enter to commit both endpoints together. For German formatting,
try `18.02.1980 .. 29.02.1980`. An invalid, incomplete or reversed range keeps
the committed endpoints and displays guidance beside the draft. Set
`invalid_message` and `invalid_message_length` to localize that feedback.
Both configuration strings are copied and accept up to 191 UTF-8 bytes.

The field uses the same event queue as Calendar, presets and Clear. An
accepted edit that changes the value emits one DATE or DATE_RANGE change
with the picker handle and ISO text. A popup edge, when enabled and present,
follows that change. Typing and rejected or same-value submissions stay
silent. SDL supplies clipboard shortcuts through the normal Input editor.

Calendar and text entry share the same selection. Committing text recenters
Calendar. Picking a date, clearing it or assigning new dates refreshes the
field from the committed selection on its next submission. Changing the
numeric locale, changing modes or replacing the configuration discards the
old draft. Pass `NULL` to remove the field. The latest field rectangle is
available from `cui_bridge_date_picker_entry_bounds_v1`.
`cui_bridge_node_bounds` still reports the trigger.

```sh
cmake --build build --target bridge_date_picker_popup_example
./build/bridge_date_picker_popup_example --range --de --actions --entry
# Launch a native window with an SDL-enabled bridge.
./build/bridge_date_picker_popup_example --range --de --actions --entry /path/to/font.ttf
```

Omit `--range` for a single date. This configuration is available in retained C.
[Appointment example](../bindings/bridge/examples/date_picker_popup.c) · [Typed notifications](BRIDGE_VALUE_NOTIFICATIONS.md#pick-a-date-range-in-retained-c)

## Let users type a date range

Use `cui_date_range_entry` with the same caller-owned `cui_date_selection` as a
range-enabled DatePicker. In the gallery, check **Date range** and **Type a date
range**. With the German locale, type `18.02.1980 .. 29.02.1980` and press Enter.

```c
#include "cui/cui_picker_events.h"

/* Initialize picker with cui_date_picker_init once for this UI context. */
void render_travel_dates(cui_context *ui, const cui_theme *theme,
                         cui_date_picker_state *picker, cui_date_selection *dates,
                         cui_rect viewport, const cui_platform *clipboard) {
    const cui_calendar_options calendar = {
        .locale = cui_date_locale_builtin(CUI_DATE_LOCALE_DE), .range = true,
        .minimum = {1900, 1, 1}, .maximum = {2099, 12, 31}
    };
    cui_date_entry_result edit = cui_date_range_entry(
        ui, cui_id_from(ui, "travel-date-text"), theme, cui_string("Travel dates"),
        dates, (cui_date_entry_options){.calendar = calendar, .clipboard = clipboard},
        (cui_date_selection_handler){0});
    if (edit.changed)
        cui_calendar_init(&picker->calendar, dates->start);
    cui_date_picker(ui, cui_id_from(ui, "travel-date-picker"), theme,
        cui_string("Choose travel dates"), picker, dates,
        (cui_date_picker_options){.calendar = calendar, .viewport = viewport});
}
```

Separate the two localized numeric dates with the literal ` .. ` including
both spaces. Enter requires two valid dates in chronological order and
accepts identical endpoints for a one-day range. Bounds and the disabled-date
predicate apply to the two endpoints, as in Calendar range selection.
`cui_date_range_parse_locale` parses the same syntax without applying Calendar
policy and updates its output only on success.

An empty selection starts with a format hint. A partial Calendar selection
shows just its start date until the end is chosen or typed. Invalid and
unavailable submissions preserve the entire committed selection and expose
the reason. Both dates commit together, with at most one typed net-change
notification carrying both endpoints, by the same lifetime and aggregation
rules as the single field. Use stable, separate IDs for the range field and
Calendar trigger. The example recenters the Calendar after an accepted edit.

Named months, alternative digit scripts, arbitrary input patterns, DateTime
ranges and retained entry methods remain open.

## Choose a display pattern for one picker

Use `cui_date_picker_present` to set the trigger's date pattern independently
from the Calendar locale. For example, with the French locale, February 29
appears as `29 févr. 2024` on the trigger and the day retains its normal
Calendar label. The final argument is an optional typed change handler.

```c
#include "cui/cui_picker_events.h"

/* Initialize picker once with cui_date_picker_init and keep it between frames. */
void render_travel_date(cui_context *ui, const cui_theme *theme, cui_id id,
                        cui_date_picker_state *picker, cui_date_selection *dates,
                        cui_rect viewport) {
    cui_date_picker_present(ui, id, theme, cui_string("Departure"), picker, dates,
        (cui_date_picker_options){
            .calendar = {.locale = cui_date_locale_builtin(CUI_DATE_LOCALE_FR)},
            .viewport = viewport},
        (cui_date_picker_calendar_options){0}, cui_string("%d %b %Y"),
        (cui_date_selection_handler){0});
}
```

`cui_date_picker_actions_present` takes the same pattern after its options
and formats the final outer selection, including presets. Date-only ranges
format each present endpoint with the same pattern and join them with ` / `.
`cui_date_time_picker_present` uses a single pattern for both fields, for
example `%d %b %Y · %R` or `%B %d, %Y · %I:%M %p`. The editing precision
and 12-hour setting are independent of display. A stored second of zero
appears as `00` when a pattern asks for seconds.

| Token | Output |
| --- | --- |
| `%Y`, `%y` | Four-digit year or its last two digits |
| `%m`, `%d`, `%e` | Two-digit month, two-digit day, or space-padded day |
| `%b`, `%B` | Abbreviated or full month name |
| `%F`, `%%` | ISO date or a literal percent |
| `%H`, `%I`, `%M`, `%S`, `%p` | 24-hour, 12-hour, minute, second, and AM/PM for DateTime |
| `%R`, `%T` | 24-hour time to minutes or seconds for DateTime |

Built-in locales provide explicit full and short month names. A custom
month uses its first three Unicode scalars for `%b`. Missing month labels
use English. AM and PM are English tokens. All other pattern text is
literal single-line UTF-8. For custom Base composition and labels,
`cui_date_format_pattern` and `cui_date_time_format_pattern` also work
outside a frame. Pass `NULL, 0` to learn the required bytes, excluding
NUL. Invalid input returns zero. A short buffer receives an empty string
and the required size, so a partial UTF-8 label never escapes. The limits
are 96 pattern bytes and 191 output bytes per value.

The picker borrows the pattern through the call and copies its display
text into the frame. With a usable pattern and selection, the trigger
keeps the caller's accessible name and exposes its displayed value as a
description. An empty or unusable pattern restores the default
presentation. An empty selection uses the placeholder. Patterns affect
display only. Selection events, Calendar labels, and popup focus use
the existing contracts. Retained C and language builders have no pattern
setter. The gallery's **Date display format** control generates C code
for the active date-only or DateTime mode.

## Set the trigger size and appearance

Use `cui_date_picker_present_v1` with a `cui_date_picker_presentation_v1` record.
Take the same record to `cui_date_picker_actions_present_v1` for presets and clear,
or to `cui_date_time_picker_present_v1` for a civil date and time.

```c
#include "cui/cui_picker_events.h"

/* Initialize state once with cui_date_picker_init. */
void render_departure(cui_context *ui, const cui_theme *theme, cui_id id,
                      cui_date_picker_state *state, cui_date_selection *selection,
                      cui_rect viewport) {
    cui_date_picker_present_v1(
        ui, id, theme, cui_string("Departure"), state, selection,
        (cui_date_picker_options){.viewport = viewport, .width = 200,
            .calendar = {.cell_size = 28, .locale = cui_date_locale_builtin(CUI_DATE_LOCALE_FR)}},
        (cui_date_picker_calendar_options){0},
        (cui_date_picker_presentation_v1){.pattern = cui_string("%d %b %Y"),
            .design_size = CUI_DESIGN_SM, .minimal = true},
        (cui_date_selection_handler){0});
}
```

The shared design scale controls the trigger and the optional clear button.
`CUI_DESIGN_INHERIT` keeps the original control metrics. `minimal` uses Ghost
paint with an unfilled resting surface and themed hover/press feedback. Use
`hide_focus_ring` when the surrounding UI already draws a keyboard focus
indicator. With a zero-initialized record, the picker retains its Outline
paint and focus indicator. `picker.width` still controls the trigger width.

The popup follows its own options. For example, set `calendar.cell_size`
for roomier day targets. Time segments and preset buttons retain their usual
sizing. If an open picker's trigger moves or changes size, the V1 presentation
requests a follow-up frame to place the popup at the new bounds. Appearance
does not change keyboard focus, selection
notifications or the borrow lifetime of the pattern. The gallery exposes
**Design size** and **DatePicker trigger appearance** and copies the active C
configuration. The V1 presentation is available in immediate C. Base continues
to accept caller-authored trigger paint. Retained C and language builders omit
the presentation record.

## Restrict dates in retained C

Use `cui_bridge_set_date_availability_v1` between steps on the owning thread.
The retained Calendar, DatePicker and DateTime nodes share this API. The node
copies up to `CUI_BRIDGE_DATE_BLACKOUT_LIMIT_V1` (32) inclusive blackout
spans. Use a zero date for an open bound. Dates follow the Gregorian calendar
independent of locale.

This example starts a mounted Calendar or DatePicker at November 27 and
closes the weekend that follows it.

```c
#include "cui/cui_bridge.h"

cui_bridge_status set_booking_window(cui_bridge_app *app, cui_bridge_node picker) {
    cui_bridge_status status = cui_bridge_set_date(app, picker,
                                                   (cui_bridge_date){2026, 11, 27});
    if (status != CUI_BRIDGE_OK)
        return status;

    const cui_bridge_date_availability_v1 booking = {
        .struct_size = sizeof booking,
        .schema_version = CUI_BRIDGE_DATE_AVAILABILITY_VERSION_V1,
        .minimum = {2026, 11, 27},
        .maximum = {2026, 12, 31},
        .blackout_count = 1
    };
    const cui_bridge_date_range_v1 closure = {
        .start = {2026, 11, 28},
        .end = {2026, 11, 29}
    };
    return cui_bridge_set_date_availability_v1(app, picker, &booking, &closure);
}
```

The rule applies to day cells, typed input and owner value setters. Presets
only appear when their date or both range endpoints are eligible. An inclusive
range may cross a blackout between its eligible endpoints. Clear remains
available when configured. Use `cui_bridge_date_is_available_v1` to check a
date before a programmatic write. The query also works while a node is disabled.

The setter returns `CUI_BRIDGE_INVALID_STATE` if a new rule would invalidate
the current selection. The prior rule, selection and open popup are preserved
in that case. To replace both dates and rules, clear the rule with
`NULL, NULL`, assign the new selection and install the new rule before the next
step. Successful rule changes preserve the selection, silently close the popup
and start browsing at the selection or an eligible anchor. User changes still
use the same typed notifications. The availability setter and query are exposed
in retained C.

Run the appointment example to see the keyboard skip a closed weekend.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_date_picker_popup_example
./build/bridge_date_picker_popup_example --range --actions --entry --availability
```

Append a path to a TrueType font to launch a window with an SDL-enabled bridge.
[Runnable example](../bindings/bridge/examples/date_picker_popup.c)

## Interaction, constraints and focus

Year and month cells use stable `cui_calendar_year_id()` and
`cui_calendar_month_id()` IDs. The year header is navigation part 5; existing
parts 1–4 retain their month/year behavior in day view and parts 1/4 page the
active year grid. Calendar state records the view, year page and keyboard cursor.
Initialize state with `cui_calendar_init()` or `cui_date_picker_init()`.

Arrows move by one cell horizontally or four cells vertically in the grids.
Home/End move to the page's first/last eligible entry. PageUp/PageDown change the
year page by 20 years, or change the displayed year in month view. In day view,
PageUp/PageDown change month (Ctrl/Meta changes year); existing arrow and
Ctrl/Meta-arrow behavior remains available. Enter/Space use ordinary control
activation. Focus follows the selected year, month and first enabled day.
Rapidly queued keys use the updated cursor across year pages within the same
frame. Switching from years to months requires an activation targeted at the
month grid for the next step.
In DatePicker, Escape returns the month or year chooser to days and restores
focus to the associated calendar control. A later Escape closes the popup
and restores trigger focus. Repeated, already-consumed or IME-owned Escape
leaves the chooser in place. Multiple Escape keydowns routed from the same
open chooser snapshot stay at that stage.

Styled DatePicker describes the trigger as a dialog popup. The caller's picker
name labels the mounted panel. The month toggle and its paired year toggle
expose the active chooser as expanded. Days, presets and Clear remain ordinary
actions. The Base composer can supply its own popup role and name using the
shared C semantic API. [Dialog trigger contract](ACCESSIBILITY.md#dialog-triggers)

Disabled controls cannot change view or selection. A year/month is enabled only
if it contains at least one date passing disabled/minimum/maximum/filter rules.
Date filters remain caller callbacks and can be consulted repeatedly when
checking a grid; keep them pure and inexpensive. Range selection is unchanged:
only actual enabled day activation starts/completes a range, and the popup closes
after the second day. Hard boundaries 1 and 9999 remain respected.

## Verification

`test_picker.c` covers all seven built-in formats and week starts, explicit week
start overrides, custom UTF-8 separators/labels, safe truncation, ISO fallback,
actual year/month/day controls, leap-day 1980 selection, min/max/filter and
disabled rejection, range selection, keyboard navigation, focus transitions,
Escape and year boundaries. Existing Picker coverage is retained.

Run the strict real browser suite after building the gallery:

```sh
uv run tests/web/test_date_locale_year.py --directory build/web \
  --chromium /path/to/chromium
```

It exercises all seven locales in both Calendar and DatePicker with mouse and
actual Chromium CDP touch (28 cases), checks centered/equal-width year grids,
localized month and weekday ordering, actual selected model value 19800229,
localized trigger paint/accessibility, popup closing and two-stage Escape.
Two further cases exercise batched year navigation and keyboard selection,
including focus transfer through year, month, day and the DatePicker trigger.
It uses configuration DOM controls and real component input, never direct
reducer calls. Screenshots/reports are written to `/tmp/cui-date-locale-year`.
This does not establish physical mobile device, OS IME or every font coverage.

Warning-enabled native build and the two documented API examples compiled. Full
CTest passed 93/94; only root-owned generated distribution was stale pending
regeneration. Picker/base-only passed ASAN/UBSAN (2/2). The strict locale/year
suite passed 28/28, existing touch coverage 42/42 and 16/16, and the full browser
suite rendered all 78 stories, compiled all 78 excerpts and passed its 390 px
layout and hosted-path checks.
