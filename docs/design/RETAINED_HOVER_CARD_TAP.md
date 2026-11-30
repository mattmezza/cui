# Tap policy for retained HoverCard

The desktop configuration in [Retained HoverCard presentation](RETAINED_HOVER_CARD.md)
has a component-owned hover model, an optional focus scope and queued Change.
It currently has no way to assert that its trigger accepted an activation.
Ordinary retained Buttons already call their internal activation handler
synchronously during Button submission. ButtonGroup uses a corresponding
segment handler. Both subsequently enqueue Click. The queue can overflow,
and reading it is an application operation after the step.

Add optional flags to the existing size-checked configuration record for tap
toggle, conservative outside tap, and raw primary release. Outside tap and
raw release are mutually exclusive opt-ins within tap mode. Desktop
configurations and the legacy entry points retain their behavior. A tap card
requires a Button anchor. Authors can configure before assigning the anchor.
Use a distinct Button and submit it first, as in the immediate C API. Cases
where a group segment renders before the card follow the same rule.

A retained Button records the frame of accepted activation inside its existing
handler, before queue admission or any group selection mutation. A card reads
only its own trigger's same-frame stamp. The frame-level Boolean summarizes
whether the trigger accepted at least one activation. All trigger Clicks
continue through their existing queue path in order. Processing Change cannot
replay a Click or toggle. Changing the card does not consume input or veto
a Button action. Focus and activation remain separate.

The existing HoverCard reducer owns ordering: outside dismissal is evaluated
first, accepted activation toggles from entry-open, then disabled, Escape and
placement can close. Keep the existing applied Change after child composition
and leave its payload and timing unchanged. Source of a model transition can
be composite, so preserve the current event payload. Continue using normal
scope behavior for Enter, Space, Tab, closing and return focus.

For conservative outside detection, store the bounded contact workspace with
the card's copied configuration. Reset pending contact when the configuration
successfully changes or the anchor changes or is removed. Omission resets
contact on readmission through the existing frame-sequence check. Close,
removal and shutdown use the normal owned resource lifetime. No event pointers,
handlers, payload buffers or borrowed descriptors are retained.

A scan of queued Clicks would tie model acceptance to capacity and external
polling. Raw coordinates would mistake cancellations, rejected actions and
unrelated contacts for accepted activation. A general input dispatcher would
duplicate the existing Button and HoverCard reducers. Use the synchronous
activation stamp without introducing new dispatch. The immediate C rules
still apply to outside releases: submit the card after other relevant input
consumers because a later consumer cannot undo its decision. Retained touch
uses the host's input stream. The current C bridge mouse injector does not
synthesize touch, so headless tests can inject Core touch events and the SDL
path can use its existing finger events.

Regression tests should cover desktop compatibility, genuine pointer,
keyboard and accessibility activation, touch cancellation, a later anchor,
disabled and removed nodes, multiple activations aggregated per frame, queue
saturation, outside policy distinctions and child focus. Public flags remain
inside the existing wire layout. Older providers may reject them with the
existing invalid-argument status. The foreign builder wrappers remain on their
documented subset while C APIs are prioritized.
