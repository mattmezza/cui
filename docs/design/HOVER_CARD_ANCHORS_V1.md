# HoverCard anchored placement

The pinned [Popup host](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/base/src/popup.rs)
matches one of eight popup anchors to the opposite trigger edge. The
[positioner](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/base/src/positioner.rs)
clamps the measured panel with an 8-pixel margin and preserves the requested
side. Base HoverCard defaults to TopCenter with zero geometric gap. The
Styled content recipe supplies a visual offset separately.

The C [dismissal audit](HOVER_CARD_DISMISSAL_RELATIONSHIP_AUDIT.md) and
[panel checkpoint](HOVER_CARD_PANEL_V1.md) describe state, events, admission
and paint. The existing HoverCard starts at one side of the trigger, flips
when the opposite side fits better, and remeasures intrinsically sized content
after layout. Its trigger position comes from the preceding layout. Tooltip
uses the same legacy placement helper.

Add `anchored` and `anchor` to the unpublished immediate C
`cui_hover_card_presentation_v1` record before integration. This avoids a
second presentation wrapper. The public types on the current main and
installed packages are outside this record. A NULL record or `anchored=false`
keeps legacy placement, including when `anchor` is nonzero. Use the existing
`cui_popover_anchor` names and `cui_hover_options.gap` in logical pixels.
In anchor mode, zero means no gap, signed values are allowed and `side` is
inactive. Invalid active fields fail before the reducer or contact workspace
changes. No legacy structure or function signature grows.

Reuse the portable anchor solver, passing an explicit gap and disabling the
arrow. Fit the card within the viewport, with an 8px margin that decreases
for viewports below 32px so the usable box remains positive. Keep the CUI
height cap and wrapping behavior, including oversized inputs. Source anchor
alignment and clamp match when the panel fits. The pinned implementation can
allow content larger than the available viewport.

Use preceding trigger geometry for submission and look up the current
trigger during the existing post-layout prepaint. A read-only private helper
allows the named trigger lookup across portal layers. If it moved or vanished,
request a follow-up. Combine this with the existing intrinsic measurement
watcher and preserve quiescence once both geometry inputs are stable. The
first panel admission still needs a completed trigger layout. Current-frame
prepaint may request another frame and will never move already laid-out
semantic or input bounds. This avoids a second layout pass and keeps paint,
input and the semantic snapshot on the same geometry.

Preserve the current event reducer, observer timing, typed results and
relationship behavior. Existing binding APIs retain their scope. Cover all
eight fixed anchors, signed gap, viewport clamp, intrinsic fit and reflow,
trigger movement, redraw quiescence, invalid preflight and legacy calls in
headless tests. Add a gallery anchor selector and verify actual WASM placement
including wrapped content, touch and edge clamping. Panel occlusion and native
accessibility remain separately tracked.
