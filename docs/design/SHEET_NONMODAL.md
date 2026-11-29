# Nonmodal Sheet input

| Current route | Input, state and delivery |
| --- | --- |
| Immediate Base and styled Sheet | Caller-owned state. The reducer opens a modal focus scope, evaluates dismissal synchronously and reports one completed close after any exit. Modal exit suppresses frame input. A transparent backdrop changes paint. |
| Retained C Sheet | The bridge owns the state and options. A step submits the same modal Surface. Child Click and the completed Close share the existing copied queue. |

The pinned [Sheet composition](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/sheet.rs) has separate overlay and focus policies. CUI will offer an explicit persistent nonmodal Sheet for a workspace inspector. It leaves the background available to pointer, keyboard and assistive technology. It omits the backdrop, stays open on outside presses and covers underlying pointer activations at the panel itself. Tab follows the surrounding scope. Escape keeps the existing Core routing to the owning or last active scope and honors the existing dismissal option. Retained authors opt in while closed using an additive configuration flag. Immediate authors use the nonmodal entry point consistently for an open lifetime.

The existing synchronous request policy, borrowed submission callbacks and completed result remain in use. For nonmodal close, focus outside the Sheet stays where it is. Focus within the Sheet returns to the eligible trigger. Current scope semantics withdraw in either case. An animated nonmodal exit discards prior input and held captures belonging to the Sheet. Background events retain their targets and can still activate controls. Events delivered earlier in submission keep their original effects. The modal and Popover contracts stay on their current paths.

Keeping paint, dismissal, Core routing and exit-time consumption separate avoids making transparent paint change input. Passing a nonmodal policy through the existing scope mechanism reuses Core's routing and cancellation. The only Core refactoring extracts its existing scope withdrawal so current semantics can be removed while preserving outside focus. A separate overlay dispatch pipeline would duplicate ownership of focus and pending input. A pointer-pass-through mode with a trapped keyboard focus is a separate policy and needs independent accessibility design.

Verify Background and Sheet Buttons, panel pointer occlusion, Tab and Escape, closing with either focus location, once-only close after exit and both immediate and retained legacy paths. Check the gallery semantic modal flag and interactions in headless Chromium. This slice exposes C and records omitted dedicated language helpers.
