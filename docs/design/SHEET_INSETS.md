# Sheet viewport insets

| Current entry point | Geometry ownership and input |
| --- | --- |
| Base and styled C Surface | The caller supplies the viewport and optional uniform margin on every submission. Core keeps pointer routing and modal focus. Surface owns resize state, current motion and the completed close result. |
| Retained C Sheet | The bridge supplies the app's current viewport, copies the existing configuration and optional paint, and delegates to the same Surface reducer. Child events and the completed Close use the existing bridge queue. |

The pinned Sheet [placement implementation](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/sheet.rs) reserves space for the title bar independently of window frame insets. Its overlay covers the window content. CUI will support explicit logical top, right, bottom and left insets so apps can reserve space for custom chrome or adjacent panels.

Add a shared, pure viewport resolver and extend the styled C entry point with a
presentation value containing style and insets. The panel and its resize
affordance use the inset viewport. The modal backdrop uses the original
viewport. The legacy uniform margin still applies within the inset viewport.
Motion enters and exits through the selected edge of that viewport using the
existing Surface animation. The original modal scope, outside-press policy
and existing event timing still apply. Insets are layout geometry rather than
client hit exclusions. During motion, part of the panel can cross the inset.

Each requested inset is finite and between zero and 4096 logical pixels.
When opposite insets would leave less than one logical pixel, reduce that axis's
pair proportionally to leave one logical pixel, or the entire viewport extent
when it is smaller than one. Invalid inputs leave the resolver output intact
and fail the styled entry point before reduction. Base-only authors may use
the resolved viewport in the existing geometry, reducer and resize calls.

The immediate presentation is passed by value. Retained C copies four floats
via an additive, size-checked setter between steps. Passing zero and NULL
resets the override. This may change while open as the window chrome changes.
The retained user resize value is preserved and clamped to the current legal
extent by ordinary Surface geometry. No new event or borrowed callback is
required. Dedicated language-builder setters remain follow-up.

Changing the existing options or bridge configuration struct would break
their callers. Supplying only a smaller viewport to styled Surface would also
shrink backdrop paint. Offsetting only the painted panel would leave resize
limits and semantic geometry out of sync.

Verify fractional and asymmetric insets, exhausted inputs on a narrow frame,
all placements, matching panel and resize semantics, backdrop coverage, close
from the inset zone, rollback after invalid calls, and application in retained C
while the Sheet is open. The browser story should provide the same option with
copyable C and test the inset panel, wheel-scroll and fixed footer together.
