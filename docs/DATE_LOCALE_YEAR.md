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
is literal text, not a strftime/ICU pattern. This API does not parse localized
input, discover OS locales, handle alternative calendar systems or guarantee
fonts covering every label. Supply suitable fonts for Japanese/custom scripts.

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
Escape returns from a year/month view to days; in DatePicker, a second Escape
closes the popup and restores trigger focus.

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
