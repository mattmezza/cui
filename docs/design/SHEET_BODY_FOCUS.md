# Sheet body focus reveal

## Coverage and decision

Base and Styled Sheet use the same caller-owned `cui_surface_state` and last completed body geometry for scroll input. Retained C and Styled Root submit the Styled Sheet, and the website uses the same WASM code. The viewport scrolls independently of the heading and footer. Core can route Tab and targeted accessibility Focus to a clipped, mounted body control. The Sheet leaves that control clipped.

Use the body viewport, content bounds and focus ancestry in the completed layout to reveal the newly focused control. Run the adjustment as the body is submitted, before subsequent input and scrollbar painting. Handle focus chosen by Core during the previous frame's final scope reconciliation. Only the body offset changes. Nested scroll regions keep their own offsets. If the target is clipped inside another scroll viewport, reveal that viewport's relevant vertical segment or the viewport itself. Separate portals, the scrollbar for this body, and controls in the fixed heading and footer do not move the body.

Use nearest-edge scrolling, limited by the measured range. When a control exceeds the viewport height, align its top. A subsequent wheel or scrollbar update can move an already focused control out of view. There is no continuous scroll lock. Sheet exit, inert content and the current focus scope retain their existing rules. The adjustment reacts to final keyboard-visible focus, including targeted accessibility Focus and programmatic focus. The input snapshot and body positions come from the same completed geometry. Concurrent replacement or movement of content after that snapshot can affect the accuracy of the reveal, just as it can affect wheel range this frame.

A second layout pass could use positions that change during this frame. It would also require coordinating scrollbar paint, borrowed scroll state publication and nested layout reducers. The existing `cui_core_new_focus_bounds` path and measured body reducer give the Sheet the same frame timing as its wheel and drag behavior with no new public state, action or resource. New event categories and retiming of existing callbacks are unnecessary. Existing focus, pointer, activation and Close results keep their current contracts.

## Verification

- Base and Styled C cover Tab and Shift+Tab, accessibility Focus, the first reconciled focus in an unadorned Sheet, body geometry, pinned controls, nested scrolling, stable manual scroll, and old input policies.
- The retained C submission path uses the same scroll reducer. Verify it directly with live headless state.
- Headless Chromium tabs to a clipped setting in the gallery, moves the body, and keeps the fixed Footer in place.
