# Style the MessageScroller jump button

| Entry point | State and lifetime | Timing and events |
| --- | --- | --- |
| Base MessageScroller | The scroller owns its offset, follow policy and transition. It registers the conditional button with the existing jump ID and accessible name. | Activation jumps synchronously. The frame result reports the jump and a wake deadline for the fade. |
| Styled MessageScroller | Existing options borrow optional custom content for painting. The legacy path paints a circular button. | Painting follows the Base operation and does not run input again. Immediate observers report applied offset then follow policy. |
| Retained MessageScroller | The bridge owns the scroller and copies authoring values. It exposes no independently removable child handle for the embedded action. | Existing scroll notifications describe the final submitted offset and policy. No separate Click is sent to the owner. |

## Contract

- Add an opt-in styled submission that paints the existing jump identity
  using the shared Button paint-only path. Keep legacy options, declarations
  and paint unchanged. The opt-in path uses the existing portal geometry,
  focus and activation ownership. Retain standard text/icon and the existing
  custom renderer option. Custom renderers own their content colors.
- Button scalar surface patches, focus modes, shadows and Draw V2 state
  backgrounds apply to the jump. The portal multiplies the entire button's
  paint by the scroller fade. Paint callbacks and C brush descriptors are
  borrowed during submission. Painting registers no separate semantic node
  or input reducer.
- Retained C copies a versioned geometry and content descriptor and reuses
  Button phase patches, background validation and cursor semantics. Text,
  accessibility name and embedded icon can be selected independently.
  Each setter preserves existing values on error. Retained defaults keep
  the legacy appearance until jump authoring is used.
- Keep the ordinary immediate observer and the retained FIFO. Pointer,
  keyboard and accessibility activation share the Base action and change
  notification order. The visible button is disabled during the tail fade.
  No event metadata, input propagation or lifetime rules change.

## Alternatives and delivery

Re-registering a regular Button in the portal could double activation or
replace the semantics owner. Duplicating the style resolver would make
hover, focus, color and shadow behavior drift. Use the existing reducer and
paint-only Button API, extended to support the same Draw V2 brushes.

Verify layout, conditional painting, hover and focus styles, fade opacity
and pointer/keyboard/accessibility activation. Add a gallery example and
exercise the retained conversation. Foreign language builders keep their
existing subset.
