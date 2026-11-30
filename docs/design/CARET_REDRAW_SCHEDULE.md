# Schedule edit caret redraws

A blinking caret currently keeps Core redraw demand set from frame to frame.
Hosts that repaint on this demand submit roughly a display refresh worth of
frames every second even when the caret is the only thing changing. The
existing nonblinking paths for reduced motion and IME preedit already go
idle. Preserve each control's focus, editing and animation rules.

Expose a read-only frame schedule with separate immediate demand and an
optional positive delay to the next caret transition. The delay is measured
from the time submitted for the last completed frame. It remains fixed until
the next successful frame submission and starts at zero for a fresh context.
A host picks the earliest CUI or application timer, combines it with input
wakes, and advances elapsed time when submitting. Neither query dispatches
input or changes state. Keep the legacy boolean true if either demand exists,
so existing polling or display-refresh hosts keep blinking without changes.

Record the delay after frame finalization using the existing half-second phase,
including the invisible half. Reset it at the start of each admitted frame.
An omitted, disabled, inert, blurred, reduced-motion, composing or suspended
caret should leave no deadline. If an input event and a blink are both due,
the next frame retains normal input handling and editing activity can restart
the phase. Missed deadlines sample the current phase without replaying frames.
Core owns no timer, platform event, persistent callback or new allocation.

The gallery consumes the schedule, converts the delay to its monotonic host
clock and uses its existing earliest-deadline timer. It supplies real elapsed
time to Core while there was a caret demand, and keeps explicit component
animation deltas capped as before. Core only exposes a timer for the shared
Input, Textarea and Editor caret policy, including controls built on them.
OtpInput keeps its separate result deadline. Native callback and external
legacy hosts continue using the existing boolean until their loops adopt a
deadline-aware wait that preserves the elapsed interval.

Changing the legacy boolean would stop blinking in hosts with indefinite
idle waits. A Core-owned platform timer would alter dependency direction and
resource ownership. A fixed-rate host poll would still submit unnecessary
frames or delay other input. The additive query gives deadline-aware hosts
the information they need without changing the existing scheduling contract.

Verify immediate demand independently, exact phase transitions, focus and
lifetime, readonly/disabled/inert controls, reduced motion, preedit and the
SDL suspended-caret path. With the real gallery and a controlled browser
clock, count frames between transitions and verify that real editing input
still requests a timely frame.

## SDL3 manual host adoption

Add `cui_sdl3_wait_redraw` for applications that own their main-thread SDL
loop. The caller polls once after presenting to synchronize the latest IME
state. The wait takes the earlier of the caller's timeout and Core's next
edge. It subtracts time already spent composing and presenting, using the
same timestamp as `cui_sdl3_frame_delta`. Round the wait upward to a whole
millisecond and check the deadline again on return. IME, resize, input and
application wake events continue through the existing SDL queue, where the
host retains the first event for the next poll. Immediate demand skips the
wait. A shorter caller timeout can return without requesting a Core frame.

Preserve elapsed time across either type of timed wake and across input
that interrupts a pending Core deadline. With no Core timer, reuse the old
idle clock reset so waking a previously quiet host does not fast-forward
new animation. The API returns readiness without running a callback or
mutating Core. Keep `cui_sdl3_wait_events` for host-owned timekeeping and
existing callers. Route the distributable manual loop through the new wait.
Input and its blink transition are verified through the real SDL event loop
on a headless software driver, alongside the previous wait contract.

The SDL-owned `cui_sdl3_run` callback loop continues supporting callbacks
that supply a fixed frame delta. A numeric SDL callback rate can delay
input during sleep. Waiting inside an iteration can interfere with modal
resize. Adopting Core deadlines in that runner needs a separate opt-in and
a wake mechanism with a defined lifetime during callback shutdown.

## SDL3 callback host adoption

Add an opt-in `cui_sdl3_run_with_options` entry point with
`cui_sdl3_run_options.redraw_deadlines`. It leaves the existing application
record and `cui_sdl3_run` dispatch unchanged. An opting-in application uses
`cui_sdl3_frame_delta` immediately before submitting each frame. A caret
alone can then keep the callback loop in SDL's event-wait mode. Immediate
Core demand and existing private presentation-timer requests take their
existing paths. Pure idle still resets the clock when the next event arrives.

The main thread arms one SDL timer for the remaining interval after rendering.
A one-shot callback posts a privately registered SDL event and retries at short
intervals if SDL cannot enqueue it. Use SDL's queue directly so application
filters cannot discard this internal wake. The callback receives only the registered
event number. It never keeps a reference to the host, Core, application,
callback state or drawing resources. Cancel on the main thread when the loop
wakes for any reason or quits. A private wake already queued during removal
can cause an extra iteration. The next frame samples its actual time. The
runner owns one active timer handle. It falls back to continuous redraw if
it cannot register or arm a wake, and respects SDL hint overrides as before.

SDL continues to dispatch all input, resize and application events. No event
pump or sleep enters the frame callback. On platforms where SDL ignores the
callback rate hint, correctness still comes from elapsed frame time and
saving callbacks between transitions depends on the OS loop. Physical macOS
and Windows can be checked separately. The responsive C starter opts in.
Verify actual callback frequency, timer wakeups, early text input, disabling
blink, pending-timer shutdown, and Linux live resize. Test the original
runner alongside the new one.
