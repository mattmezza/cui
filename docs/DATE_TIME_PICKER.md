# Single-date time picker

This opt-in portable C11 API composes one civil date and time. It implements the
Base/value/synchronization and Styled slices of `design/DATE_PICKER_DATETIME.md`.
It also supports typed applied-change observers and
[custom display patterns](DATE_LOCALE_YEAR.md#choose-a-display-pattern-for-one-picker).
Timezone and range editing, civil date/time parsing and language builders remain open.

Include `cui/cui_date_time_picker.h`; link `src/base/cui_date_time_picker.c` along
with the normal picker/actions/Calendar sources. Canonical builds register the Base and Styled sources, standalone optional
`CUI_DATE_TIME_PICKER_IMPLEMENTATION` and `CUI_IMPLEMENTATION_ALL` distribution
paths. Native source SDKs carry the API. Retained C can create the same picker
with an owned value and typed notifications.

## Schedule an appointment in retained C

Create a `CUI_BRIDGE_DATE_TIME_PICKER` child and set the value on the owner
thread between steps. Configure second precision before assigning a value
with seconds. A new node uses minute precision and starts with zero date
and midnight.

```c
cui_bridge_node appointment;
cui_bridge_status status = cui_bridge_node_create(
    app, parent, CUI_BRIDGE_DATE_TIME_PICKER, "Appointment time", &appointment);
const cui_bridge_date_time_picker_config_v1 config = {
    .struct_size = sizeof config,
    .schema_version = CUI_BRIDGE_DATE_TIME_PICKER_CONFIG_VERSION_V1,
    .precision = CUI_BRIDGE_DATE_TIME_SECOND_V1,
    .flags = CUI_BRIDGE_DATE_TIME_CLEANABLE_V1,
    .default_time = {9, 0, 0},
    .delete_policy = CUI_BRIDGE_DATE_PICKER_DELETE_SCOPE_V1
};
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_date_time_picker_configure_v1(app, appointment, &config, NULL);
const cui_bridge_date_time_v1 initial = {.date = {2026, 12, 1}, .time = {9, 30, 15}};
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_date_time_picker_set_value_v1(app, appointment, &initial);
```

Choosing a different date applies it and keeps Calendar open. Edit a time
segment with the keyboard or choose a copied preset. Select the same day
to confirm and close. The Clear button and scoped Delete clear the date
and set the time to the configured default. A preset with `has_time = 0`
keeps the current time. Choose minute or second precision and optionally
12-hour controls. Civil storage always uses hours 0–23.

Assigning a date recenters Calendar and closes the popup silently. Replacement configuration
also closes the popup silently. Precision and default changes from configuration
take effect on the next step. `cui_bridge_date_time_picker_get_value_v1` returns
the applied value. Use `cui_bridge_set_date_presentation_v1` for a built-in
locale and an optional trigger pattern such as `%d.%m.%Y %T`. The trigger
shares `cui_bridge_set_visual_size` and `cui_bridge_set_design_size`.

Poll with `CUI_BRIDGE_VALUE_DATE_TIME_V1` for applied changes. Each record
carries the copied date and time together and ISO text such as
`2026-12-01T09:31:15`. If the date is absent, the text is empty and the typed
time is still available. The legacy queue view provides ISO text and a
`YYYYMMDD` scalar, or zero when absent. Popup capture shares
`cui_bridge_date_picker_set_popup_events_v1`. A change precedes a related
popup edge in the same queue. Confirming an unchanged value emits only the
optional close edge.

In a short viewport the popup scrolls vertically, with its calendar, time
segments and all presets intact. Use `cui_bridge_set_scrollbar_style_v1` to
override the theme per picker. See [scrollbar appearance](SCROLLBAR_APPEARANCE.md).
Foreign DateTime builders remain open.

```sh
cmake --build build --target bridge_date_time_appointment_example
./build/bridge_date_time_appointment_example
# Pass a font to open the example with an SDL-enabled bridge.
./build/bridge_date_time_appointment_example /path/to/font.ttf
```

[Runnable C source](../bindings/bridge/examples/date_time_appointment.c)

The sample applies a medium shadow to the calendar panel. The same target
API can add a separate shadow to the trigger.
[Picker shadows](BRIDGE_PART_SHADOWS.md#calendar-and-color-picker-shadows)

Pass `--notification` to run the same example with the DateTimePicker in a
Notification Actions slot. Its calendar is nonmodal and leaves the card's
Close target available. [Retained Notification guide](NOTIFICATION_COMPOSITION.md#schedule-a-review-in-retained-c)

Pass `--datatable` to edit the Design team's appointment in a live keyed
DataTable cell. The example uses the same civil value and popup notices and
checks that the row selection stays independent. [DataTable guide](BRIDGE_COMPONENTS.md#schedule-a-date-in-a-keyed-datatable-cell)

## Keep date and time accessible in a short window

For immediate Styled C, call `cui_date_time_picker_present_scrollable_v1` with
the same state, value, options, presentation and handlers as
`cui_date_time_picker_present_events`. Pass the scrollbar style before the
handlers. Pass `NULL` to inherit the theme. The style is borrowed for the call.

Use wheel, touch pan, or the scrollbar inside the popup. Tab reaches presets
and reveals newly focused controls as needed. Closing and reopening resets
the scroll position before the initial calendar focus is revealed. Scroll
movement leaves the civil value and popup edge unchanged, so it emits neither
of those callbacks. The range follows the completed content layout. A follow-up
frame refines the initial estimate and changes to content geometry.

Calendar cells can shrink to 20 logical pixels to fit the available width.
The responsive popup needs at least 48 logical pixels of viewport height
or two font sizes, whichever is larger. An insufficient viewport leaves a
disabled trigger and closes an open popup with `INVALID_VIEWPORT`. The
original immediate entry points keep their existing full-popup preflight.

## Share typography across the calendar and time controls

Set `cui_set_text_defaults_v2` on the box containing the styled picker, or
use `cui_bridge_set_text_defaults_v2` on a containing retained C Row or
Column. In the [calendar example](CALENDAR_PRESENTATION.md#share-typography-with-a-calendar-or-picker-popup),
submit the DateTimePicker under the same text scope.

The time caption, hour, minute, optional second and AM/PM, separators and
preset labels use the scoped face and line height. The time segments reserve
room for every supported value in the current font. The popup uses those same
measurements for its width and height on the opening frame and after a font
change. A shortened time caption stays vertically centered in its line.
Preset rows expand for larger type. The calendar still fits its cells
to the available width. Theme colors distinguish normal, focused and disabled
segments. Tracking needs a compatible text provider.

Resizing for a different font preserves the civil value and eligible focus.
If the viewport cannot fit the calendar or time row horizontally, the
scrollable entry point uses its existing invalid-viewport policy. In the
gallery enable **Date typography** and **Date + time** to try styled segments
with pointer, touch and keyboard editing.

## Ownership and frame order

Retain `cui_date_time_picker_state` and `cui_date_time_value` for one UI context,
on its owner thread. Initialize with a stable popup ID and initial valid month.
NULL init is a no-op; all-zero/uninitialized state cannot reduce or assign.
`cui_date_time_value.date` is a valid Gregorian date or all-zero absence; partial
invalid dates reject preflight. `time` must always be valid 00–23:00–59:00–59,
even with no date. It exposes retained time that upstream's empty DateTime hides;
check date presence before using it as a committed date-time.

Call `cui_base_date_time_picker` once per frame, passing stable distinct trigger,
Calendar and TimeField IDs plus state/value/options. It reduces once, submits
trigger/optional clear semantics, and returns result flags. Caller owns all paint
and the popup. Do not call public `cui_time_field` or `cui_base_time_field` again:
those functions both reduce and submit.

For an open popup, the exact order is:

1. Set bounds and begin the existing `state.actions.picker.overlay` once; begin
   the caller's portal/layout inside that scope.
2. `cui_calendar_submit_ex` using `state.actions.picker.calendar` and retained
   `state.actions.calendar_value.dates`, with the same Calendar options/extensions.
   Combine outer disabled into Calendar disabled. This submits without reducing.
3. `cui_date_time_picker_submit_time(ui,time_id,&state,&value,options)`.
4. `cui_date_time_picker_submit_presets(ui,&state,options)` even if preset_count=0.
5. Paint/layout these submitted IDs; end the portal and overlay scope once.

Both helpers are semantics-only and require this frame's successful Base call,
the same valid options/value and the caller's real open popup scope. Time submission
must precede preset submission: the latter publishes bounded actual Calendar,
preset and TimeField target identities for the next frame. Time segments require
both successful helper stamps from the immediately preceding frame; omission,
failed/duplicate helper, omitted frame or close/reopen expires admission. Helpers
never replay input/state edits/callbacks. Core capacity errors after submissions
are not rolled back; failed helper stamps publish no partial identity set.

`cui_date_time_picker_time_id(trigger)` supplies a stable optional derived time
root; Base also accepts a caller-supplied time ID. Segment IDs are the existing
`cui_time_segment_id(time_id,0..3)`. All four are reserved during preflight,
including currently hidden second/AM-PM segments. Caller global ID discipline is
still required. Existing modal outside-clear restrictions apply: dismiss the
popup before using the separate clear button outside it.

## Values, synchronization and drafts

MINUTE truncates seconds to zero; SECOND retains them. Twelve-hour appearance
never changes civil storage. No timezone, UTC offset, DST, leap-second or implicit
clock service exists. First valid reduction uses supplied time for a present date,
and configured default time for an absent date. Options are validated atomically
before predicates, normalization, input or state changes.

Repeated unchanged controlled values preserve draft digit count/segment, Calendar
view and rejected-child divergence. A changed external value is setter intent:
reset draft, truncate supplied time (empty assignment uses default), sync child
if eligible, close directly and emit no source Change. Between frames,
`cui_date_time_picker_assign(&state,&value,next)` queues identical setter intent
as well: it validates next atomically and sets a pending flag, consumed only by a
valid Base call. Invalid options leave pending assignment intact. It does not
require a UI context or touch focus/semantics between frames.

Default-time changes reset current time; precision changes truncate it; hour-cycle
changes reset draft while preserving civil time. Changes apply once before input;
external setter intent wins over simultaneous default changes. Ordinary close,
reopen and idle frames do not push a time value into a pending draft. Disabled
popup omission retains draft but rejects user input; Calendar-only disabled gates
day edits and does not disable the time field, presets or clear.

## Source behavior and results

Frozen authority is `87d10ae5e1299d1be18670a37570c5402f952e34`,
`crates/component/src/time/date_picker.rs:215–227,261–291,327–447,484–538`.

- Different accepted day adopts child into outer date, preserves time and stays
  open. Same accepted day closes and confirms without a source Change. Comparison
  uses outer date: an unchanged retained child can still replace a divergent outer.
- Actual TimeField change stays open, preserving date. A present date reports
  source Change; an absent date only changes retained time storage.
- Date-only preset preserves current time. Timed preset replaces/truncates it and
  resets draft. Both close, emit source Change even if identical and explicitly
  focus trigger. SOURCE may accept outer date despite child matcher/bounds
  rejection; MATCH_SHAPE_ENABLED pre-rejects ineligible assignments. Shape matching
  alone is vacuous for this single-only facade. Changing matcher or reopening
  does not silently resynchronize rejected child; an actual later day edit does.
- Clear/Delete restores default time, clears outer/child date and draft, preserves
  Calendar view/month, closes without an explicit focus request, and reports source
  Change even if already empty. `cleanable` controls visibility independently of
  Delete OFF/TRIGGER/SCOPE. Outer disabled gates every user action.

`valid` is preflight success, not rollback of later Core/layout failures.
`value_changed` compares final date AND time against entry storage, including
normalization/external-empty/default changes. `source_change` coalesces accepted
source Change causes; it is not a callback stream or Change count. Repeated preset
or clear can report source_change=true with value_changed=false. A time edit then
preset can restore the entry value with source_change=true. An empty-date time
edit has value_changed=true but source_change=false. `time_edited` means the
TimeField actually changed storage; `action_activated` means accepted clear/preset;
`confirmed` means same-day confirmation. `calendar` is the one reduction result.

Phase order: configuration/external sync; Escape/overlay/trigger pass; Calendar;
TimeField if still open and admitted; first eligible action in queued order.
There is no global chronological interleaving of Calendar/time/action events.
Popup dismissal, trigger toggles and an accepted Escape from the month or
year chooser retire earlier popup action and time targets. A held, consumed
or otherwise ignored Escape leaves the same popup targets eligible. Scope
Delete accepts only actual previous submitted enabled targets still eligible in
the current view/list/precision. Popup root or generated namespace IDs alone do
not qualify. Core may redirect invalid programmatic focus before key dispatch;
the resolved real target is authoritative.

## Validation and lifetimes

Preflight bounds: at most 8 presets, 96-byte nonempty scalar UTF-8 action labels;
empty time_label falls back to Time. Reject malformed active time, date, precision,
policy, dimensions/viewport, min/max, range=true, duplicate/reserved IDs, invalid
active UTF-8 or NULL preset storage before mutation/predicates/input. Ignored
has_time=false preset time is not inspected. Bounds/predicate checks on assignment
are inherited CUI extensions; predicates are pure, owner-thread only.

Arrays/options are borrowed for calls. Strings, locale tables and predicate/user
resources remain valid through frame/render consumption. State stores copied
values/IDs only and allocates nothing. Reinitialize before moving to a different
context; do not edit bookkeeping, manually force reopen or reuse state roots in
the same frame. Legacy public record layouts stay unchanged; new record users
must rebuild with matching headers.

Private fixture: `cmake -S tests/fixtures/date_time_picker -B BUILD -G Ninja`,
then build `test_date_time_picker test_date_time_picker_styled test_picker
test_date_picker_actions date_time_picker_header date_time_picker_guide date_time_picker_guide_cpp`.
Run through `python scripts/test_local.py --build-dir BUILD -- -V -R
'^(date_time_picker|date_time_picker_styled|picker|date_picker_actions)$'`. Repeat in a separate
`-DCUI_SANITIZE=ON` build. `tests/fixtures/date_time_picker/test_wasi.py --build-dir
BUILD` uses the repository's existing pinned offline WASI driver. The Base/Styled checks alone add
no live-AT or full source-parity evidence. Final worker results will be
reported with the signed checkpoint. Configure a separate fixture with
`-DCUI_DATETIME_BUILD_STYLED=OFF` to build/run the Base test without the optional
Styled source.

Accepted Calendar selections are evaluated in queue order against the immediately
preceding outer date. A→B→A remains open with source_change true and
value_changed false. A→B→B confirms B; A→A→B confirms A and skips later
Calendar events. The private synchronous visitor uses constant stack storage;
close occurs once after Calendar reduction. Legacy Calendar entry points have
no visitor and preserve their existing queue behavior. This stop-first-confirmation
rule describes CUI routing, not GPUI scheduler equivalence.

TimeField source_change uses the existing reducer's net phase result: Up then
Down restoring the entry time does not report a time source change. There is no
ordered callback stream or per-intermediate-time-edit notification claim.

## Observe applied date and time changes

Use `cui_date_time_picker_present_events` to observe
popup open/close alongside the applied value. Base has the equivalent facade
for caller-owned composition. See [popup event reasons and usage](PICKER_EVENTS.md#datepicker-popup-events).

Pass a `cui_date_time_picker_handler` to `cui_date_time_picker_events` for Styled
composition, or `cui_base_date_time_picker_events` for custom popup layout. The
result's `control` contains the original DateTime result. `change_count` counts
actual callbacks. Use the callback or read the result to drive a given side
effect once. Accessing the result has no effect on callback delivery.

```c
#include "cui/cui_date_time_picker.h"

static void store_appointment(void *user, const cui_date_time_picker_change *change) {
    cui_date_time_value *appointment = (cui_date_time_value *)user;
    *appointment = change->value;
}

void render_appointment(cui_context *ui, const cui_theme *theme, cui_id trigger,
                        cui_date_time_picker_state *picker, cui_date_time_value *selection,
                        cui_date_time_value *appointment, cui_date_time_picker_options options) {
    cui_date_time_picker_events(ui, trigger, theme, cui_string("Appointment"), picker,
        selection, options, (cui_date_time_picker_handler){store_appointment, appointment});
}
```

Initialize `picker` once and keep `selection` and `appointment` separate. The
handler runs synchronously once when user input changes the final civil
selection. `previous` is the value after any owner assignment, default or
precision change in that submission. `value` is the final applied value. Both
snapshots include their retained time. Time edits while both dates are absent
remain internal to the selection model.

The handler receives the outer trigger ID and the active frame, with UNKNOWN
input origin. Same-day confirmation stays in `control.confirmed`. Same-value
presets, draft-only edits and batches with no net selection change stay silent.
Configuration changes can still set `control.value_changed`. Repeated presets
can still set `control.source_change`. The two result fields retain these
distinct meanings. Both apply as usual with an empty handler.

Handlers and userdata are borrowed for the call, after trigger semantics in Base
and after popup composition in Styled. Base owns its remaining popup submission.
Copy the payload to retain it. Keep active picker state, selection, labels and options
unchanged from the callback. Defer removal and teardown through the return and
frame consumption. Retained C and language builders continue to expose their
existing single-date notifications.

## Styled composition

`cui_date_time_picker` calls Base once and owns the single popup scope, Calendar,
paint-only TimeField, and preset/clear paint. Use this instead of manually calling
Base/helpers in that frame. Calendar root is `cui_date_picker_calendar_id(trigger)`;
time root is `cui_date_time_picker_time_id(trigger)`. No extra resources are retained.
The trigger displays a bounded locale date plus 12/24-hour minute/second time;
there is no chrono pattern API. This display is separate from its accessible
name supplied by the caller. `time_label` labels both the visible row and group.

Styled validates theme metrics and rejects a popup larger than the supplied
viewport before reducing input or mutating value/state. It does not silently
clip away time/actions or add scrolling. Supply enough room, fewer months/presets,
or smaller Calendar cells. DatePicker has no `design_size` field: actual supported
metrics are Calendar cell_size (20–128, default32), 1–3 months, and finite theme
font/padding/gap/radius; XS–9XL enums from other components are not accepted here.
Default formatting can truncate very long localized date labels. The opt-in
pattern API falls back to default presentation when it cannot format the
complete value. Native/browser text shaping follows the
existing host; software geometry tests omit glyph rasterization without a font.

The following complete C11/C++11-compatible example is compiled by the standalone
fixture. The application calls init once, retains both objects, and calls frame
inside its own begun CUI frame. It links the Base source plus optional
`src/components/cui_date_time_picker.c` and ordinary components/Calendar sources.

<!-- datetime-example-begin -->
```c
#include "cui/cui_date_time_picker.h"
#include <string.h>

void example_datetime_init(cui_date_time_picker_state *state,
                           cui_date_time_value *value) {
    cui_date initial;
    initial.year = 2024; initial.month = 2; initial.day = 15;
    memset(value, 0, sizeof *value);
    value->date = initial;
    value->time.hour = 9; value->time.minute = 30;
    cui_date_time_picker_init(state, 702, initial);
}

cui_date_time_picker_result example_datetime_frame(cui_context *ui,
    const cui_theme *theme, cui_date_time_picker_state *state,
    cui_date_time_value *value, cui_rect viewport) {
    cui_date_time_picker_options options;
    cui_date_time_preset preset;
    memset(&options, 0, sizeof options);
    memset(&preset, 0, sizeof preset);
    preset.id = 704; preset.label = cui_string("Tomorrow");
    preset.date.year = 2024; preset.date.month = 2; preset.date.day = 16;
    options.picker.viewport = viewport;
    options.precision = CUI_DATE_TIME_SECOND;
    options.default_time.hour = 8;
    options.presets = &preset; options.preset_count = 1;
    options.cleanable = true;
    options.clear_id = 703; options.clear_label = cui_string("Clear");
    options.delete_policy = CUI_DATE_PICKER_DELETE_SCOPE;
    return cui_date_time_picker(ui, 701, theme, cui_string("Appointment"),
                                 state, value, options);
}
```
<!-- datetime-example-end -->

The local preset array is borrowed only during submission; its literal label
remains readable for rendering. Application-owned dynamic strings must follow
the frame lifetime rules above. Bindings remain separate; the gallery mode below uses the C API directly.

Styled slice validation: focused native and ASan/UBSan wrapper checks each pass
4/4 suites; pinned WASI passes Base579 and Styled695 assertions. Base-only
configuration passes its 579 assertions without the optional Styled source.
Software tests cover 1–3 months, minute/second and 12/24-hour segments, actual
popup containment, supported cell metrics/theme variants, eight presets, narrow
rejection, draft/Tab/preset/clear behavior, and legacy TimeField memberwise
semantics/nontext pixel equivalence. Existing date-only actions tests retain
legacy zero-option picker equivalence. Guide/header compile as C11/C++11.
These are headless software/semantic checks, not browser, live-AT or GPU proof.


Canonical integration additionally compiles and executes the exact guide example
in the native and WASI Styled suite (701 assertions including that example).
Standalone optional-module and CUI_ALL fixtures create a real popup, edit its
TimeField, and confirm the selected date. The packaged Python source tree omits
docs, configures and builds both native DateTime tests, and runs them through the
private-display wrapper. Consumer SDK/distribution headers are generated; language
builder/bridge omissions remain explicit above. This stays within the existing
DatePicker family; it does not add a 79th manifest entry or claim complete parity.


For standalone header implementation, emit the ordinary Core, Base, Theme and
Components implementation macros once, then `CUI_DATE_TIME_PICKER_IMPLEMENTATION`
and include `cui_date_time_picker.h`. The exact independent recipe is compiled
and executed in `tests/distribution/date_time_picker.c`; its CUI_ALL mode uses
`CUI_IMPLEMENTATION_ALL` instead. Declarations alone do not enable implementation.


## Browser gallery mode

The Styled picker names its calendar and time panel from the accessible picker
label. Browser accessibility activation opens that dialog and hands keyboard
input to CUI. Closing the panel restores focus to the trigger.
[Dialog trigger contract](ACCESSIBILITY.md#dialog-triggers)

The DatePicker story defaults to its existing date-only presentation. Enable
**Date + time** for the single civil date/time facade; only then do Include
seconds, 12-hour clock and optional clear/Delete controls appear. Configure those
controls while the popup is closed. Date-only actions are hidden during time mode
and restored when it is turned off. The current date transfers between modes;
entering time mode retains its last time, while clear restores 09:30 and precision
reduction permanently drops seconds. Time mode is single-date and discards a
range end; the gallery does not offer a date-time range control.

Launch day preserves time; Timed review replaces date/time (and truncates seconds
at minute precision). A changed day leaves the popup open for time editing;
selecting that same day confirms. Clear/Delete empties the date and resets time.
The visible date/time label follows the selected date locale and time appearance;
Time/segment names and preset labels are explicit English sample strings. The
copied complete C11 snippet reflects precision, period, clear/Delete and locale.
The preview counts applied changes and the snippet copies them into a separate
appointment value. Reconfirming a day or choosing the same preset leaves the
count where it was.
No timezone conversion or localization service is involved.

`tests/web/test_date_time_picker_gallery.py` uses actual headless Chromium mouse/
keyboard and CDP touch input to exercise numeric drafts across idle frames,
seconds/AM-PM, changed/same-day confirmation, timed/date-only presets, clear and
scope Delete from a time segment, disabled state, EN_US/FR and mode transfers.
It copies and strictly compiles the displayed snippets. Existing date-only
presentation/actions desktop/touch tests remain passing. This is sample/browser
host evidence, not Safari/mobile-OS keyboard/live-AT or full event-stream parity.
