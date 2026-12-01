# Responsive panes and Command measurement checkpoint

A styled Command measures and reduces its list during ordinary submission.
Result markup is virtualized, so the current width determines both the row
heights and which callbacks need to submit content. Ordinary Clay rows can
learn widths determined by later siblings only after Command returns.

| Current path | Width authority | Callback and state behavior |
| --- | --- | --- |
| Immediate Command in a known-width column | Open ancestor layout | Immediate measurement, viewport reduction, content and typed observers. The caller owns model storage and callback data. |
| Immediate Command in an intrinsic sibling-dependent row | Completed allocation from the previous frame | The current row width is laid out by Clay. Heights use the previous allocation and request one correction frame. |
| Retained Command | The bridge owns rows and the model. Its known-width placements use the same styled renderer. | Existing copied observations are queued in submission order. Language builders expose their current retained subset. |

## Additive C slice

Add a header-only pane presenter that uses `cui_responsive_columns` to reserve a
gap and allocate known widths from minima and grow weights. A narrow container
stacks the same panes at full width. Applications provide the current outer
width and the declared widths of all siblings in one call. The presenter wraps
each callback in a fixed-width column. A component such as Command or Textarea
can still use `width = -1` inside its pane. The pane callback also receives its
allocated logical width. Use stable IDs to preserve input and models across the
orientation change. The pane presenter applies no tracked layout ownership and
calls each callback once, synchronously, in descriptor order. Pane lists and
userdata are borrowed for this call. Validate the entire declaration before
submitting and use bounded scratch. Reserve source-independent typography and
state work for other slices. Retained and foreign builders keep their existing
composition entry points.

Fix Command's measurement in narrow, known-width columns so an available row
width of zero reaches the measure callback on the current frame. Add a Command
preview with a flexible result pane and a details pane, and exercise an actual
width-dependent result. Test first paint, threshold and reverse resize, invalid
plans and callback order, and unchanged activation on the next routed input.
Use the same solver in the rendered component and the examples.

## Intrinsic layout follow-up

Automatic late sizing of a legacy immediate palette inside an unconstrained
intrinsic row needs a separate design. Calling a legacy measure or content
callback during frame finalization can outlive stack data from its ordinary
submission and changes where errors and input are observed. Painting only the
rows from the earlier estimate can omit newly visible rows and accessibility
targets. Submitting every row overrides the documented virtualization and can
exhaust frame capacity. A replay of application composition can repeat state
and callbacks. Keep the existing settling path for these rows. A future late
layout API would need explicit borrowed lifetimes or copied descriptors, a
separate input stage, and bounded admission of visible subtrees. Review that
architecture before changing any legacy submission or dispatch timing.
