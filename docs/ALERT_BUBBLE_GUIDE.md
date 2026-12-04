# Alert and Bubble slots

Source audit: GPUI Kit 0.7.1, commit `87d10ae5e1299d1be18670a37570c5402f952e34`, `crates/component/src/alert.rs` and `bubble.rs`. This is an original C implementation inspired by those contracts.

Alert retains INFO as its zero kind. `CUI_ALERT_DEFAULT` adds a neutral surface. Info, success, warning and error use the corresponding theme foreground, border and tinted surface. A banner removes the border/radius and omits title text and the title callback. `title_content`, `content`, and `action` replace or extend the text slots in that order. Dismissal still returns activation and optionally changes caller-owned `visible`.

`cui_bubble()` accepts message text or a custom `content` callback, incoming/outgoing alignment, an optional reaction callback and top/bottom ordering. Filled text uses `on_primary`; semantic variants use their kind foreground. Secondary/muted use a subdued neutral surface; outline uses background and border; ghost removes surface and padding. `cui_bubble_foreground()` supplies the same foreground when composing through the legacy begin/end API.

```c
cui_bubble(ui, id, theme, (cui_bubble_options){
    .variant = CUI_BUBBLE_SUCCESS,
    .alignment = CUI_BUBBLE_OUTGOING,
    .width = 400,
    .message = cui_string("Saved successfully"),
    .announcement = CUI_BUBBLE_ANNOUNCE_POLITE
});
```

Callbacks run synchronously with borrowed context/theme and a semantic foreground. Use percentage-width boxes to fit the current parent; a callback must balance all begin/end calls and must provide its own controls through base-backed components. Custom text chooses the supplied foreground explicitly. Supply `accessible_name` when custom content has no message text. Callback/user storage remains caller-owned; no retained allocation occurs. Invalid Bubble enums omit the component.

The convenience Bubble reserves up to 80% of its row for the surface (100% for ghost) and aligns its content within that region. A positive width specifies row width; zero uses parent width. With `state == NULL`, reactions occupy normal flow above/below, aligned along the row. Supply a unique zero-initialized caller-owned `cui_bubble_state` to measure the first frame and settle an overlapping pill on the selected surface edge. The pill extends three quarters of its height outside the surface, reserves room within the row to keep adjacent bubbles from covering controls, and inherits ancestor clipping. Geometry changes request a bounded measurement redraw; changes to custom slot content require incrementing `content_revision`. Width, variant, alignment, reaction presence and theme font/padding changes trigger measurement automatically. The cache must not be shared between IDs. Exact first-frame anchored placement is not promised: Core has no current-frame measured-anchor attachment primitive. There is no separate BubbleGroup API; compose a column using existing layout boxes. These remain explicit parity gaps.

Alert publishes ALERT; Bubble defaults to a passive GROUP, with POLITE mapping to STATUS and ASSERTIVE to ALERT. These roles request semantics only. Actual announcements depend on host/native/browser accessibility adapters and are not proven by headless role tests. No reaction area itself becomes a tab stop; controls composed within it preserve their own button semantics.

## Choose severity in retained C

Use `cui_bridge_set_severity_v1` with an existing Alert or Bubble handle.
The same `INFO`, `SUCCESS`, `WARNING` and `ERROR` severities select the
active theme's accent and tinted surface. Alert adds its matching icon,
severity label and border. Bubble keeps its plain message layout.
To give either surface depth, query the retained handle for ROOT and use the
same typed CSS-style shadow setter as GroupBox.
[Retained frame shadows](BRIDGE_PART_SHADOWS.md#alert-bubble-and-groupbox-frames)

```c
#include <cui/cui_bridge.h>

cui_bridge_status show_build_result(cui_bridge_app *app, cui_bridge_node alert,
                                    cui_bridge_node bubble) {
    cui_bridge_status status =
        cui_bridge_set_severity_v1(app, alert, CUI_BRIDGE_SEVERITY_SUCCESS_V1);
    if (status != CUI_BRIDGE_OK)
        return status;
    return cui_bridge_set_severity_v1(app, bubble, CUI_BRIDGE_SEVERITY_INFO_V1);
}
```

`CUI_BRIDGE_SEVERITY_NEUTRAL_V1` selects a neutral Alert or muted Bubble.
`CUI_BRIDGE_SEVERITY_DEFAULT_V1` restores the original info Alert or filled
Bubble. The change takes effect on the next frame and queues no event.
Set message text that conveys the outcome in words. Bubble keeps its passive
Group role. Alert uses its existing Alert role.

Open **Review details** in the
[Reports workspace](../bindings/bridge/examples/notification_composition.c)
to see a success Alert inside a Notification. Check for the setter symbol
when loading an older shared provider. This setter is available in retained C.

## Keep a document filling the space beside an Alert

Place a retained Alert in a definite Column before or after a filling
TextView or other growing viewport. Use `cui_bridge_set_text` for the title
and `cui_bridge_set_detail_text` for the message. The Alert fits its content
within the current Column width. The Column subtracts its wrapped height,
including the severity header and spacing, before allocating the viewport.

Given an existing retained Column, create its Alert and document in the
order they should appear.

```c
cui_bridge_node notice, document;
cui_bridge_node_create(app, column, CUI_BRIDGE_ALERT, "status", &notice);
cui_bridge_set_severity_v1(app, notice, CUI_BRIDGE_SEVERITY_WARNING_V1);
cui_bridge_set_text(app, notice, "Waiting for review");
cui_bridge_set_detail_text(app, notice, "Share the draft when the report is ready.");
cui_bridge_node_create(app, column, CUI_BRIDGE_TEXT_VIEW, "report", &document);
cui_bridge_set_visual_size(app, document, -1, -1);
cui_bridge_set_text(app, document, "Quarterly workspace report");
```

You can also place the Alert inside a content-sized Column with padding.
The outer Column uses the group's current wrapped height. When the width
or scoped text size changes, the document viewport adjusts on the same
frame and keeps its focus. [Retained responsive layout](RESPONSIVE_LAYOUT.md#fill-the-height-between-a-toolbar-and-a-status-bar)

## Share typography with status messages

Set box text defaults above an Alert or Bubble to share the pane's type.
Alert applies the scope to the built-in title, message, severity caption and
optional text icon. Bubble applies it to its built-in message. Severity
determines the foreground in both components. A composable slot chooses how
to submit its own text. Alert's `scale` still multiplies its font sizes, and
the severity caption stays at 80% of the body size.

```c
cui_begin_box(ui, 0, (cui_box){.width = pane_width, .gap = 12});
cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
    .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
              CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
    .style = {.family = 2, .weight = CUI_TEXT_WEIGHT_SEMIBOLD},
    .font_size = 24,
    .line_height = 32,
});
cui_alert(ui, alert_id, &theme, (cui_alert_options){
    .kind = CUI_ALERT_WARNING,
    .width = pane_width,
    .title = cui_string("Storage is almost full"),
    .message = cui_string("Archive old reports before publishing this review."),
});
cui_bubble(ui, reply_id, &theme, (cui_bubble_options){
    .variant = CUI_BUBBLE_SUCCESS,
    .alignment = CUI_BUBBLE_OUTGOING,
    .message = cui_string("Workspace files have been archived."),
});
cui_end_box(ui);
```

Use a font family ID from your host. In retained C, use the same fields in
`cui_bridge_text_defaults_v2` on an enclosing container. This also applies
inside a named Notification Body. Short Bubble messages keep their natural
width, and long messages wrap at the current surface limit. A measurable
reaction pill requests another frame when the laid-out message changes its
anchor. Increment `content_revision` when replacing custom slot content.
Try **Larger type** in either WASM preview.
[Box typography](TYPOGRAPHY.md#share-typography-with-a-box)

## Verification

Headless evidence: `tests/unit/test_alert_bubble_slots.c` exercises both themes, every Alert kind/Bubble variant, slot ordering, incoming/outgoing placement, top/bottom reactions, first-frame measurement and settled overlap without perpetual redraw, passive status semantics and disabled action controls. Existing content tests cover controlled dismissal. The gallery Bubble story demonstrates semantic kinds, alignment and measured reaction pills. `tests/web/test_alert_bubble_slots.py` checks actual WASM paint colors, placement and reaction ordering at desktop/mobile widths. Pointer/Enter activation is covered headlessly and real Chromium CDP touch toggles are covered in the browser. Native screen-reader announcement delivery remains unverified.

The typography tests verify scoped paint, wrapping during resize, and reaction
placement after a line-height change. Chromium also compiles the larger-type
preview code.
