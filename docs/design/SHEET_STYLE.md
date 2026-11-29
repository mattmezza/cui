# Sheet panel and backdrop styling

The [frozen Sheet reference](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/sheet.rs)
refines the background, border, typography, padding and spacing of the panel.
It supplies a separate overlay to its base component. CUI's legacy Surface
begin draws theme defaults and uses an independent modal focus scope.

| Route | Ownership and events | Timing and lifetime |
| --- | --- | --- |
| Immediate Surface | App owns state, close policy and optional observer. Styled begin submits backdrop, panel, heading and scrolling body. | Close decisions and completed results follow the existing reducer, including animated exit. Panel paint currently uses theme defaults. |
| Retained Sheet | Bridge owns state and copies config. Children remain ordinary retained nodes. The app receives completed Close in the shared queue. | Config is chosen between lifetimes. This slice allows changing appearance between steps. It adds no event or retained callback. |

Add a value-only `cui_sheet_style_v1` and `cui_sheet_begin_v1`. Explicit
fields select the panel fill, foreground, border color and width, radius,
padding, gap and backdrop color. Inactive fields inherit the legacy theme.
The foreground colors the heading and sets the scoped text default for
body components that inherit it. The description keeps its muted style.
The panel applies padding and its header and body use the gap. An authored
footer can still choose its own layout. Theme styles reach the default path
through the same renderer. An invalid style returns before reduction. Style
is passed by value and never retained by the immediate component.

Backdrop paint is independent of input. Transparent paint keeps the modal
scope and the configured outside-dismiss policy. Nonmodal Sheets, input
handoff and top-inset geometry are separate design work. A generic paint
patch after submission could customize the caster or fill, but cannot make
the first frame's body width reflect the new padding or set scoped typography.
An explicit Sheet presenter avoids adding unused fields to other Surface
families or changing the old layouts and signatures.

Retained C gets an optional copied style with reset and the existing POPUP
shadow target. The target casts on the visible panel, including during motion,
and is conditional while closed. Scalar style can change while open, using the
same Surface semantics. Add a runnable drawer example and a theme-aware gallery
option with a transparent-backdrop variant. Dedicated foreign-language helpers
remain follow-up, and their existing Sheet methods retain compatibility.

Verify the inactive style against legacy, active first-frame geometry and draw
commands, transparent backdrop with modal input and dismissal, and invalid
styles without input reduction. Exercise retained runtime style replacement,
reset, shadow layers and close timing. Check the styled gallery with headless
Chromium, including the copied C excerpt.
