# ColorPicker popup design

This is a design checkpoint. The [shipped HSLA entry](../COLOR_HSLA_ENTRY.md)
provides the model and Input. The [frozen-source audit](COLOR_PICKER_SOURCE_AUDIT.md)
records the remaining popup behavior. This checkpoint extends that audit with
the C event contract for the popup.

## Existing coverage

| Surface | Owner and result | Callback and timing | Lifetime |
| --- | --- | --- | --- |
| Inline Base and Styled ColorPicker | Caller owns RGBA and HSV interaction state. The result describes net byte-color change. | An optional events facade observes a net change after Base reduction or Styled paint. Metadata has frame identity when available. | State persists across frames. The frame callback borrows userdata and a copyable fixed-size payload. |
| Base and Styled HSLA entry | Caller owns an address-stable state with optional committed and preview values, a bounded hex draft, and edit history. Results count accepted and rejected submissions and close requests. | One optional aggregate commit notification after Base semantics or Styled paint. A close request describes the entry's intent. | Caller initializes and destroys the editor. Copied results outlive the submission. |
| Popover helpers | Caller owns the overlay and can opt into controlled dismissal. Existing helpers provide placement, focus scopes, and trigger links. | Existing controlled dismissal can synchronously accept or veto a routed request. | A popup scope is current-frame registration. Overlay geometry comes from the last completed frame. |
| Browser screen sampler | The browser host owns the asynchronous request. Its validated result is an external model update. | Browser completion follows the host's lifetime and stale-request checks. | No screen-sampling state belongs to the popup. |

## Proposed first slice

- Add a Styled C popup with a named Button trigger, a bounded palette, and an
  editable hex field. The caller owns the address-stable popup state and a
  nested HSLA entry model. Use the existing entry synchronization operations
  between submissions for programmatic selection and clearing. The trigger
  shows the committed color or an empty placeholder. Palette and hex previews
  stay inside the popup until a commit.
- Build the trigger and swatches from existing activation and focus primitives.
  Use the existing viewport placement rules and a portal. Expose the trigger's
  expanded state and link the admitted panel. Swatches have stable slot IDs,
  accessible hex names, and selected state derived from the committed value.
  Equal colors in different slots remain separate focus stops. Supply a
  theme-derived default palette and accept a bounded caller override.
- Use a modal focus scope for the open popup. A new opening starts at the hex
  field and consumes only the stale input already routed to the preceding
  lifetime of that scope. The trigger opens on admitted click, keyboard
  activation, or targeted accessibility activation. While the panel owns
  focus, a primary press outside or an Escape already routed to this scope
  closes it. Other scopes keep their own input. Close withdraws the panel's
  current semantics before paint and restores its trigger when eligible.
- Submit at most once per frame per state. Inert and layout-only submissions
  have no lifecycle or color changes. Omission withdraws the panel from the
  frame. Resubmission after a frame gap starts closed. When an open control
  becomes disabled, withdraw the panel silently. The committed color survives
  both cases. Reset transient preview and draft on the next fresh opening, so a
  cancelled partial draft cannot leak into a new interaction. If draft reset
  cannot allocate, keep the trigger closed and return the model outcome.

## Event contract

A successful swatch activation or valid hex submission commits the value,
including an explicit selection of the current color. An incomplete Enter
keeps the popup open and reports a rejected submission. Swatch hover previews
on pointer entry. Pointer exit leaves that preview intact. A valid hex edit
also previews without committing. Programmatic sync, preview, and restore
keep the entry's existing silent behavior.

The popup has one terminal interaction per submission. A routed Escape or
outside press takes priority before children reduce input, matching the
existing overlay submission model. Otherwise the first eligible swatch or
hex commit in frame order wins. Reducing the hex editor must preserve its
ordered edit/submit behavior. Treat a first admitted swatch as the upper bound
on hex reduction, or use one ordered reducer. Later events for a closing
scope cannot mutate its color or draft. Verify both mixed-event orderings
before making this claim in the public header.

Return a copyable result with actual open state, model outcome, rejection
count, final optional selection and preview, and terminal cause when present.
Provide synchronous typed notifications for a successful commit and an actual
user open or close transition. For selecting and closing together, both
callbacks see the updated model and closed scope. Deliver close before commit.
Commit metadata targets the originating swatch or input. Record frame, queue
index, and source only when existing primitives supply them. Copy activation
evidence only from a genuine activation snapshot.

A commit is a notification of an applied value. The caller can keep a separate
application model and synchronize it in a later submission. This first slice
adds no veto policy. Acceptance, input consumption, and platform defaults stay
independent. The popup claims a routed dismissal or activation through the
existing event consumer. It does not prevent host defaults or apply a general
capture/bubble policy. Result reads never replay handlers. Apps perform a side
effect through their callback or their result processing.

Snapshot options and handler slots at function entry. Borrow names, palette
storage, theme, and userdata through return. Callbacks may update separate
application state. Recursively submitting the control, altering its live
state or borrowed inputs, and destroying the UI context during dispatch
remain unsupported. Payloads have no pointers and can be copied for later
processing. Reuse the hex model's existing bounded editor and Core's frame
capacities. Palette storage remains caller-owned and is never retained.

## Alternatives and delivery

Changing the legacy HSV state to use HSLA would lose existing color and callback
semantics. Keep the inline and HSLA entry APIs unchanged. Painting the child
directly inside the existing Popover begin call would emit its panel commands
before the child could close it. Use the same placement and focus primitives
with a separate reduction and paint phase. The shared input dispatcher needs
no replacement.

1. Ship popup, palette, and hex entry in immediate Styled C, with a runnable
   WASM view, exact public header, and copied event examples. Keep the classic
   inline picker available. Validate pointer, keyboard, targeted accessibility,
   Tab order, bounds, omission, disabled state, mixed-event ordering, and
   focus return on the first closed frame. Exercise the legacy paths alongside
   the new one.
2. Add the HSLA tab and four controlled channels. Evaluate channel commits
   that leave the popup open separately from terminal selection. Cover
   precision, equal-value behavior, tab navigation and touch. Preserve the
   hex and palette contract.
3. Add retained C composition after verifying the immediate contract. The
   existing retained and Python, JavaScript, TypeScript, Go, and Rust APIs
   currently expose inline byte-color behavior. Their generated headers
   are independent of any new popup builder support. Extend those bindings
   after the C, accessibility and Linux gates.

## Channel tab contract

The palette-only submission just shipped provides the compatibility baseline.
Enable the second tab explicitly in options. The same caller-owned popup
keeps a Palette or HSLA view and four bounded Slider models. A fresh opening
starts at Palette and focuses the shared hex field. Replacing the visible tab
resets its scroll and gesture state. Base Tabs provides the two keyboard and
accessibility targets. Typed Slider models provide pointer and touch capture,
keyboard steps and targeted numeric accessibility actions.

Dismissal remains first. Resolve tab selection before reducing the visible
body. Existing hex submissions and swatch commits keep their terminal rules.
A successful hex submission closes before any channel edit is applied in
that frame. A tab switch withdraws the previous controls. A resumed HSLA
tab starts with fresh Slider state. This uses submission order and the
existing routed target checks. It adds no global dispatch or event phases.

The HSLA tracks use normalized values and .01 steps. Their base color is the
last valid preview, including a valid hex draft, or opaque red when empty.
An admitted Slider UPDATE sets only the named channel. Different channels
compose, and each Slider reduces its own events in queue order. Apply the
result once after reducing the visible channels, with an exact float owner
transaction. Update the preview and displayed hex without reparsing the
editor. Pointer cancellation ends the gesture and retains already applied
values. A failed replacement preserves the owner and produces no change
notification. The Slider still owns consumption of the admitted input.

Channel application leaves the popup open and has an optional typed
synchronous CHANGE notification after submission. It reports the previous
and resulting values, channel mask, applied UPDATE count and the latest real
input from the batch. The last input describes only that update. Same-value
updates remain observable. Results carry the same copied facts without
dispatching. The existing terminal COMMIT and lifecycle notifications keep
their ordering and lifetimes. Switching tabs is visible in the result.

Use four small context-owned RGBA ramps as renderer-neutral track artwork.
Sample each ramp from the same HSLA conversion used for the selected color.
Keep storage valid until rendering, and change bitmap revision when the
sampled bytes change. The artwork does not handle input, and the thumb and
gradient share track endpoints. Validate hue endpoints, alpha, model
precision, multiple changes, legacy terminal order, tab focus/semantics,
numeric accessibility, captured touch, and the actual WASM story. The
retained and handwritten language builders still expose inline RGBA.
