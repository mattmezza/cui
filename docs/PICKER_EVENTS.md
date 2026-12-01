# Picker applied observers

Include `cui/cui_picker_events.h` for additive applied date-selection observers:
`cui_calendar_reduce_events`, `cui_base_calendar_events`, and `cui_calendar_events`.
Each mirrors its legacy operation, appends `cui_date_selection_handler`, and returns
`cui_calendar_event_result` with the exact legacy `control` and `change_count`.

```c
static void selected_date(void *user, const cui_date_selection_change *event) {
    app_state *app = user;
    app->last_selection = event->value; /* Pointer-free copy. */
}
cui_calendar_event_result result = cui_calendar_events(
    ui, calendar_id, &theme, &calendar, &selection, options,
    (cui_date_selection_handler){selected_date, app});
```

Calendar CHANGE covers the selected dates. A CHANGE reports an already-applied
date selection and cannot reject it. The existing disabled-date predicate remains
an enablement policy, not a notification or a newly rejectable transaction.

## Delivery and comparison

Each facade invokes its corresponding legacy operation **once** and compares
selected start/end at the outer return. Reduce-only does not submit semantics;
Base does; Styled completes painting before the observer. No nested observer or
reduction replay occurs. Custom popup hosts may use reduce-only and submit later,
preserving their own modal/close ordering. There is no submit-only observer.

At most one callback runs per operation. Multiple changes coalesce, and returning
to the initial selection produces no CHANGE. `change_count` counts actual callback
invocations; a missing handler still permits editing and yields zero count. Its
unused user pointer is ignored. Reading `control` never dispatches again.

Comparison uses `cui_date_compare` for each endpoint, exactly as the legacy
Calendar change calculation does. It compares date fields rather than struct bytes
or formatted strings. Zero/end-unset dates remain part of the legacy selection
representation; the facade adds no validity check, selection normalization or
range ownership rule. Range first selection starts/restarts the range, and range
completion can reorder endpoints. Same-date activation can set `control.activated`
without a CHANGE.

Displayed month, cursor movement, DAYS/YEARS/MONTHS chooser state, year page and
range-in-progress are distinct presentation state. Navigation may set the legacy
`navigated` flag without changing selected dates. Repairing invalid month/cursor
presentation also does not produce selection CHANGE. External assignments completed
before entry are not component-applied changes.

The copied payload contains previous/final `cui_date_selection`, CHANGE kind and
the calendar ID. Metadata is UNKNOWN source, HAS_FRAME with the actual nonzero
active frame, no event index, activation, cause or host timestamp. Aggregate
flags are not evidence from which these missing facts can be reconstructed.

## Passive work and resource ownership

Required context/state/selection pointers, Styled theme and nonzero ID are checked
before calling legacy code; failed admission has no maintenance, callbacks or
state writes. Otherwise existing passive maintenance remains intact. Notifications
are suppressed outside active painted submission, under layout-only ancestry or
when Calendar is disabled. Inert/modal routing is still Core's existing behavior;
this API adds no routing or propagation policy and does not claim every reducer
branch uniformly checks input consumption.

Observer/user are borrowed through the call. Keep selection, state, theme, locale
strings, options and disabled-policy userdata alive and unchanged. Existing policy
calls can occur repeatedly during scanning and painting; there is no one-call-per-
action guarantee. The facade does not copy/retain policy userdata. Observers must
not mutate, free or rebind active resources, destroy context, or recursively submit
UI. They may set unrelated flags; apply omission/removal after outer return and
defer teardown through frame/renderer consumption. Payload fields themselves are
pointer-free and remain safe when copied after later frames or context destruction.

`tests/unit/test_picker_events.c` compares old/new selections, state, policy call
counts, focus, legacy result, semantics and draw commands for all three entrypoints.
It covers multiple/net-zero changes, same-date activation, keyboard navigation,
reversed range completion, year/month chooser silence, disabled-day bounds/policy,
passive presentation repair, disabled/inert/layout-only silence, missing observer,
copy lifetime, deferred omission and atomic pointer/ID admission. Callback-time
checks distinguish reduce-only semantics from Base/Styled completion. Legacy
`picker` and `picker_base_only` suites remain required. Tests use the private native
display wrapper. No browser, host accessibility or foreign binding proof is implied.


## DatePicker selected dates

The same header provides `cui_base_date_picker_events` and
`cui_date_picker_events`, mirroring the old arguments plus date handler. Base
returns `cui_calendar_event_result`; Styled returns `cui_picker_event_result` with
its exact old bool in `changed` and zero/one actual `change_count`. Base requires
both trigger and calendar IDs nonzero; Styled requires its trigger ID and theme.
Required pointers/IDs are checked atomically before legacy code.

Use `cui_base_date_picker_ex_events` or `cui_date_picker_ex_events` to forward
Calendar presentation and behavior options. Pass the extension before the
handler. The payload and observer timing are the same as on the original
paths. Base callers should use the same presentation options when they
subsequently submit the popup. See [Calendar forwarding](DATE_PICKER_CALENDAR.md).

Each wraps the complete original operation once, with no nested Calendar observer.
The event target is the **outer trigger ID**, even though Base also takes a separate
calendar ID. The observer runs after all original popup dismissal, focus restoration,
trigger formatting, layout and paint work (or the original early return). Opening,
closing, navigating and activating the same selected date do not alone notify.
A first range selection may notify while the popup stays open; completing a range
can notify after it closes. Only selected start/end date comparisons decide CHANGE.

A late Styled failure can return false even after Base has changed dates: for
example, first range selection followed by invalid popup viewport placement.
The facade preserves that bool and still delivers the applied date CHANGE after
close/focus restoration. Do not treat `changed` as a callback count or successful
render signal, and do not gate applied notification on that bool. There is no
invented error or close reason in the payload.

Global disabled or Calendar-disabled options suppress observers while keeping old
trigger/overlay maintenance. Active painted/frame, UNKNOWN/no-index evidence,
missing-handler editing, copied payload, borrowed policy/locale data and deferred
teardown rules match Calendar above. DatePicker overlay state retains its existing
lifetime and the standalone trigger has no date observer API.

DatePicker tests pair legacy/facade results, state, focus, locale/policy calls,
semantics and draw commands. They cover Italian locale labels, same-date close,
range completion, invalid viewport after mutation, close/focus at callback time,
null handler, multiple Base inputs with one callback, passive/disabled/inert/layout
silence, payload copying after destruction, deferred omission and atomic calendar-ID
admission. These remain native source proofs, not foreign or browser coverage.

The separate date-only actions picker has its own typed value with a single
or range shape. See [Observe preset and clear changes](DATE_PICKER_ACTIONS.md#observe-preset-and-clear-changes).
For a civil date and time, use the [DateTime observer](DATE_TIME_PICKER.md#observe-applied-date-and-time-changes).


## DatePicker popup events

Use `cui_date_picker_present_events` for Styled DatePicker or
`cui_base_date_picker_present_events` when you compose the popup yourself.
Supply a selection handler, a popup handler or both. For example, retain
`last_popup` in your app model and pass it to this render function.

```c
#include "cui/cui_picker_events.h"

static void save_popup(void *user, const cui_date_picker_popup_event *event) {
    *(cui_date_picker_popup_event *)user = *event;
}

void render_picker(cui_context *ui, cui_id id, const cui_theme *theme,
                   cui_date_picker_state *state, cui_date_selection *selection,
                   cui_rect viewport, cui_date_picker_popup_event *last_popup) {
    cui_date_picker_present_events(
        ui, id, theme, cui_string("Appointment"), state, selection,
        (cui_date_picker_options){.viewport = viewport},
        (cui_date_picker_calendar_options){0},
        (cui_date_picker_presentation_v1){0},
        (cui_date_picker_handlers){.popup = {save_popup, last_popup}});
}
```

A callback reports one net open/close edge per active call. Use `event->open`
and `event->reason` to distinguish trigger activation, Escape, outside
press, Calendar confirmation, picker disable and invalid Styled viewport.
Confirming the selected date closes the popup with reason SELECTION.
Completing a range closes it too; choosing the first endpoint keeps it open.
A routed Escape returns the month or year chooser to days without changing
the open state. A later Escape from days can close the popup. A full open/close
cycle within a call produces no popup event. If several edges
leave a net change, its final edge determines the reason.

The payload targets the trigger and carries the source and frame-local index
of the routed input. This legacy reducer decides before current semantics
admit an activation snapshot. Disable and invalid viewport carry frame
evidence only. If an input already dismissed the popup before disable was
applied, its dismissal reason wins. Each API keeps the existing input routing,
consumption and focus return.

Selection callbacks run first, then popup callbacks. Styled painting and focus
work finish before either callback. Base callbacks precede the caller's popup
composition. The popup payload is fixed before either callback runs. Both
handlers and their userdata are borrowed for the call and may update unrelated
app state. Copy the payload by value for later use. Defer picker/model removal or
context destruction until after the call and frame consumption.

The returned `selection` field preserves the existing event result.
`popup.open` reports the final overlay model state, `popup.changed` reports a
net edge from active submission, and `popup.event_count` counts actual calls
to the popup handler. Reading these fields has no side effects. Omission, inert
submission and layout-only submission produce no popup callbacks. Opening or
closing the overlay directly before submission establishes the starting state.
A failed popup scope submission can leave the model open.

Use the same popup handler with `cui_date_picker_actions_present_events`
for presets and clear or `cui_date_time_picker_present_events` for a civil
date and time. The Base counterparts use the same ownership and timing.
Pass the variant's typed value handler as `.selection` and the shared
lifecycle handler as `.popup`.

In retained C, closing a containing Dialog, AlertDialog, Sheet or Popover
silently dismisses the DatePicker or DateTimePicker popup. The applied date,
range and time stay available. Animated Sheets dismiss the popup when exit
begins. Observe the owner's completed Close for this case. Escape directed
to a picker still produces its own popup lifecycle event.

```c
#include "cui/cui_date_time_picker.h"

static void save_schedule_popup(void *user, const cui_date_picker_popup_event *event) {
    *(cui_date_picker_popup_event *)user = *event;
}

cui_date_time_picker_present_result render_schedule(
    cui_context *ui, cui_id id, const cui_theme *theme, cui_date_time_picker_state *state,
    cui_date_time_value *value, cui_date_time_picker_options options,
    cui_date_picker_popup_event *last_popup) {
    return cui_date_time_picker_present_events(
        ui, id, theme, cui_string("Appointment"), state, value, options,
        (cui_date_picker_presentation_v1){0},
        (cui_date_time_picker_handlers){.popup = {save_schedule_popup, last_popup}});
}
```

PRESET and CLEAR identify the respective action when it closes an open
popup. CLEAR covers the clear control and scoped Delete. If Calendar
already closed the popup during the same call, a later preset or clear can
change the value and the popup reason stays SELECTION. A preset can close
the popup even when it reapplies the current value.

In DateTime, changing the day or time leaves the popup open. Confirming
the current day closes it and reports the confirming input. Replacing the
value from the application can silently withdraw the popup during owner
synchronization. DateTime observes from the state after this synchronization.
The composed Styled pickers can reject a viewport during preflight and leave
the prior model state intact.

The gallery uses these handlers in all four DatePicker modes. Retained C
single-date pickers expose [queued popup events](BRIDGE_VALUE_NOTIFICATIONS.md#observe-a-retained-datepicker-popup-in-c).
Foreign builders expose the existing single-date value subset. The
standalone trigger remains a caller-managed composition helper.


## ColorPicker applied RGBA

`cui_base_color_picker_events` and `cui_color_picker_events` mirror the respective
legacy signatures and append `cui_color_handler`. Each returns
`cui_picker_event_result`, preserving the exact legacy bool in `changed` and
counting zero/one actual callbacks. The typed `cui_color_change` contains metadata
and previous/final `cui_color` RGBA bytes. All fields are pointer-free and copyable.

Each whole legacy operation runs once, including final HSV/drag/last_color state,
semantics and (Styled) painting, before notification. Comparison explicitly checks
r/g/b/a fields; it does not compare padding, formatted text or HSV. Several changes
coalesce and net-zero RGBA means no callback. A latent hue change while black or
achromatic need not change RGBA and is not an applied color event. External color
assignment before entry resynchronizes HSV without a component CHANGE.

A palette selection preserves the old alpha when alpha editing is off; the payload
reports that actual final RGBA, not the palette entry's unused alpha. Missing
handler does not inhibit edits. The unused user pointer is ignored. Required
context/state/color pointers, nonzero ID and Styled theme are checked before
legacy code. All other legacy validation remains unchanged.

Delivery requires active painted submission, a proven nonzero frame, enabled and
non-readonly options. Passive maintenance still runs, including HSV synchronization
and readonly/disabled drag cleanup. Metadata has CHANGE and outer picker ID,
UNKNOWN source, HAS_FRAME only, no index/activation/cause. There is no rejection,
BEGIN/COMMIT/CANCEL or owner-controlled color contract added here.

Keep palette/color/state/theme and callback userdata alive through the call. Do
not mutate/free/rebind active resources or recursively submit UI in the observer;
set unrelated flags and defer omission/teardown until return and frame/render
consumption. No payload points into the palette or retains userdata.

Color tests pair Base and Styled legacy/facade contexts for real palette clicks,
channel keys and saturation/value-plane pointer drags, comparing RGBA, HSV/capture,
semantics, results and draw commands. They verify alpha-off preservation, net-zero
updates, latent HSV silence, external RGBA resynchronization, absent-observer
editing, readonly/disabled cleanup, inert/layout-only silence, copied payload after
context destruction and deferred omission. Together with the original Picker and
Base-only suites these are native source proofs; foreign/browser parity is not
implied. The existing time field remains a separate future slice.
