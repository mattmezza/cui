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
