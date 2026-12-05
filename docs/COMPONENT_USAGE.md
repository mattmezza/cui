# Component composition, state and interaction

CUI composes visible UI each frame between `cui_begin_frame` and `cui_end_frame`. The context retains focus, prior hit regions, resources and transient routing. Application-owned values and explicit models persist between frames. A persistent model is not a retained application widget tree. Model-only families require application composition; this guide does not claim complete upstream parity. See the [implementation manifest](gpui-parity.json) for per-family limitations.

This guide mirrors [component-usage.json](component-usage.json), the website metadata. “Immediate frame submission” means values/descriptors suffice; “application model + frame composition” highlights explicit persistent model, behavior or resource storage. Both use the same frame engine.

Keep stable IDs for the same logical controls. Retain borrowed strings, arrays, buffers and callback user data for the lifetime documented by each header, including through `cui_end_frame` when deferred layout/painting uses them. Model-bound arrays may need to survive until the next successful bind/rebuild; notification and host registrations outlive a submission. Never retain callback-borrowed URLs without copying. See [frames and callbacks](IMMEDIATE_AND_STATE.md) and [core lifecycle](CORE.md).

Component action/change callbacks run synchronously at the API's event-reduction point; model operations may also emit events. Speech recognizer/input callbacks may originate outside frame submission; queue reports and pump on the owning thread. User pointers must be valid for that call and for any longer registered-model lifetime. Rendering another frame alone must not replay application side effects. Content/render/paint/measure callbacks are for composition and may run during measurement; never put saving, network requests, deletion or other application actions in paint-only callbacks.

For example, inside an active frame, save only on activation:

```c
if (cui_button(ui, save_id, theme, cui_string("Save"), false))
    save_document(app);
if (cui_checkbox(ui, notify_id, theme, cui_string("Notifications"),
                 &app->notifications, false))
    persist_preferences(app);
```

The checkbox updates the application's bool. Controlled Switch/Toggle `on_change` receives the requested bool; accept by updating the authoritative value or reject by leaving it unchanged. See the complete [controlled callback example](IMMEDIATE_AND_STATE.md#use-a-controlled-callback). Initialize models once, retain them across frames, and destroy/dispose allocated models explicitly. External model changes should invalidate the context; honor animation deadlines and reduced motion.

## Component index

- [Accordion](#accordion)
- [AlertDialog](#alertdialog)
- [Alert](#alert)
- [Attachment](#attachment)
- [Avatar](#avatar)
- [Badge](#badge)
- [Bubble](#bubble)
- [Button](#button)
- [Checkbox](#checkbox)
- [Clipboard](#clipboard)
- [Collapsible](#collapsible)
- [DropdownButton](#dropdownbutton)
- [Empty](#empty)
- [Focus Trap](#focus-trap)
- [GroupBox](#groupbox)
- [HoverCard](#hovercard)
- [Icon](#icon)
- [Image](#image)
- [Kbd](#kbd)
- [Label](#label)
- [Marker](#marker)
- [Message](#message)
- [MessageScroller](#messagescroller)
- [Notification](#notification)
- [Pagination](#pagination)
- [Progress](#progress)
- [Radio](#radio)
- [Rating](#rating)
- [Shimmer](#shimmer)
- [Skeleton](#skeleton)
- [Spinner](#spinner)
- [Stepper](#stepper)
- [Switch](#switch)
- [Tag](#tag)
- [Toggle](#toggle)
- [Tooltip](#tooltip)
- [Calendar](#calendar)
- [ColorPicker](#colorpicker)
- [Combobox](#combobox)
- [DatePicker](#datepicker)
- [Editor](#editor)
- [Form](#form)
- [Input](#input)
- [Input Group](#input-group)
- [NumberInput](#numberinput)
- [OtpInput](#otpinput)
- [Questionnaire](#questionnaire)
- [Select](#select)
- [Slider](#slider)
- [Speech](#speech)
- [Textarea](#textarea)
- [TimeField](#timefield)
- [Carousel](#carousel)
- [DescriptionList](#descriptionlist)
- [Dialog](#dialog)
- [Dock](#dock)
- [List](#list)
- [Menu](#menu)
- [Popover](#popover)
- [Resizable](#resizable)
- [Root View](#root-view)
- [Scrollable](#scrollable)
- [Settings](#settings)
- [Sheet](#sheet)
- [Sidebar](#sidebar)
- [StatusBar](#statusbar)
- [Tabs](#tabs)
- [Theme](#theme)
- [TitleBar](#titlebar)
- [Toolbar](#toolbar)
- [Tree](#tree)
- [VirtualList](#virtuallist)
- [Chart](#chart)
- [Command](#command)
- [DataTable](#datatable)
- [Plot](#plot)
- [Table](#table)
- [TextView](#textview)

## Accordion

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains bool expansion values and optional per-panel cui_disclosure_motion arrays.

**Interaction:** Immediate C can observe each expansion write and compose custom headers and panel children. Retained C, Python, JS/TS, Go and Rust can poll typed aggregate expansion with owner and input evidence. Python, JS/TS and Rust expose on_disclosure_change on the owner. Go uses OnDisclosureChange.

**Usage:** Submit stable item IDs and caller-owned expansion each frame. Use the presenter for shared sizes, responsive width and SVG indicators. Set joined for one outer card and use appearance for inherited titles, trigger boxes and divider styles. Use the title-states presenter for optional hover, keyboard-focus and press title layers. Retained C and the language builders copy title states through a separately probed setter. Retain motion through end_frame. Retained C and the language builders copy heading layers and divider styles through optional setters and deliver queued change records. Retained C can resize all triggers with cui_bridge_set_design_size and set their individual cursors with cui_bridge_set_control_cursor_v1. Built-in titles inherit scoped typography. Explicit named sizes, heading tokens and row boxes retain precedence.

API: `cui_accordion`. [Public header](../include/cui/cui_disclosure.h); [guide](DISCLOSURE.md); [retained C](BRIDGE_COMPONENTS.md#style-retained-accordion-and-collapsible-from-c).

Additional event includes: `cui/cui_disclosure_events.h`.

## AlertDialog

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Immediate C retains surface, layout and child data through end_frame and borrows the frame token during the active callback. The retained bridge owns copied options and child handles.

**Interaction:** In immediate C, cui_surface_decision_fn can veto close and cui_surface_closed_fn observes closure. Retained Footer actions queue a Button click followed by the owner close result. Retained close retires child choice, menu, DatePicker, DateTimePicker, palette ColorPicker, Popover, HoverCard and Tooltip panels without changing applied values or enqueuing child dismissal events. Linux AT-SPI ScrollTo reveals mounted controls in the scrolling composed Body and preserves focus.

**Usage:** Retain surface and layout, then use cui_dialog_compose_v1 or its Base counterpart for six independent slots and current-frame sizing. Tab and Shift+Tab reveal newly focused Body controls while the Footer stays fixed. A C host can use cui_queue_accessibility_scroll_into_view_v1 for an explicit reveal. Alternatively register the styled composition with cui_root_dialog_open_composed_v1 and let Root submit it. Keep storage through end_frame and through mounted ownership. For retained C, configure the owner with cui_bridge_dialog_configure_v1, create containers with cui_bridge_dialog_slot_create_v1, and assign typed Footer actions with cui_bridge_dialog_set_action_v1. Use cui_bridge_set_responsive_panes_v1 on a named Body to stack its child layouts at the current dialog width. Closing the retained surface also retires nested confirmations in Command slots and child choice popups while preserving their values. Use cui_dialog_refinement_v2 for backdrop paint and cui_bridge_dialog_set_backdrop_v1 for retained C. Use cui_bridge_dialog_set_style_v1 for copied panel and slot refinements. The conditional POPUP shadow target uses the shared retained shadow API. Named slots and typed Footer actions are available in the five retained language builders. Retained C can observe copied named action activations with cui_bridge_poll_value_notification_v1. Python uses poll_dialog_action_notifications_v1. JavaScript, TypeScript and Rust use poll_dialog_action_notification_v1. Go uses PollDialogActionNotificationV1. Retained C can also request known built-in dismissal causes through CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1. Python uses poll_dialog_notifications_v1 for built-in causes. JavaScript, TypeScript and Rust use poll_dialog_notification_v1. Go uses PollDialogNotificationV1. Python, JavaScript, TypeScript and Rust offer on_dialog_action on named Footer Buttons and on_close_notification on the owner for typed post-step dispatch. Go offers OnDialogAction and OnCloseNotification for equivalent dispatch. In retained C, guard dismissal with CUI_BRIDGE_DIALOG_DISMISS_REQUESTS_V1, poll requests with cui_bridge_poll_collection_notification_v2 and schedule an explicit result with cui_bridge_dialog_close_v1. The five language builders omit that policy. Set a Draw V2 palette on a named Button with cui_dialog_action_surface_v2 in immediate C or cui_bridge_button_set_background_v1 in retained C. Built-in Title and Description inherit box typography. Explicit slot size or ink wins; fallback text clears Close and wraps before AUTO height placement. Native window modal services remain open. Removing a focused open retained AlertDialog restores its eligible surviving opener without a Close event.

API: `cui_queue_accessibility_scroll_into_view_v1`, `cui_surface_init`, `cui_alert_dialog`, `cui_surface_take_result`. [Public header](../include/cui/cui_surface.h); [guide](SURFACES.md).

Additional event includes: `cui/cui_surface_events.h`.

Additive C six-slot Base/Styled route: `cui/cui_dialog_composition.h` and
`cui/cui_dialog_composition_styled.h`; [composition guide](DIALOG_COMPOSITION.md).

## Alert

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller optionally retains a bool visible flag referenced by cui_alert_options.visible.

**Interaction:** Returns dismissal; writes supplied visibility.

**Usage:** Submit the current title/message and visibility; handle dismissal in the returned event branch. Retained C selects theme severity with cui_bridge_set_severity_v1 and targets the painted frame with ROOT or MAIN. The built-in title, message and severity caption inherit scoped typography. Theme severity supplies their foreground. The Alert reserves its wrapped height alongside a filling viewport in a definite Column.

API: `cui_alert`. [Public header](../include/cui/cui_content.h); [guide](CONTENT.md).

Direct C `cui_alert_events` and `cui_alert_dismiss_fn` observe the completed built-in dismissal after the legacy visibility write. See [dismissal timing and ownership](ALERT_EVENTS.md). [Retained severity guide](ALERT_BUBBLE_GUIDE.md#choose-severity-in-retained-c).

## Attachment

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Immediate C callers retain cui_attachment_state and own resource lifetime. The retained C bridge owns slots and child handles. The application owns file operations and lifecycle state.

**Interaction:** Immediate C reports actions and can call typed observers. Retained C and the Python, JavaScript, TypeScript, Go and Rust builders opt into Open, Remove and Retry through the shared queue. All five language builders can register an Attachment action handler for post-step dispatch. Manual component polling remains available in all five builders. In retained C and all five language builders, slot children keep ordinary control events.

**Usage:** Submit transfer status and progress. Handle removal and retry in action callbacks. Use cui_attachment_with_metadata for one-line grapheme ellipsis, full labels and inherited typography in immediate C. Stacked cards anchor custom actions to the current card bounds. The gallery's Custom slots mode copies an immediate C example using media_content, media_overlay, CUI_ATTACHMENT_CUSTOM and actions. Retained C and the Python, JavaScript, TypeScript, Go and Rust builders can copy layout and text options and a decoded RGBA8 preview through separate bridge capabilities. Retained progress is a fraction in [0,1]. Retained C can create preview fallback, overlay, metadata and action containers using cui_bridge_attachment_slot_create_v1. Python, JavaScript and TypeScript expose attachment_slot. Go uses AttachmentSlot. Rust uses App::create_attachment_slot. Each binding probes the provider independently.

API: `cui_attachment`, `cui_attachment_with_metadata`. [Public header](../include/cui/cui_media.h) · [Attachment guide](MEDIA.md#fit-file-names-and-descriptions).

The typed action observers are `cui_attachment_events` and
`cui_attachment_events_with_metadata`. [Action timing and ownership](ATTACHMENT_EVENTS.md).

## Avatar

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller retains name, borrowed RGBA pixels, bounded circular cache and destination storage through rendering. Optional typed placeholder state and mask versions also survive draw completion; named SVG uses the context cache. Metrics and palettes are copied values.

**Interaction:** Interactive avatars return activation; interactive stacks return the selected index or SIZE_MAX. Application opens the selected profile.

**Usage:** Initialize a circular image cache once; submit borrowed image pixels with a revision. Missing/invalid images fall back to initials; stacks use stable application keys. Opt into shared design sizes, deterministic identity palettes or anonymous SVG placeholders without changing legacy defaults. In retained C the Avatar diameter contributes to a media header beside a filling viewport.

API: `cui_avatar`, `cui_avatar_ex`, `cui_avatar_stack`, `cui_avatar_image_init`, `cui_avatar_image_prepare`, `cui_avatar_measure`, `cui_avatar_identity`. [Public header](../include/cui/cui_content.h); [content guide](CONTENT.md); [profile images and conversations](AVATAR_MESSAGE_EXAMPLES.md); [Avatar styling from Python, JS/TS, Go and Rust](AVATAR_STYLE_BINDINGS.md). Direct C observers: `cui_avatar_events`, `cui_avatar_stack_events`; callbacks `cui_component_activation_fn`, `cui_avatar_stack_activation_fn`. See [activation guide](AVATAR_EVENTS.md).

## Badge

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller owns counts, options, child state and configured Icon state. Content is synchronous; Icon masks outlive rendering. Style/constraints are borrowed during submission.

**Interaction:** Child controls return their own actions; corner indicators provide nonfocusable status semantics.

**Usage:** Use cui_badge_ex for count, dot or named-icon composition around buttons or avatars. Nest Badge calls for independent corner indicators. Use cui_badge_with_icon with caller-owned Icon state/options for configured artwork and handle icon_error independently of the frame result. Standalone Badge pills inherit box typography and retain their theme color. A definite retained Row uses their current intrinsic widths to size growing siblings. A standalone retained Badge reserves its current label height and insets beside a filling viewport in a definite Column.

API: `cui_badge_defaults`, `cui_badge_ex`, `cui_badge_with_icon`, `cui_badge_icon_content`, `cui_badge_result`, `cui_badge`. Callback: `cui_button_content_fn`. [Public header](../include/cui/cui_components.h); [guide](BADGE.md), [guide](COMPONENTS.md).

Retained C apps can create a configured Badge node around ordinary retained
children. [Bridge header](../include/cui/cui_bridge.h), [retained guide](BRIDGE_BADGE.md).

Use `cui_badge_label_sized` for a standalone sized pill. Set a [shared size](DESIGN_SIZES.md#retained-c-controls) with `cui_bridge_set_design_size` in retained C.

## Bubble

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller owns child data and any per-Bubble reaction measurement state.

**Interaction:** Child controls handle their own events.

**Usage:** Begin the surface, compose child controls, then end it in the same frame. Retained C selects theme severity with cui_bridge_set_severity_v1. ROOT and MAIN target only the visible bubble surface. The convenience presenter wraps its built-in message with scoped typography and severity ink.

API: `cui_bubble`, `cui_begin_bubble`, `cui_end_bubble`. [Public header](../include/cui/cui_content.h) · [Guide](CONTENT.md) · [Retained severity guide](ALERT_BUBBLE_GUIDE.md#choose-severity-in-retained-c).

## Button

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller owns immediate Button options. Style callbacks are borrowed through submission. Shadow lists contain up to eight copied layers. V2 state backgrounds are copied before activation callbacks. Retained C and all five language builders optionally copy per-phase paint until replacement, clear or removal.

**Interaction:** Returns true on activation; invoke the application action in that branch.

**Usage:** For Save, call save_document only when cui_button returns true. Use cui_button_surface_focus_ex or cui_button_group_surface_ex in immediate C for state-dependent shadows and paint. Use cui_button_surface_ex_v2 for standalone Buttons and cui_button_group_surface_ex_v2 for joined segments with solid or gradient state fills in Draw V2 frames. V1 frames use the ordinary resolved fill. Use cui_button_group_wrap_ex in immediate C for joined rows and cui_bridge_button_group_set_shell_v1 in retained C for wrapping and independent shell paint. A standalone Button or wrapping group in a definite Column reserves its current height beside a filling viewport. Use cui_bridge_button_set_paint_v1, Python/JavaScript/TypeScript/Rust button_paint or Go ButtonPaint or SetButtonPaint to copy a phase onto a retained Button, a joined child or a named Dialog/Notification action. Retained C and all five language builders join action Buttons or own single or multiple selection. Each changed activation queues a child Click followed by a copied selection Change. Retained C can apply group-wide segment sizing, variant and phase paint with per-child paint refinements. Use the shared design-size and cursor setters on ButtonGroup. An explicit Button cursor wins over the group. On Draw V2, retained C can copy solid or gradient fills for each Button phase or share phases across joined segments. Apply cui_set_text_defaults_v2 or cui_bridge_set_text_defaults_v2 to an enclosing container for built-in Button label typography. Variant foregrounds and explicit size options keep precedence. Set CUI_BRIDGE_SIZE_INHERIT to use the retained scope's font size. A direct C Button can set toggle_semantics and toggled for pressed state. Retained single and multiple selection Button groups publish pressed state automatically.

Choose keyboard focus paint with `cui_button_focus_ex` for a Button,
`cui_button_group_focus_ex` for a joined group, or
`cui_bridge_set_button_focus_v1` for a retained Button. Use
`cui_button_styled_focus_ex` or `cui_button_surface_focus_ex` to combine the mode
with style callbacks. Add direct Button children before setting the retained
group's mode and selection.

[Wrapped ButtonGroup](BUTTON_GROUP.md#wrap-a-group-inside-its-container)

The `content` callback composes the Button's children.

API: `cui_button`, `cui_button_ex`. [Public header](../include/cui/cui_components.h); [guide](BUTTON.md).

Opt-in styling: `cui_button_styled_ex`, `cui_button_styled_paint`,
`cui_button_surface_ex`, `cui_button_surface_paint_only`. Include
[`cui/cui_button_styles.h`](../include/cui/cui_button_styles.h) explicitly; see
[style phases, ownership and rejection](BUTTON_STYLES.md). These additive surface
APIs are post-alpha.3 development APIs; published alpha.3 packages lack them.

`cui_button_group_surface_ex` applies the same phases to individual joined
children, with a workspace that exposes each child's rejection bits.
Retained C uses `cui_bridge_button_set_paint_v1` to copy a phase onto a Button,
including joined members and named actions. Python, JavaScript, TypeScript and
Rust offer the same copied phases through `button_paint`. Go uses
`ButtonPaint` or `SetButtonPaint`.
[Segment styles](BUTTON_GROUP.md#style-each-segment) ·
[Python, JavaScript and TypeScript](BUTTON_STYLES.md#configure-copied-paint-in-python-javascript-and-typescript) ·
[Go and Rust](BUTTON_STYLES.md#configure-copied-paint-in-go-or-rust)

## Checkbox

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller retains bool or cui_check_state value; context owns focus.

**Interaction:** Returns true when the caller-owned value changes.

**Usage:** Pass the current value by pointer and persist preferences in the change branch. Use on_boolean_change in Python, JavaScript, TypeScript and Rust, or OnBooleanChange in Go, for an applied bool after the frame. Retained C can override the pointer cursor between frames. Set Draw V2 indicator fills with cui_checkbox_ex_v2 or cui_checkbox_events_v2 in immediate C and cui_bridge_checkbox_set_background_v1 in retained C. Built-in labels inherit box typography while keeping their state colors and indicator size. A definite retained Row uses the control’s current width to size growing siblings. Its wrapped label contributes height beside a filling viewport in a definite Column or Form.

[Retained boolean callbacks](BRIDGE_NOTIFICATIONS.md#handle-applied-boolean-changes-in-python).

API: `cui_checkbox`, `cui_checkbox_ex`. [Public header](../include/cui/cui_components.h); [guide](CONTROLS.md).

In retained C, set a shared size with `cui_bridge_set_design_size`. [Design sizes](DESIGN_SIZES.md#build-a-form-with-an-adjustable-size)

## Clipboard

**Composition:** immediate frame submission. **Scope:** immediate and retained copy controls with a portable host interface.

**State:** Immediate C holds one zeroed state per control. A deferred provider owns its request bytes and resolves the matching ticket on the UI thread. Retained C owns a copy of the configured value.

**Interaction:** Accepted pointer, keyboard and accessibility activation read the current value. Success briefly displays a checkmark. Retained C can poll typed COMMIT or LIFECYCLE records with the copy outcome and byte count.

**Usage:** Register the platform clipboard and submit cui_clipboard with fixed or dynamic text. Use cui_base_clipboard for custom children. In retained C, create a Clipboard node and set the value with cui_bridge_clipboard_set_value_v1. A Clipboard beside a filling viewport reserves its trigger height in a definite Column. Dedicated binding wrappers remain open.

API: `cui_base_clipboard`, `cui_clipboard`, `cui_clipboard_complete`, `cui_clipboard_cancel`, `cui_set_edit_clipboard`, `cui_sdl3_clipboard_interface`, `cui_bridge_clipboard_set_value_v1`, `cui_bridge_clipboard_set_capture_v1`, `cui_bridge_poll_collection_notification_v2`. [Immediate C header](../include/cui/cui_clipboard.h) · [Retained C header](../include/cui/cui_bridge.h) · [Clipboard guide](CLIPBOARD.md)

## Collapsible

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains bool expansion values and optional per-panel cui_disclosure_motion arrays.

**Interaction:** Immediate C can observe each expansion write and compose custom headers and panel children. Retained C, Python, JS/TS, Go and Rust can poll typed aggregate expansion with owner and input evidence. Python, JS/TS and Rust expose on_disclosure_change on the owner. Go uses OnDisclosureChange.

**Usage:** Submit a stable ID and caller-owned expansion each frame. Use the presenter for shared sizes, responsive width, SVG indicators and trigger feedback. Pass appearance for responsive title typography and state-specific boxes. Use the title-states presenter for optional hover, keyboard-focus and press title layers. Retained C and the language builders copy title states through a separately probed setter. Retain motion through end_frame. Retained C and the language builders copy heading layers through optional setters and deliver queued change records. Retained C can resize the trigger with cui_bridge_set_design_size and set its cursor with cui_bridge_set_control_cursor_v1. Built-in titles inherit scoped typography. Explicit named sizes, heading tokens and row boxes retain precedence.

API: `cui_collapsible`, `cui_collapsible_ex`. [Public header](../include/cui/cui_disclosure.h); [guide](DISCLOSURE.md); [retained C](BRIDGE_COMPONENTS.md#style-retained-accordion-and-collapsible-from-c).

Additional event includes: `cui/cui_disclosure_events.h`.

## DropdownButton

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains menu tree state and menu entries; style descriptors copy at entry, while pure style callbacks and userdata are synchronously borrowed. Metadata descriptors copy at entry; custom name bytes remain borrowed and immutable through submission, then Core retains frame copies.

**Interaction:** cui_dropdown_button_result separates main activation from menu interaction; styled entries preserve the same Base/events reduction and legacy callback mutations. Metadata names/order apply before existing callbacks; skip-tab does not suppress pointer/AT eligibility. Retained C and all five language builders can poll for typed Item activation beside the primary click. All five language builders can dispatch typed Item commands with a legacy Change fallback.

**Usage:** Use independent optional metadata for UTF-8 accessible names, signed tab ordering and skip-tab. NULL/zero preserves legacy behavior. Checked/value matches the existing Button convention; optional toggled presence and language-builder facades remain gaps. Repeated Escape preserves the menu. Root dismissal honors the overlay setting. The primary label and built-in adornments share box typography. Named design sizes keep their font size. An ordinary retained Row reserves the styled split width before growing siblings wrap. Retained C styles the control box and popup independently in standard layouts, supported surface bodies and Item panels. Set a cursor on the trigger or its individual Items with cui_bridge_set_control_cursor_v1. In immediate C, toggle_semantics gives the primary Button action a pressed value while the menu trigger retains popup semantics. A retained DropdownButton reserves the split trigger height beside a filling viewport.

[Cursor guide](CHOICE.md#set-cursors-on-triggers-and-items).

API: `cui_dropdown_button`, `cui_dropdown_button_events`,
`cui_dropdown_button_styled_ex`, `cui_dropdown_button_styled_events`,
`cui_dropdown_button_with_metadata_ex`, `cui_dropdown_button_with_metadata_events`.
[Legacy header](../include/cui/cui_choice.h);
[paint header](../include/cui/cui_dropdown_button_styles.h);
[paint guide](DROPDOWN_BUTTON_STYLES.md).

Set a [shared size](DESIGN_SIZES.md#retained-c-controls) with `cui_bridge_set_design_size` in retained C.

## Empty

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller owns title and description.

**Interaction:** Borrowed content callbacks can submit buttons and handle their activation events.

**Usage:** Compose optional media, title, description, content and appended children. Child callbacks submit ordinary native controls. Use box-scoped text defaults for plain Empty and default composed slots. Composed literal slots align each wrapped line using their box alignment. A complete slot style supplies its own typography. The plain retained Empty uses width -1 to fill a definite Column or share a definite Row. The workspace uses its wrapped height on the resize frame.

The C API includes `cui_empty`, `cui_empty_ex`, `cui_empty_default_style` and `cui_set_text_defaults_v2`. [Public header](../include/cui/cui_content.h) · [Content guide](CONTENT.md) · [Empty guide](EMPTY.md)

## Focus Trap

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_overlay with modal=true; context retains focus routing/restoration.

**Interaction:** Overlay update handles dismissal/focus; child controls return their own events.

**Usage:** Open a modal overlay, submit children inside its active scope and close via application actions. Use cui_begin_focus_scope_v1 with a passing Escape policy for a custom structural scope.

API: `cui_overlay_init`, `cui_overlay_begin`, `cui_overlay_end`. [Public header](../include/cui/cui_overlay.h); [guide](OVERLAYS.md).

## GroupBox

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller owns title and child data; no group model.

**Interaction:** Child controls handle their own events.

**Usage:** Pair begin/end around application-composed children. The title inherits the enclosing typography and foreground. In a definite retained Row, a fixed-width GroupBox or one with measurable children reserves its current width before adjacent growing panes wrap. Retained C uses ROOT or MAIN to style the frame independently of its children. In a definite retained Column, its wrapped heading and measurable children also reserve the current height.

API: `cui_begin_group_box`, `cui_end_group_box`. [Public header](../include/cui/cui_content.h); [guide](CONTENT.md).

## HoverCard

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_hover_state for delay/open lifecycle. Retained C owns the model and copies optional configuration.

**Interaction:** Hover, focus and escape update the open model. Optional synchronous observers report aggregate open-state transitions, independently of composition admission or actual visibility. Retained C queues Change for ordinary open-model transitions and routes child clicks through the usual event queue. Withdrawing the card on parent surface close clears its state silently.

**Usage:** Submit the trigger first. Zero height fits wrapped children within the viewport and requests a follow-up when the fitted height changes. A positive height sets a fixed panel size, capped to the inner viewport in anchor mode. content_revision is an optional placement refresh. With event facades, inspect changed separately from control_result; end HoverCard only when control_result is true. Handlers are borrowed for the call and are not retained across delay or omission. Explicit TAP_TOGGLE accepts the submitted trigger result. LEGACY uses conservative outside taps and a retained contact workspace; RAW_PRIMARY uses unconsumed primary releases outside previous valid content bounds, with no matching down or movement threshold. Raw mode needs no contact. Accepted activation uses entry-open after release; disabled/Escape/placement retain precedence. Use cui_begin_hover_card_present_v1 for themed, bare or refined panels with shared popup styling. Set anchored and choose one of eight panel anchors to clamp placement within the viewport without flipping. Movement and omission discovered at layout request a follow-up. For focusable children in immediate C, pair cui_begin_hover_card_focus_v1 with cui_end_hover_card_focus_v1 after admission. The non-modal scope preserves ordinary Tab order and restores an eligible trigger if the card closes with focus inside. For nested Escape ownership, use cui_begin_hover_card_routed_focus_v1 with the same end function, or add CUI_BRIDGE_HOVER_CARD_ROUTED_ESCAPE_V1 to the retained focus-scope flags. In retained C, use cui_bridge_set_anchor and cui_bridge_hover_card_configure_v1 for positioning, delay, styling and focus scope. Use a Button anchor for opt-in tap toggle with conservative or raw outside dismissal. The toggle follows accepted Button activation independently of the event queue. Removing a retained scoped HoverCard returns focus to its eligible surviving trigger when the card owned focus.

API: `cui_begin_hover_card`, `cui_end_hover_card`, `cui_begin_hover_card_present_v1`, `cui_begin_hover_card_focus_v1`, `cui_begin_hover_card_routed_focus_v1`, `cui_end_hover_card_focus_v1`. [Public header](../include/cui/cui_content.h) · [Panel guide](HOVER_CARD_EXTENDED.md) · [Event guide](HOVER_EVENTS.md).

Retained C: `cui_bridge_set_anchor`, `cui_bridge_hover_card_configure_v1`. [Bridge header](../include/cui/cui_bridge.h) · [Retained example](../bindings/bridge/examples/hover_card.c).

Event API: `cui_hover_update_events`, `cui_begin_hover_card_events`.

## Icon

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_icon_state for custom SVG/resource preparation; named helper uses context resources.

**Interaction:** cui_icon_loader_fn resolves SVG resources; no click callback.

**Usage:** Initialize custom icon state, load data/name/path, submit each frame and destroy prepared resources after use. Share size and solid tint through immediate box defaults or a retained Row or Column. Retained C sizes plain and configured Icon nodes with cui_bridge_set_design_size. The resolved box contributes to a media header beside a filling viewport in retained C.

API: `cui_icon`, `cui_icon_named`, `cui_icon_state_init`, `cui_icon_state_destroy`. [Public header](../include/cui/cui_icon.h), [guide](ICON.md).

Retained apps can share a copied SVG resource and configure each Icon node
independently. [Bridge public header](../include/cui/cui_bridge.h),
[retained presentation guide](BRIDGE_ICON_PRESENTATION.md).

## Image

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_image_state and owns loader/resource backing storage.

**Interaction:** cui_image_loader_fn resolves resources; cui_image_result reports load status, not a click event.

**Usage:** Submit a source and loader each frame; retain loaded frame resources for their documented paint lifetime. In retained C set a fixed Image height to keep a filling viewport steady when pixels arrive.

API: `cui_image`. [Public header](../include/cui/cui_media.h); [guide](MEDIA.md).

## Kbd

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller owns keymap, shortcut text and optional formatting buffer.

**Interaction:** Presentation only; shortcut dispatch belongs to the application.

**Usage:** Submit typed single-stroke hints with Unicode first-scalar uppercase or supply a literal. Read the first stroke of a resolved host binding in C. Plain typed hints inherit scoped typography and solid color in immediate and retained C. Style a keycap's width, wrapping, typography and text paint in immediate C or through the optional retained API. A retained shortcut hint reserves its current text height and insets beside a filling viewport in a definite Column.

API: `cui_kbd`, `cui_kbd_format`, `cui_kbd_ex`, `cui_kbd_format_stroke`, `cui_kbd_styled`, `cui_kbd_label_styled`, `cui_set_text_defaults_v2`. [Public header](../include/cui/cui_content.h) · [Typed hints](../include/cui/cui_kbd.h) · [Guide](KBD.md)

## Label

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller owns label text.

**Interaction:** Optional semantic control association; presentation has no action callback.

**Usage:** Compose secondary text, Unicode highlights and private scalar masking with cui_label_options. Both immediate Label routes and retained C Label inherit scoped typography. Use cui_bridge_set_text_defaults_v2 on a retained Row or Column and cui_bridge_register_font_face_v1 to load SDL faces. Immediate native C and retained SDL C can register fixed instances of a variable font for width, weight and other supported axes. Both APIs can select an explicit collection face or named instance. The native C font provider can register a whole set of named weights with shared axes in one transaction. Label and Icon can share size and solid color. Native C and retained SDL apps can opt into missing-glyph placeholders with bidi text. Use cui_text_paragraph to select word wrapping, explicit breaks, or wrapping anywhere at grapheme or shaped-cluster boundaries. Word wrapping remeasures a moved word and splits it at a safe boundary if it still exceeds the width. Use cui_bridge_label_configure_layout_v1 for these policies in retained C, with per-line alignment and optional clipping on growing or fixed widths. Content-sized parents reserve all visual paragraph rows before positioning following controls. Ordinary and paragraph Labels in a definite Column reserve their wrapped height before a sibling fills the remainder. Fitting and growing Labels need a definite positive inner width. Use Start or End to align to each paragraph's reading direction. A measured action Row also reserves its current Label height beside Buttons or Inputs before the parent Column fills its viewport. Plain and configured fitting Labels share the space left by Buttons, nonwrapping ButtonGroups, Clipboard triggers, Input, InputGroup, NumberInput, Select, Combobox, Menu, DropdownButton and measurable status items. Short Labels keep their natural widths. Plain Labels preserve their longest word when the remaining width is shared. The Row uses the tallest wrapped height to size a filling viewport in the same frame. A fitting Column of plain or wrapping Labels can also shrink as a text block beside these actions, so a title and subtitle reflow together. Use cui_text_ellipsis_v2 or retained C CUI_BRIDGE_LABEL_ELLIPSIS_V1 for a one-line preview that keeps the full accessible name. Alignment and the marker follow the first paragraph's reading direction, including when U+2028 starts another visual line. Use cui_text_clamp or cui_bridge_label_configure_layout_v2 to limit wrapped Label lines at a definite width. Use cui_bridge_label_set_text_gradient_v1 for copied linear glyph paint with a block or per-line anchor. Software, SDL_Renderer, SDL_GPU, Sokol GLCORE and browser Canvas support linear glyph paint. Sokol and SDL_GPU use physical glyph rasterization at uniform densities up to 16× and support cluster letter spacing with native Bidi enabled. SDL_GPU shares its coverage atlas across solid and gradient text.

API: `cui_label`, `cui_label_source`, `cui_label_prepare`, `cui_text_ellipsis_v2`, `cui_text_clamp`, `cui_set_text_defaults_v2`, `cui_bridge_set_text_defaults_v2`, `cui_bridge_register_font_face_v1`, `cui_bridge_label_configure_layout_v1`, `cui_bridge_label_configure_layout_v2`, `cui_bridge_label_set_text_gradient_v1`. [Public header](../include/cui/cui_components.h) · [Retained C header](../include/cui/cui_bridge.h) · [Label guide](LABEL.md) · [Typography](TYPOGRAPHY.md)

## Marker

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_marker_state and child descriptors; owns animation time.

**Interaction:** cui_status_render_fn paints rich content; no action callback.

**Usage:** Supply elapsed time and loading status. Typed text uses box typography, and callbacks receive the resolved font size, tint and opacity. A standalone retained Marker reserves width or height beside a growing document in a definite Row or Column.

API: `cui_marker`. [Public header](../include/cui/cui_status.h); [guide](STATUS_COMPONENTS.md).

## Message

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller owns message data and slot content.

**Interaction:** cui_message_render_fn composes slots; action controls inside slots supply events.

**Usage:** Submit body and slot options each frame. In retained C, create named slots with cui_bridge_message_slot_create_v1 and mount ordinary children for rich content and actions. Set typography on a containing box for built-in slot measurement and paint. Pass the current pane width each frame to wrap the body and move the footer together. A fixed or default-height MessageScroller in a definite retained preview Row reserves height beside a filling document on the resize step.

API: `cui_message`, `cui_bridge_message_slot_create_v1`, `cui_bridge_message_set_style_v1`. [Immediate header](../include/cui/cui_message.h), [retained header](../include/cui/cui_bridge.h), [guide](MESSAGE.md).

## MessageScroller

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains allocated cui_message_scroller_state and message data; destroy model after use.

**Interaction:** Row render callbacks compose visible messages. The immediate C handler observes final double offset and following policy after composition. Retained C can opt into a copied Change with independent offset and following flags on the shared queue. Styled immediate and retained C support ScrollTo on mounted semantic descendants with hidden or visible scrollbars. Nested conversations pass blocked wheel and touch deltas to an eligible parent, including within one frame.

**Usage:** Retain state and records through frame completion. Use cui_message_scroller_events for aggregate applied notifications. In retained C, enable anchor edits before first submission to insert, remove, move or replace ranges by handle while preserving the reader position during edits. Use cui_message_scroller_with_jump_style or cui_bridge_message_scroller_configure_jump_v1 to style the existing jump Button. Set its visible text and accessible name independently. Retained MessageScroller measures mounted rows in the current frame when width or typography changes and preserves the tail or reading row within the new scroll limits. A single filling MessageScroller in a definite Column also fits above a trailing auto-growing Textarea.

API: `cui_message_scroller_create`, `cui_message_scroller_destroy`, `cui_message_scroller`, `cui_base_message_scroller_events`, `cui_message_scroller_events`, `cui_message_scroller_with_jump_style`, `cui_message_scroller_events_with_jump_style`. [Public header](../include/cui/cui_message.h); [guide](MESSAGE.md).

Additional event includes: `cui/cui_message_events.h`; [observer guide](MESSAGE_EVENTS.md).

Retained history edits use `cui_bridge_message_scroller_enable_anchor_edits_v1`, `cui_bridge_message_scroller_insert_row_v1`, `cui_bridge_message_scroller_move_row_v1`, `cui_bridge_message_scroller_splice_rows_v1` and `cui_bridge_message_scroller_scroll_to_v1`. Immediate C moves use `cui_message_scroller_move_before`. [Anchor guide](MESSAGE.md#preserve-the-readers-position-when-editing-history)

## Notification

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_notification_state, entry storage, notification content/user pointers and host binding.

**Interaction:** cui_notification_callback handles legacy click, close and action. cui_notification_activation_fn receives copied built-in or host response activations. cui_notification_close_fn receives copied completed in-app close records with the exact logical ID and cause. cui_notification_send_fn delegates system delivery to the host.

**Usage:** Push on an application event, render the stack once after content and honor its wake deadline. Use cui_notifications_responsive for a wrapped card with Close available before hover. Use cui_notifications_with_events to observe accepted controls and completed closes, cui_notification_update_observe for a drawing-free manager, and cui_notification_system_click_observe for recognized host responses. Retained C composes Body and Actions with cui_bridge_notification_slot_create_v1. Probe and call cui_bridge_notification_slot_supports_kind_v1 for eligible descendants such as Alert, GroupBox, Collapsible, Rating, Menu, DropdownButton, Select, Combobox, DatePicker, DateTimePicker, ColorPicker, Radio and RadioGroup. Date pickers use existing value and popup events, with a nonmodal calendar clear of Close and optional Clear. The retained ColorPicker offers inline HSV or a nonmodal palette that preserves outside input and focus. Menu and DropdownButton Items use ordinary typed commands. A DropdownButton's primary half posts Click. Select and Combobox retain their selection and query events. Set a RadioGroup's accessible name with cui_bridge_set_text and read its selected Item handle from a selection event. Use cui_bridge_radio_item_set_content_v1 for passive decorations inside an option. Python, JavaScript and TypeScript use notification_slot and supports_notification_slot_kind with a compatible provider. Go uses NotificationSlot and SupportsNotificationSlotChild. Rust uses create_notification_slot and supports_notification_slot_kind with an ordinary Kind. Slot controls keep their ordinary events and styling. The single Button action and optional timer remain available. In retained C, poll the wide collection queue for card activation and explicit or timeout completion. Enable an independent Close-control activation with cui_bridge_notification_set_close_activation_v1. Retained C and all five language builders can query Notification MAIN and set a copied CARD shadow without changing the slot styles. Retained C can set the card fill, border and corners with cui_bridge_notification_set_card_style_v1. Python, JavaScript, TypeScript, Go and Rust expose typed card style options. Retained C and all five language builders also style the Close button independently. Retained C can apply Draw V2 solid or gradient phase fills to a named action Button. Retained C can fit an InputGroup in either slot. Use the existing capability query and direct Item addons. Enter can deliver the ordinary copied Submit and Save Click targets the Item. The draft survives closing the card. A C SliderModel in either slot uses the existing request queue and whole-value acceptance. Retained C also admits a scrollable TextView that fits either slot and keeps its selection across dismissal. The slot-kind query reports this support. NumberInput fits either named slot and keeps its draft across dismissal. Use its ordinary scalar Change event.

API: `cui_notification_init`, `cui_notification_push`, `cui_notifications`, `cui_notifications_responsive`, `cui_notifications_with_events` and `cui_notification_update_observe`. [Public header](../include/cui/cui_status.h); [guide](STATUS_COMPONENTS.md).

Retained slot APIs include `cui_bridge_notification_slot_create_v1` and `cui_bridge_notification_slot_supports_kind_v1`. [Bridge header](../include/cui/cui_bridge.h). [Composition guide](NOTIFICATION_COMPOSITION.md).

## Pagination

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller retains size_t page.

**Interaction:** Returns the page-change result and optionally notifies a synchronous aggregate observer.

**Usage:** Use cui_pagination_ex with cui_pagination_options for named or custom control heights, responsive rows, a numbered window with optional jump menus, localized labels, hover hints for chevrons and themed button states. Extended styled and retained C Pagination measure visible labels with scoped typography before wrapping; named and custom sizes retain their font-size precedence. Use on_scalar_change in Python, JavaScript, TypeScript and Rust or OnScalarChange in Go for the applied numeric value after step.

API methods include `cui_pagination`, `cui_pagination_ex` and `cui_pagination_events_ex`. For a retained C node, use `cui_bridge_pagination_configure_v1`, `cui_bridge_pagination_set_custom_size` and the scalar event queue. [Public header](../include/cui/cui_numeric.h) · [frame guide](NUMERIC.md#pagination) · [retained C guide](BRIDGE_COMPONENTS.md#configure-a-retained-pager-from-c) · [Python results pager](BINDING_BUILDERS.md#configure-pagination-from-python) · [JS/TS results pager](BINDING_BUILDERS.md#configure-pagination-from-javascript-and-typescript) · [Go results pager](GO_BUILDERS.md#configure-pagination-from-go) · [Rust results pager](RUST_BUILDERS.md#configure-pagination-from-rust).

Additional event includes: `cui/cui_numeric_selection_events.h`.

## Progress

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller owns the target fraction, host clock and optional zero-initialized cui_progress_motion.

**Interaction:** Presentation only; the extended return reports whether another animation frame is needed.

**Usage:** Submit the controlled fraction each frame. Use cui_progress_defaults for the loading cycle and retain motion state for smooth value changes. Use cui_progress_ex_v2 for independent linear track and fill brushes. Retained C has copied brushes and shadows for TRACK and FILL, named sizes and opt-in motion. Set retained visual width to -1 to fill a definite allocation, or use explicit dimensions. A linear Progress reserves its track height beside a filling viewport in a definite Column. Fill shadows follow the visible segment inside the track clip. Circles need caller-owned pixel storage retained through rendering.

API: `cui_progress_defaults`, `cui_progress`, `cui_progress_ex`, `cui_progress_ex_v2`, `cui_progress_part_id`, `cui_progress_circle_defaults`, `cui_progress_circle`. [Public header](../include/cui/cui_components.h); [guide](PROGRESS.md).

## Radio

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Keep one selected ID and cui_radio_group_state per group. A controlled standalone radio takes an owner-held bool. The legacy standalone API uses a shared integer. For animated marks, keep zero-initialized cui_radio_group_motion per group or cui_radio_motion per standalone option. For a tooltip, keep one zero-initialized cui_radio_tooltip_state per option in immediate C. The retained C bridge owns its option tooltip state and copies the hint. The group style presenter borrows a reusable caller-owned background workspace through each call.

**Interaction:** cui_radio_group resolves controlled callback requests before painting and provides arrow/Home/End navigation with one Tab stop. cui_radio_events sends select-only boolean requests for unchecked options. Legacy standalone functions return true when selection changes. Optional signed tab ordering in immediate C and the retained C bridge keeps the group as one stop.

**Usage:** Submit stable unique item IDs. With cui_radio_events, update the bool in the handler and request a frame to show the change. Use cui_radio_group_present or cui_radio_present with motion storage, and schedule its next frame on the host clock. Use cui_radio_group_present_with_content to add descriptions and decorative label content to grouped options. Attach optional tooltips to the standalone presentation or the group item content descriptor. In retained C, use cui_bridge_radio_set_tooltip_v1 with a Radio or direct RadioGroup Item. Use cui_bridge_radio_set_tab_index_v1 on a retained Radio or RadioGroup. Use cui_bridge_radio_set_paint_v1 to set copied layers on a retained Radio, RadioGroup or direct Item. Observe the retained RadioGroup’s selected Item after step with on_selection_change in Python, JavaScript, TypeScript and Rust or OnSelectionChange in Go. Retained C can override the pointer cursor between frames. Set the cursor on the standalone control or an individual RadioGroup Item. In Draw V2 frames with backgrounds enabled, use cui_radio_present_styled_v2 or cui_radio_events_v2 on a standalone indicator and cui_radio_group_present_styled_v2 to pass a palette per group item. Retained C sets a shared or per-option phase with cui_bridge_radio_group_set_background_v1 and cui_bridge_radio_set_background_v1. Built-in labels and group descriptions inherit box typography before per-option paint refinements. A definite retained Row includes the geometry from copied Base paint. A standalone Radio contributes its wrapped height beside a filling viewport in a definite Column or Form.

The primary calls are `cui_radio_group` and `cui_radio_events`. See the [group and standalone guide](RADIO_GROUP.md), [typed request contract](BOOLEAN_EVENTS.md#standalone-radio) and [retained tooltip guide](BRIDGE_COMPONENTS.md#add-tooltips-to-retained-radio-options).

In retained C, set a shared size with `cui_bridge_set_design_size`. [Design sizes](DESIGN_SIZES.md#build-a-form-with-an-adjustable-size)

## Rating

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller retains float rating.

**Interaction:** Returns true when the committed rating changes. Use the typed change callback or the bool result for side effects. Hover preview affects paint only.

**Usage:** Pass the application-owned rating by pointer. Use the styled presenter for shared sizes, custom SVG masks, tint and optional step-down behavior. Configure a retained C Rating node with cui_bridge_rating_configure_v1. Use cui_bridge_set_design_size for its marks and Clear button and cui_bridge_set_control_cursor_v1 for their cursor. Use on_scalar_change in Python, JavaScript, TypeScript and Rust or OnScalarChange in Go for the applied numeric value after step. A definite retained Column reserves the mark height and padding beside a filling viewport.

See `cui_rating`, `cui_rating_present`, the [public header](../include/cui/cui_numeric.h)
and the [Rating guide](NUMERIC.md#rating). [Retained C setup](BRIDGE_COMPONENTS.md#configure-a-retained-rating-from-c) · [Runnable feedback forms](BRIDGE_COMPONENTS.md#build-a-feedback-form-with-rating)

Additional event includes: `cui/cui_numeric_selection_events.h`.

## Shimmer

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_shimmer_state through end_frame and supplies elapsed time.

**Interaction:** Presentation only; no action callback.

**Usage:** Submit single-line text, timing and reduced-motion preference. Use box typography or override size and tint, and honor animation wake deadlines. A standalone retained Shimmer reserves its current text width or height in a definite Row or Column.

API: `cui_shimmer_text`. [Public header](../include/cui/cui_status.h); [guide](STATUS_COMPONENTS.md).

## Skeleton

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller owns phase for the legacy route, or one persistent loading motion per placeholder and an owned palette for fixed and responsive painting. Easing userdata is borrowed synchronously. Reset motion explicitly to restart. The retained C bridge copies configuration and owns motion per configured node.

**Interaction:** Decorative presentation adds no action, focus or busy semantics. Optional easing runs synchronously during sampling; application loading semantics remain separate.

**Usage:** Use cui_skeleton_present for full/fraction/flex sizing. ThemeSet registry v2 imports an owned solid Skeleton palette. Explore profile, article-list and table-row recipes with a selectable base size and loading state. Download the shared C recipe header and copy the call for the selected layout. Retain independent motion, schedule the earliest absolute wake and replace placeholders with content when loading completes. For fixed-size painting, use cui_skeleton_ex or cui_skeleton_with_palette.

API: `cui_skeleton`, `cui_loading_phase`, `cui_skeleton_options_default`, `cui_skeleton_ex`, `cui_loading_motion_sample`, `cui_skeleton_palette_from_theme`, `cui_skeleton_palette_preset_get`, `cui_theme_registry_import_v2`, `cui_theme_host_update_v2`, `cui_skeleton_with_palette`, `cui_skeleton_presentation_default`, `cui_skeleton_present`, `cui_bridge_skeleton_versions`, `cui_bridge_skeleton_config_size_v1`, `cui_bridge_skeleton_presentation_size_v1`, `cui_bridge_skeleton_configure_v1`, `cui_bridge_skeleton_get_config_v1`, `cui_bridge_skeleton_get_presentation_v1`. Callback: `cui_loading_ease_fn`. [Public header](../include/cui/cui_skeleton_presentation.h); [legacy header](../include/cui/cui_content.h); [palette header](../include/cui/cui_skeleton_palette.h); [guide](SKELETON_PALETTE.md); [retained C bridge](BRIDGE_SKELETON.md); [Python builder](PYTHON_SKELETON.md), [JavaScript and TypeScript builders](NODE_SKELETON.md), [Go builder](GO_SKELETON.md), [Rust builder](RUST_SKELETON.md).

## Spinner

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Immediate C caller owns persistent motion state, host clock and reduced-motion preference. Optional sizing and callback userdata are borrowed through submission. The retained C bridge copies configuration and owns the clock per node.

**Interaction:** Decorative presentation; paint/ease callbacks customize appearance and phase, with no action callback or implicit busy semantics.

**Usage:** Submit cui_spinner_ex while loading and schedule its next wake; zero means idle. Set custom sizing or a box's fallback tint, and use a custom SVG painter or easing. Retained builders offer copied settings and mounted same-app Icon resources. Retained C uses cui_bridge_set_design_size for the shared indicator extent and preserves the current motion phase. A retained Spinner contributes its current square size to a Column beside a filling viewport or to a fitting status Row.

API: `cui_spinner_ex`, `cui_spinner_options_default`, `cui_spinner`, `cui_loading_phase`, `cui_bridge_spinner_versions`, `cui_bridge_spinner_config_size_v1`, `cui_bridge_spinner_presentation_size_v1`, `cui_bridge_spinner_configure_v1`, `cui_bridge_spinner_get_config_v1`, `cui_bridge_spinner_get_presentation_v1`, `cui_bridge_spinner_icon_resource_versions`, `cui_bridge_spinner_set_icon_resource_v1`, `cui_bridge_spinner_get_icon_resource_v1`. [Public header](../include/cui/cui_content.h); [guide](SPINNER.md).

## Stepper

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller owns step descriptors and size_t active step.

**Interaction:** Legacy reducer updates the active index; additive navigation requests let the application validate and choose the next submitted index.

**Usage:** Submit step descriptors and the current step; validate application data before progressing elsewhere. Use the presentation facade for fill connectors with caller-chosen orientation. Step captions and status text inherit box typography in immediate and retained C. An explicit design size supplies the font size. In retained apps, observe the selected Item after step with on_selection_change in Python, JavaScript, TypeScript and Rust or OnSelectionChange in Go. Definite retained Columns reserve current Wrapped Fill and Centered Fill heights beside a growing viewport. An explicit height also works in any Fill mode.

Use `cui_stepper_present` for the Fill layout and `cui_stepper_navigation` for the
original button rendering. [Stepper guide](STEPPER_NAVIGATION.md) · [binding builders](BINDING_BUILDERS.md)

Additional event includes: `cui/cui_numeric_selection_events.h`.

## Switch

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains bool value and optional cui_switch_state motion.

**Interaction:** Returns activation/change; cui_boolean_change_fn receives requested value when on_change is set, leaving acceptance to the caller.

**Usage:** Accept or reject requested changes in a synchronous on_change callback; resubmit the accepted value next frame. Use on_boolean_change in Python, JavaScript, TypeScript and Rust, or OnBooleanChange in Go, for an applied bool after the frame. Retained C can override the pointer cursor between frames. In immediate C use cui_switch_ex_v2 or cui_switch_events_v2 to style the track and thumb separately in a Draw V2 frame. Retained C sets a part and phase with cui_bridge_switch_set_background_v1, including Settings and keyed DataTable Switches. Built-in labels inherit box typography while keeping their state colors and track size. A definite retained Row uses the control’s current width to size growing siblings. Its wrapped label contributes height beside a filling viewport in a definite Column or Form.

[Retained boolean callbacks](BRIDGE_NOTIFICATIONS.md#handle-applied-boolean-changes-in-python).

API: `cui_switch`, `cui_switch_ex`. [Public header](../include/cui/cui_components.h); [guide](CONTROLS.md).

See the [Switch track and thumb palette example](CONTROLS.md#style-the-track-and-thumb-by-state).

In retained C, set a shared size with `cui_bridge_set_design_size`. [Design sizes](DESIGN_SIZES.md#build-a-form-with-an-adjustable-size)

## Tag

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller owns tag text/content; no tag model.

**Interaction:** Presentation only; child controls provide actions.

**Usage:** Use the text helper or pair successful begin/end and apply returned foreground/font style to children. Use cui_bridge_set_design_size for a named size on a retained C node. Built-in Tag text inherits box typography and retains its variant color. A definite retained Row uses its current intrinsic width to size growing siblings. A retained Tag reserves its wrapped label height and insets beside a filling viewport in a definite Column.

API: `cui_tag`, `cui_begin_tag`, `cui_end_tag`. [Public header](../include/cui/cui_status.h); [guide](STATUS_COMPONENTS.md).

## Toggle

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller retains bool pressed value.

**Interaction:** Returns activation/change; optional cui_boolean_change_fn receives the requested value.

**Usage:** Keep the authoritative bool in application state; on_change may validate before accepting. Use on_boolean_change in Python, JavaScript, TypeScript and Rust, or OnBooleanChange in Go, for an applied bool after the frame. Retained C can choose Ghost or Outline paint, set a focus paint policy, copy Draw V2 brushes and ROOT shadows, and override the pointer cursor between frames. Built-in labels inherit box typography and can grow the control to fit wrapped text. A definite retained Row uses the control’s current width to size growing siblings. Toggle and ToggleGroup publish pressed state in the WASM gallery and with the optional Linux accessibility provider. Its current height contributes space beside a filling viewport in a definite Column or Form.

[Retained boolean callbacks](BRIDGE_NOTIFICATIONS.md#handle-applied-boolean-changes-in-python).

API: `cui_toggle`, `cui_toggle_ex`, `cui_toggle_paint_v2`, `cui_toggle_ex_v2`, `cui_toggle_events_v2`, `cui_toggle_group_ex_v2`. [Public header](../include/cui/cui_components.h); [guide](CONTROLS.md).

Additional event includes: `cui/cui_list_events.h`.

In retained C, set a shared size with `cui_bridge_set_design_size`. [Design sizes](DESIGN_SIZES.md#build-a-form-with-an-adjustable-size)

## Tooltip

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_hover_state per Tooltip or cui_tooltip_group_state_v1 per managed group.

**Interaction:** Hover, focus and Escape update the open model. Optional synchronous observers report model transitions after composition. A managed group reports opening, replacement or closure for the final trigger and panel. A containing retained surface clears its child Tooltip silently when it closes.

**Usage:** Submit the trigger first. Use cui_tooltip_present_v1 for fitted text, a visual shortcut or passive custom content with an accessible description. Composed and managed C tooltips measure and paint literal text and shortcut hints with the current box typography. Plain C Tooltip fits and centers rows with scoped font settings. Retained C supports an enclosing typography scope or per-Tooltip overrides through cui_bridge_set_text_defaults_v2. Use cui_tooltip_group_v1 to coordinate reveal, handoff and dismissal across submitted triggers. Schedule the returned nonzero deadline on the host clock. Inspect changed for transitions and control_result for panel admission. Callback and userdata are borrowed for submission.

API: `cui_tooltip`, `cui_tooltip_present_v1`, `cui_tooltip_group_v1`. [Public header](../include/cui/cui_content.h) · [Composition guide](CONTENT.md#compose-a-tooltip-in-c) · [Tooltip typography](CONTENT.md#share-typography-with-the-tooltip) · [Retained Tooltip](CONTENT.md#fit-centered-text-on-a-retained-tooltip) · [Managed group](CONTENT.md#coordinate-tooltips-for-a-set-of-controls) · [Event header](../include/cui/cui_hover_events.h) · [Event guide](HOVER_EVENTS.md).

Event API: `cui_hover_update_events`, `cui_tooltip_events`.

## Calendar

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_calendar_state and cui_date_selection.

**Interaction:** cui_calendar_result reports aggregate selection/navigation; live cui_date_disabled_fn excludes dates. Presentation and behavior extensions have no typed observer bridge or binding options; legacy CHANGE remains selection-only.

**Usage:** Initialize caller state and submit each frame. Optional cui_calendar_ex enables month access, host-supplied today and neighboring cells; cui_calendar_with_behavior adds independent range transition, endpoint validation, year destination and recenter policies. Zero options preserve exact legacy behavior. Rebuild with matching headers/library. Retained C can poll the copied selected date using CUI_BRIDGE_VALUE_DATE_V1. Python, JavaScript, TypeScript and Rust use on_date_change. Go uses OnDateChange. Retained C uses cui_bridge_set_date_presentation_v1 for built-in Calendar locales. Use cui_bridge_set_date_availability_v1 in retained C to copy inclusive limits and blackout spans. Query date eligibility with cui_bridge_date_is_available_v1. Use a definite retained Column with a filling viewport to reserve the active day, month or year grid height during resize.

API: `cui_calendar_init`, `cui_calendar`, `cui_calendar_events`, `cui_calendar_ex`, `cui_base_calendar_ex`, `cui_calendar_reduce_ex`, `cui_calendar_submit_ex`, `cui_calendar_cell_resolve`, `cui_calendar_month_toggle_id`, `cui_calendar_with_behavior`, `cui_base_calendar_with_behavior`, `cui_calendar_reduce_with_behavior`. [Public header](../include/cui/cui_picker.h); [guide](PICKERS.md).

Additional event includes: `cui/cui_picker_events.h`.

Presentation extension: `cui/cui_calendar_presentation.h`; [opt-in month, today and neighboring dates](CALENDAR_PRESENTATION.md) · [retained date locales](DATE_LOCALE_YEAR.md#localize-a-retained-picker-or-calendar-in-c).

Behavior extension: `cui/cui_calendar_behavior.h`; [independent selection and navigation policies](CALENDAR_BEHAVIOR.md).

## ColorPicker

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller owns the inline HSV/RGBA state or the popup's address-stable HSLA entry, including optional selection and preview. Destroy the entry after consuming the last draw list. Retained C owns its popup and copied RGBA palette on the node.

**Interaction:** The popup separates preview, applied commit and open state. Tab, arrows and Home/End move focus through swatches. Enter or Space confirms the focused swatch. Optional HSLA sliders apply live channel batches while the popup stays open. Escape and an outside press dismiss and restore focus. Typed synchronous handlers and copied results describe the same interactions. Inline ColorEntry supports silent conflict-aware owner sync. The retained popup queues RGBA changes and optional lifecycle and commit notices. Closing a containing retained surface withdraws the palette popup silently and preserves its applied RGBA.

**Usage:** Pass the viewport to the immediate popup and choose its copied result or callback. Retained C enables the popup with a copied RGBA palette. Both modes reserve their in-flow height beside a filling viewport in a definite Column. Both inline HSV and palette ColorPicker fit retained Notification Body or Actions. A nonmodal palette leaves Close and the trigger reachable and retires when the card ends. Retained Table or DataTable cells and Dock toolbars start with an XS theme palette and keep the applied color when moved or suspended. Poll COLOR_RGBA for applied color and COLOR_PICKER_POPUP for optional lifecycle and confirmation. The five language builders cover inline RGBA.

The inline picker exposes `cui_color_picker` and `cui_color_picker_events`. Use
`cui_color_entry` or `cui_base_color_entry` for an independent byte-color draft
and `cui_color_hsla_entry` or `cui_base_color_hsla_entry` for a float-color draft.
A complete hex submit reparses the displayed bytes. [Picker guide](PICKERS.md) ·
[Entry guide](COLOR_ENTRY.md) · [HSLA entry guide](COLOR_HSLA_ENTRY.md)

Use `cui_color_picker_popup` for the immediate C trigger and channel controls.
Its typed events track opening, terminal commits and live HSLA batches.
[Public header](../include/cui/cui_color_picker_popup.h) · [Popup guide](COLOR_PICKER_POPUP.md)

## Combobox

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_edit query/buffer, popup state, items, selection and filtered scratch array with capacity at least the item count.

**Interaction:** cui_combobox_result distinguishes query and selection behavior. Plain Up/Down and open-popup Home/End navigate suggestions, while modified Home/End and Command+Up/Down edit the query selection or caret. Retained C, Python, JavaScript, TypeScript, Go and Rust can opt into matching reasons in the existing aggregate CHANGE queue. All five language bindings can handle both reasons after step with optional typed callbacks.

**Usage:** Retain the query editor and popup. Built-in filtering matches Unicode lowercase label substrings. Process returned selection changes independently of the query. Inside a modal, the Styled suggestion list closes on Escape before the parent and preserves the query. A retained Combobox supports explicit query dimensions and can share a keyed DataTable cell with other controls. A definite retained Row reserves the fixed or default query width in ordinary layout. Retained C styles the control box and popup independently in standard layouts, supported surface bodies and Item panels. Set a cursor on the trigger or its individual Items with cui_bridge_set_control_cursor_v1. Box typography applies to result rows, multi-selection chips and the editable query. The caret and pointer selection use the resolved query font. Named sizes keep their font size and positive retained heights keep the allocated height. The popup row count follows the current viewport. A retained Combobox reserves its current query height beside a filling viewport. [Cell guide](CHOICE.md#search-for-a-choice-in-a-keyed-datatable-cell) · [Shadow targets](BRIDGE_PART_SHADOWS.md#choice-controls-and-their-popup-panels)

[Cursor guide](CHOICE.md#set-cursors-on-triggers-and-items).

API: `cui_combobox`. [Public header](../include/cui/cui_choice.h); [guide](CHOICE.md).

Set a [shared size](DESIGN_SIZES.md#retained-c-controls) with `cui_bridge_set_design_size` in retained C.

## DatePicker

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_date_picker_state and cui_date_selection. DateTime uses separately initialized cui_date_time_picker_state plus cui_date_time_value; both are owner-thread/context local. The retained C node owns its copied single-date or range selection.

**Interaction:** Returns final selection changes; live cui_date_disabled_fn restricts dates. Typed CHANGE observers also support Calendar forwarding and report final endpoint changes after original close and focus work. Date-only actions report the final dates and shape. DatePicker popup events separately report open and close with a typed reason. Closing a containing retained surface dismisses DatePicker and DateTimePicker popups silently and preserves their applied values.

**Usage:** Initialize stable popup identity once; submit caller state and selection each frame. Escape returns the month or year chooser to days before a later press can close the popup. Optional cui_date_picker_ex forwards month/today/neighbor presentation and independent range/year/recenter policies. Zero extension preserves legacy behavior, including late-error bool; rebuild matching headers/library. The separate date-only actions facade adds bounded presets, an optional clear button and explicit Delete scope with retained child selection. Use cui_date_picker_actions_events and cui_base_date_picker_actions_events for typed applied changes. Language builders omit the actions facade. Optional cui_date_time_picker is a separate single civil date/time model with retained time, explicit assignment, bounded presets/clear and one-reduction Styled composition; Base helpers submit semantics inside caller-owned popup. Use cui_date_time_picker_events or cui_base_date_time_picker_events for copied applied date/time values after owner and configuration sync. Use the _present APIs for bounded per-picker display patterns and copied selection observers. The _present_v1 APIs also share a design size, minimal appearance and focus-ring policy for the trigger and clear button in immediate C. Use cui_date_entry or cui_date_range_entry for localized numeric keyboard entry with typed final changes. Range entry validates and commits both endpoints together using the literal ' .. ' separator. Use cui_date_parse_locale or cui_date_range_parse_locale for pure parsing. The gallery offers both variants with copyable C usage. Retained C uses cui_bridge_date_picker_set_entry_v1 to mount a localized single-date or range field. Enter commits through the existing typed value queue. Retained C mounts CUI_BRIDGE_DATE_TIME_PICKER for one civil date and time, with copied presets, precision and typed DATE_TIME changes. For short viewports use cui_date_time_picker_present_scrollable_v1 with an optional scrollbar style. Retained C uses this route and supports cui_bridge_set_scrollbar_style_v1. Presets are reachable by Tab, and scrolling does not change the civil value. Timezones and DateTime ranges remain open. The DatePicker gallery has an explicit single-date Date + time mode with desktop/touch segment editing, presets/clear and copyable C11 snippet; turning it off retains the date in legacy/actions modes. Retained C can poll for the copied single-date change using CUI_BRIDGE_VALUE_DATE_V1. Python, JavaScript, TypeScript and Rust use on_date_change. Go uses OnDateChange. Use cui_date_picker_present_events, cui_date_picker_actions_present_events or cui_date_time_picker_present_events for a typed popup observer alongside selection changes. Each has a Base counterpart. Retained C uses cui_bridge_date_picker_set_range_v1 and cui_bridge_date_picker_get_range_v1 for inclusive ranges. Poll with CUI_BRIDGE_VALUE_DATE_RANGE_V1 for copied endpoints. Enable lifecycle events in either mode with cui_bridge_date_picker_set_popup_events_v1 and CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1. Retained C uses cui_bridge_set_date_presentation_v1 for built-in locales, trigger patterns, minimal paint and focus-ring visibility. Use cui_bridge_set_design_size for trigger sizing. In a definite Column, DatePicker and DateTimePicker reserve visible control height beside a filling viewport, including wrapped validation when DatePicker has numeric entry. Retained C uses cui_bridge_date_picker_set_actions_v1 to copy date and range presets and configure Clear and scoped Delete. Clearing keeps the mode and reports zero endpoints and empty ISO text. Use cui_date_picker_present_scrollable_v1 or cui_date_picker_actions_present_scrollable_v1 for short date-only popups. Retained C shares the responsive popup and scrollbar setter. The foreign builders support typed single dates. Use cui_bridge_set_date_availability_v1 in retained C to copy inclusive limits and blackout spans. Query date eligibility with cui_bridge_date_is_available_v1. Retained C can mount DatePicker or DateTimePicker in a Notification Body or Actions slot. The nonmodal Calendar preserves outside focus and keeps Close and optional Clear reachable. The applied value survives card closure. DateTimePicker discards pending time digits when its popup ends in this host. A keyed DataTable live cell can mount either picker in retained C. Its nonmodal calendar preserves outside focus and closes when the cell moves or the trigger is suspended. Styled DateTimePicker also inherits box typography for the time caption, measured time segments and preset heights while preserving typed edits and focus. A shortened caption stays centered in its line height.

API: `cui_date_picker_init`, `cui_date_picker`, `cui_date_picker_events`, `cui_base_date_picker`, `cui_date_picker_ex`, `cui_base_date_picker_ex`, `cui_date_picker_ex_events`, `cui_base_date_picker_ex_events`, `cui_date_picker_calendar_id`. [Public header](../include/cui/cui_picker.h); [guide](PICKERS.md).

Applied changes: `cui/cui_picker_events.h` and [observer guide](PICKER_EVENTS.md#date-picker-selected-dates). [Immediate popup events](PICKER_EVENTS.md#datepicker-popup-events) use the same header. See the [retained C range guide](BRIDGE_VALUE_NOTIFICATIONS.md#pick-a-date-range-in-retained-c) and [popup event guide](BRIDGE_VALUE_NOTIFICATIONS.md#observe-a-retained-datepicker-popup-in-c) for queued notifications. [Retained presets and Clear](DATE_PICKER_ACTIONS.md#add-presets-and-clear-to-a-retained-datepicker-in-c) has a runnable C example. [Preset and clear observers](DATE_PICKER_ACTIONS.md#observe-preset-and-clear-changes) use `cui/cui_date_picker_actions.h`.

Calendar forwarding: `cui/cui_date_picker_calendar.h`; [presentation and behavior guide](DATE_PICKER_CALENDAR.md).

For short date-only popups, use `cui_date_picker_present_scrollable_v1` or
`cui_date_picker_actions_present_scrollable_v1`. [Usage](PICKERS.md#keep-date-pickers-usable-in-short-windows)

Optional civil date/time and its typed observer use `cui/cui_date_time_picker.h`. [DateTime guide](DATE_TIME_PICKER.md#observe-applied-date-and-time-changes).
Use `cui_date_time_picker_present_scrollable_v1` to keep the calendar, time
segments and presets reachable in short windows. Retained C uses this route
by default and shares the per-node scrollbar setter. [Short windows](DATE_TIME_PICKER.md#keep-date-and-time-accessible-in-a-short-window)

[Typed date entry](DATE_LOCALE_YEAR.md#let-users-type-a-date) · [Typed range entry](DATE_LOCALE_YEAR.md#let-users-type-a-date-range) · [Display patterns and examples](DATE_LOCALE_YEAR.md#choose-a-display-pattern-for-one-picker) · [Trigger size and appearance](DATE_LOCALE_YEAR.md#set-the-trigger-size-and-appearance).

## Editor

**Composition:** application model + frame composition. **Scope:** styled frame adapter + retained base model.

**State:** Application retains the multiline edit, visual-row workspace, editor/search state, matcher ranges, query/replacement edit models and optional replacement scratch. Multicursor editing also borrows live selections, history snapshots and cursor anchors; adapters borrow this storage.

**Interaction:** cui_editor returns edit, selection and scroll results; retained search supports ASCII-insensitive navigation and atomic replacement. Optional multicursor interaction supports adding cursors, measured navigation, selection painting, atomic typing and undo/redo. Command+Left/Right reaches each cursor's visual row edge. cui_editor_highlight_fn supplies syntax colors.

**Usage:** Initialize editor and optional search resources once, call cui_editor_find_bar every frame, and pass the same matcher in cui_editor_options.search for visible match highlights. Attach selection storage with cui_edit_attach_selections and initialize borrowed anchors with cui_editor_multicursor_init to enable multicursor interaction. Keep replacement scratch disjoint from model storage. Every insertion caret uses the same focused and editable rule as Input. Reserve individual keys with cui_bridge_set_suppressed_edit_keys_v1 in retained C, SuppressEditKeys in Go, or suppress_edit_keys in Python, JavaScript, TypeScript and Rust. Use on_text_change in Python, JavaScript, TypeScript and Rust or OnTextChange in Go to handle applied text snapshots after step.

API: `cui_editor_state_init`, `cui_editor_multicursor_init`, `cui_editor_matcher_init`, `cui_editor_search_enable_replace`, `cui_editor_find_bar`, `cui_editor_search_open`, `cui_editor`. [Public header](../include/cui/cui_editor.h); [guide](EDITOR.md).

Event API includes: `cui/cui_editor_events.h`.

## Form

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller owns field descriptors, labels, validation messages and each control value/model.

**Interaction:** cui_form_content_fn composes field controls; those controls supply action/change events.

**Usage:** Describe associations and validation in fields, then handle events in control callbacks. Apply box typography to built-in labels, help and validation. Set Styled Form width to -1 to fit a definite, unclipped Column. Choose label orientation from the current width with cui_responsive_fits. In retained C use cui_bridge_set_visual_size with width -1 and cui_bridge_form_configure_layout_v1 to switch from stacked to inline labels at the form's own width. A retained Form with measurable fields reserves its wrapped height beside a filling viewport in a definite Column. Choice controls contribute their current height at the allocated field width. The optional Linux adapter exposes the label association as AT-SPI LabelledBy while its target is in the accessibility tree.

API: `cui_form`. [Public header](../include/cui/cui_form.h); [guide](FORMS.md).

In retained C, use `cui_bridge_set_design_size` for Form labels and spacing or for individual field sizes. [Design sizes](DESIGN_SIZES.md#build-a-form-with-an-adjustable-size)

## Input

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_edit and its backing buffer; cui_input_ex additionally uses caller-owned cui_input_state.

**Interaction:** cui_input_result reports changed, submitted, rejected and errors. A finger pan preserves selection. A completed tap places the caret. Optional whole-value validate callback decides whether a proposed edit is accepted. Checked pattern and number formatting use caller-owned workspace and commit as one Undo step.

**Usage:** Retain the editor across frames. Default keys include Ctrl/Command+A, Ctrl/Alt+Left/Right for words, Home/End and Command+Arrow for value edges, and Shift selection. Immediate C can consume selected keys before submitting the field. Use width = -1 inside a sized parent so the caret follows live resize. Read the laid-out offset with cui_input_scroll_x after the frame. Integrated single-line Input uses box-scoped typography for hit testing, selection, caret, IME and paint. The insertion caret blinks only while focused and editable, and stays steady under reduced motion or IME preedit. The SDL3 host hides it while its window is inactive. Reserve individual keys with cui_bridge_set_suppressed_edit_keys_v1 in retained C, SuppressEditKeys in Go, or suppress_edit_keys in Python, JavaScript, TypeScript and Rust. Retained C and all five language bindings can opt into one copied Submit per eligible Enter. Use on_text_change in Python, JavaScript, TypeScript and Rust or OnTextChange in Go to handle applied text snapshots after step. Enable password masking in retained C before the first write or submission. Change and Submit omit password bytes, and explicit owner copy reads the live value. A definite retained Row uses the Input layout width when sharing space with multiline siblings. A definite retained Column reserves the single-line Input height before sizing a filling sibling.

API: `cui_input`, `cui_input_ex`, `cui_input_scroll_x`. [Public header](../include/cui/cui_components.h); [guide](INPUT.md).

In retained C, set a shared size with `cui_bridge_set_design_size`. [Design sizes](DESIGN_SIZES.md#build-a-form-with-an-adjustable-size) · [Password guide](INPUT.md#mask-a-retained-c-password-field)

## Input Group

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_edit, cui_input_group_state, and addon descriptors.

**Interaction:** cui_input_group_result reports edit behavior; cui_input_group_content_fn composes addons.

**Usage:** Keep the editor and state across frames and compose prefix/suffix addon controls. In immediate and retained C, box-scoped typography shares the font across the field and built-in addon labels. Inferred widths shrink to keep the editor usable. In a definite-height retained Column, the editor and its occupied block addon rows reserve their current height beside a filling viewport. Reserve individual keys with cui_bridge_set_suppressed_edit_keys_v1 in retained C, SuppressEditKeys in Go, or suppress_edit_keys in Python, JavaScript, TypeScript and Rust. Retained C and all five language bindings can opt into one copied Submit per eligible Enter. Use on_text_change in Python, JavaScript, TypeScript and Rust or OnTextChange in Go to handle applied text snapshots after step. Enable password masking in retained C before the first write or submission. Change and Submit omit password bytes, and explicit owner copy reads the live value. Retained C can mount the group in a Notification Body or Actions slot. It fits the slot and keeps its ordinary Change, opt-in Submit and Item Click targets.

API: `cui_input_group`. [Public header](../include/cui/cui_form.h); [guide](FORMS.md).

cui_input_group_result reports edit behavior; cui_input_group_content_fn composes addons. Opt-in observers report accepted addon activations and per-event nested text changes/submissions; results never replay callbacks.

Additional event includes: `cui/cui_form_events.h`.

In retained C, set a shared size with `cui_bridge_set_design_size`. [Design sizes](DESIGN_SIZES.md#build-a-form-with-an-adjustable-size) · [Password guide](INPUT.md#mask-a-retained-c-password-field)

## NumberInput

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains double value, cui_number_state and its borrowed cui_edit editor/buffer.

**Interaction:** cui_number_result reports changed/submitted/invalid; cui_number_step_fn customizes stepping.

**Usage:** Retain the editor draft across frames. Editable drafts support Ctrl/Command+A, Home/End and Command+Left/Right for value edges, Shift selection, and Ctrl/Alt word movement and deletion. Up/Down step the value. Consume submitted/changed separately from invalid input. Style the value and immediate C prefix and suffix in a box typography scope. Use width -1 in a definite Column or set retained visual width to -1 for a definite Column or allocated Row share. The visible editor keeps its draft during resize. In a definite-height retained Column, the NumberInput frame reserves its current height beside a filling viewport. In retained C, NumberInput fits either Notification slot. Read step button bounds after layout with cui_bridge_numeric_part_bounds. Reserve individual keys with cui_bridge_set_suppressed_edit_keys_v1 in retained C, SuppressEditKeys in Go, or suppress_edit_keys in Python, JavaScript, TypeScript and Rust. Use on_scalar_change in Python, JavaScript, TypeScript and Rust or OnScalarChange in Go for the applied numeric value after step.

API: `cui_number_input`. [Public header](../include/cui/cui_numeric.h); [guide](NUMERIC.md).

Additional event includes: `cui/cui_number_events.h`.

In retained C, set a shared size with `cui_bridge_set_design_size`. [Design sizes](DESIGN_SIZES.md#build-a-form-with-an-adjustable-size)

## OtpInput

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_otp_state and initialized character buffer.

**Interaction:** cui_otp_result distinguishes changed and completion events.

**Usage:** Initialize bounded storage once, submit cells each frame and consume the returned completion event. Schedule a frame at next_wake_seconds when nonzero. A focused empty cell blinks every half second by default and stays steady under reduced motion or IME preedit. The current cell height contributes beside a filling viewport in a definite retained Column or Row.

API: `cui_otp_init`, `cui_otp`. [Public header](../include/cui/cui_otp.h); [guide](OTP.md).

Additional event includes: `cui/cui_otp_events.h`.

In retained C, set a shared size with `cui_bridge_set_design_size`. [Design sizes](DESIGN_SIZES.md#build-a-form-with-an-adjustable-size)

## Questionnaire

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains question definitions, state and all workspace buffers. An attached observer, handler/userdata and disjoint frame arenas remain alive through detach and all in-flight callbacks; rebuild matching headers/library after the state pointer ABI extension.

**Interaction:** Direct C uses synchronous model callbacks and can attach a bounded typed observer before legacy callbacks. Retained C opts into QUESTIONNAIRE_V2 for copied current-question, answer, completion and submission notices. Typed and legacy readers consume the same FIFO. Language builders receive legacy JSON.

**Usage:** Initialize definitions/workspace once; compose current controls each frame and handle answer/submit events. Optional masked slot styles refine boxes; six localized labels override defaults. Rebuild consumers after changing the by-value options ABI. Additive keyboard policies offer OFF/letters/numbers, item-only answer entry and host-selected Control/Meta submission; zero preserves legacy routing. Language builders omit these policies. Pure answer/submission snapshots copy effective values into caller-owned bounded storage without callbacks or model mutation; query_copy reports scalar state. Language builders omit snapshot APIs. Optional typed observation freezes Completed/Submit as one pair, preserves legacy callback replacement and nested mutations, and reports capacity/depth failures without suppressing legacy events. Detach can return BUSY while an outer callback pins resources. Language builders omit observer attachment, typed payloads and arenas. Additive progress presentation supports masked localized accessible/visible labels, borrowed decorative child composition and explicit bounded text size/linebox/style/color; zero preserves legacy paint and enabled-position numeric semantics. No implicit typography cascade or language-builder progress facade is provided. Additive named Title/Description/ChoiceDescription and decorative Error content use independent LEGACY/TOKENS text policies and masked text refinements. Zero extracts legacy text metrics and preserves Error paint; separate text wrappers do not recreate heading gap automatically. Four-size token tiers are source-derived; shared design-size proportional tiers are CUI extensions. Schema parts need an Item container for active/disabled gating; Error keeps one localized Alert. Callbacks are borrowed, pure and C-only; no family style cascade or model events are added. Additive independent geometry exposes five masked container/card patches, checked full numeric metrics and borrowed extended choice renderers. NULL/zero retains the exact legacy path; numeric values never implicitly cascade. Shared design size wins over custom scalar, then explicit masks win. Minimum blank area shares the real card hit/focus/semantic ID; fixed overflow and ancestor clipping remain ordinary Core behavior. Default choice text refinements stay inside the existing reducer. Input asymmetric padding/editor style, Button/trailing actions, Form role, arbitrary Styled and language-builder geometry remain required followups.

API: `cui_questionnaire_init`, `cui_questionnaire_begin`, `cui_questionnaire_end`, `cui_questionnaire_begin_with_keyboard`. [Public header](../include/cui/cui_questionnaire.h); [guide](QUESTIONNAIRE.md); [keyboard policies](QUESTIONNAIRE_KEYBOARD.md); [retained snapshots](QUESTIONNAIRE_SNAPSHOTS.md).

The direct C `cui_questionnaire_event_fn` receives live model events.
`cui_questionnaire_validate_fn` validates answers. The optional persistent
observer receives a bounded copy synchronously before each legacy callback.
Its input metadata is `UNKNOWN`. [Observer lifetime and payloads](QUESTIONNAIRE_OBSERVER.md)

Read typed retained records with `cui_bridge_poll_collection_notification_v2`.
[Retained event guide](QUESTIONNAIRE.md#read-typed-events-in-retained-c)

Named text presentation: `cui/cui_questionnaire_presentation.h`; [policies, composition and lifetimes](QUESTIONNAIRE_PRESENTATION.md).

Geometry: `cui/cui_questionnaire_geometry.h`; [metrics, precedence and minimum bounds](QUESTIONNAIRE_GEOMETRY.md).

## Select

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_choice_popup, selected cui_id and item array.

**Interaction:** Returns selection change; choice content/render callbacks customize presentation. UTF-8 typeahead moves option focus without changing selection.

**Usage:** Initialize popup once; submit trigger and selected value each frame. Dismissing a nonmodal Styled popup with Escape from its focused trigger leaves selection unchanged. In retained apps, observe the selected Item after step with on_selection_change in Python, JavaScript, TypeScript and Rust or OnSelectionChange in Go. In retained C Settings, place the Select under a group with leaf Item options and set its default selection before the first frame. Retained C styles the control box and popup independently in standard layouts, supported surface bodies and Item panels. Keyed DataTable and Settings Select share these targets. Set a cursor on the trigger or its individual Items with cui_bridge_set_control_cursor_v1. The trigger and built-in popup option rows inherit box typography. Fixed retained triggers keep their allocated size and ellipsize long captions. A definite retained Row reserves the ordinary trigger’s width from its current choice or placeholder. The popup recalculates how many rows fit in the current viewport. A definite retained Column reserves the Select trigger height before sizing a filling viewport. [Shadow targets](BRIDGE_PART_SHADOWS.md#choice-controls-and-their-popup-panels)

[Cursor guide](CHOICE.md#set-cursors-on-triggers-and-items).

API: `cui_select`. [Public header](../include/cui/cui_choice.h); [guide](CHOICE.md).

Set a [shared size](DESIGN_SIZES.md#retained-c-controls) with `cui_bridge_set_design_size` in retained C.

## Slider

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller retains float value and supplies min/max/step. Optional palette values own all colors and two gradient stops; no borrowed storage. Optional typed model values/domain/state own pointer-free doubles. Optional style plans own source metrics and background brush values; the pure resolver does not render or submit a Styled widget. The C-only Base route borrows callback/user/strings synchronously, keeps confirmed entry immutable and evolves requested intent; acceptance explicitly updates external owner storage. The C Styled facade owns separate ring motion and rejects visible V1 gradient thumbs before reduction. The opt-in Linux C adapter forwards AT-SPI Set Value to typed Slider thumbs. The C bridge kind81 owns reducer/presentation state and a copied request FIFO; explicit receipt acceptance updates a full double Single/Range pair after step without legacy CHANGE. The Python and Node/TypeScript controlled builders own frozen copied requests and receipt tokens; callbacks run after legacy dispatch, with explicit full-pair acceptance. Go controlled builders return owned value copies with private receipt authority; all controlled bridge callbacks require explicit full-pair acceptance. Rust controlled builders own copied typed requests and local receipt tokens; restricted HRTB callbacks receive a borrowed request context after legacy dispatch and accept full pairs explicitly. Rust App remains !Send/!Sync; close requests shutdown and Drop destroys. Immediate and retained C copy Draw V2 part palettes before painting.

**Interaction:** Legacy scalar route returns true when the value changes; the C-only typed Base route emits ordered proposals and returns passive counts without accepting owner values. Python, Node/TypeScript, Go and Rust use independent after-step FIFOs and never autoaccept.

**Usage:** Pass a volume value by pointer; apply audio settings only in the change branch. The browser gallery uses the controlled Single/Range facade with explicit accept/reject, both axes, reverse/log and passive deadlines; its complete callback/init/compose copy code is in web/modules/slider_usage.js. For the opt-in Linux typed Slider host, see docs/NATIVE_ACCESSIBILITY.md. Enable Gradient fills in the gallery to see the Draw V2 track, fill and thumb palettes. Use cui_styled_slider_model_events_v2 in immediate C or cui_bridge_slider_set_background_v1 on a retained typed Slider. Python and Node/TypeScript controlled authoring and complete callback/compose examples are documented in docs/PYTHON_SLIDER_MODEL.md and docs/NODE_SLIDER_MODEL.md; Go owned-value authoring is documented in docs/GO_SLIDER_MODEL.md. Rust owned-value authoring and the restricted callback context are documented in docs/RUST_SLIDER_MODEL.md. Use on_scalar_change in Python, JavaScript, TypeScript and Rust or OnScalarChange in Go for the applied numeric value after step. Retained C sets a pointer cursor with cui_bridge_set_control_cursor_v1. The typed SliderModel shares it across the track and thumbs while the legacy Slider applies it to its ordinary hit region. Retained C can mount SliderModel in named Notification slots. Horizontal tracks fit the card and proposals still require explicit acceptance. Retained C can apply shared copied shadows to the SliderModel root, track, fill and each painted thumb face. A vertical SliderModel in parent layout shares height with other growers in a definite retained Column. Above an auto-growing Textarea, its track, fill and thumbs fit the edit frame. Collapse drops unpublished requests for that slider and revokes earlier receipts.

API: `cui_slider`. [Public header](../include/cui/cui_components.h); [guide](CONTROLS.md).

Additional event includes: `cui/cui_styled_slider_events.h`.

The unreleased C-only palette value API is declared in
[`cui_slider_palette.h`](../include/cui/cui_slider_palette.h); include
`<cui/cui_slider_palette.h>` and follow the [palette usage guide](SLIDER_PALETTE.md).
`cui_slider_palette_preset_get` copies an owned value for inspection; it does
not apply a palette to Slider rendering. There is no presenter setter, sampler
or language builder API in this slice. Disabled/theme presentation remains partial.

The unreleased independent typed value/math API is declared in
[`cui_slider_model.h`](../include/cui/cui_slider_model.h); include
`<cui/cui_slider_model.h>` and follow the [owned value/math guide](SLIDER_MODEL_VALUES.md).
It validates and constrains double Single/Range values, maps linear/log fractions
and initializes owned state. It does not submit UI, emit requests, bind an owner,
render typed Sliders or add language builder APIs.

The unreleased C-only typed Base Slider route is in
`<cui/cui_base_slider_model.h>`; follow [Base Slider usage](BASE_SLIDER_MODEL.md).
It owns explicit-size Single/Range geometry and emits synchronous proposals;
The separate [C Styled facade](STYLED_SLIDER_MODEL.md) adds source presentation
and motion. Native numeric host delivery remains pending. Legacy scalar APIs
retain their existing behavior.

The unreleased controlled C bridge route is in `<cui/cui_bridge.h>`;
follow [typed bridge Slider usage](BRIDGE_SLIDER_MODEL.md). It owns copied
requests and accepts explicit full pairs after step. The [Python controlled
builder](PYTHON_SLIDER_MODEL.md) and [Node/TypeScript builders](NODE_SLIDER_MODEL.md)
wrap this route; the [Rust subset](RUST_SLIDER_MODEL.md) adds owned
requests and a restricted callback context. Retained C offers Draw V2
[part styling](BRIDGE_DRAW_V2.md#style-retained-sliders) and copies a complete
bar, thumb and ring palette with `cui_bridge_slider_set_palette_v1`.
[Palette guide](SLIDER_PALETTE.md#use-a-palette-on-a-retained-slider)

## Speech

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains speech state/workspace and recognizer/input implementations.

**Interaction:** cui_speech_event_fn reports recognition events; host reports queue messages and application pumps them.

**Usage:** Initialize provider bindings, pump recognition on the owning thread and compose button/waveform each frame; dispose after use.

API: `cui_speech_init`, `cui_speech_pump`, `cui_speech_button`, `cui_speech_dispose`. [Public header](../include/cui/cui_speech.h); [guide](SPEECH.md).

## Textarea

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_edit, buffer, cui_textarea_state and line workspace. The reflow facade borrows state and rows through end_frame and copies display text.

**Interaction:** cui_textarea_result reports edit events and layout errors. A finger pan preserves the caret and selection. A completed tap places the caret. Ctrl/Alt+Left/Right moves by word across wrapped rows. Command+Left/Right moves to a visual row edge; Command+Up/Down moves to a document edge. Shift extends the selection.

**Usage:** Initialize line storage once and submit the multiline editor each frame. Pass the current width or use width = -1 in an unclipped column with a resolvable width (such as fixed, percentage or a fitting grow cap) for same-frame rewrap. Use cui_textarea_reflow_v1 with a growing width to opt into same-frame sibling-dependent layout, including folded lines and atomic inline token boundaries. Visible or auto-hide overlays update their paint, hit bounds and scroll range on both axes. No-wrap resize reuses measured rows and copies only the visible rows and their shaping paragraphs. Tall viewports use the shared command budget for visible paint. Keep state and the line array exclusively available through end_frame. Retained C applies this automatically for eligible growing Textareas configured with cui_bridge_textarea_configure_layout_v1. Use cui_bridge_set_responsive_panes_v1 on its surrounding layout to reflow a growing retained Textarea beside navigation or in the stacked layout. Legacy immediate Textarea and unsupported cases use the completed width on a following redraw. Styled Textarea inherits box-scoped typography, with explicit component size and authored style fields taking precedence. Pointer selection uses the displayed rows during width and typography changes when the previous rows are valid. The insertion caret uses the same focused and editable rule as Input. Reserve individual keys with cui_bridge_set_suppressed_edit_keys_v1 in retained C, SuppressEditKeys in Go, or suppress_edit_keys in Python, JavaScript, TypeScript and Rust. Use on_text_change in Python, JavaScript, TypeScript and Rust or OnTextChange in Go to handle applied text snapshots after step. In a definite retained Row, the edit wraps at its share on the current frame and its auto-grow height moves following controls. In a definite Column, a Textarea can sit inside ordinary content-sized Rows or Columns of definite width. A Row reserves its tallest child after the editor wraps. A responsive pane group updates its height when the panes stack or separate. On resize, a trailing Textarea reserves its committed rows at the current width. If typing changes its height during submission, a single supported filling viewport in an ordinary definite Column can resize in the same frame. A filling Row can pass the final height to several supported viewports when their widths resolve before submission. A default-width DataTable or Tree can sit beside a growing TextView. A definite Column can also share height across supported filling siblings, such as a TextView and a vertical VirtualList. A filling responsive pane group with definite width also fits on the edit frame in both orientations, including when an edit crosses the breakpoint. Other layouts can take a follow-up frame.

API: `cui_textarea`. [Public header](../include/cui/cui_textarea.h); [guide](TEXTAREA.md).

Additional event includes: `cui/cui_multiline_events.h`.

In retained C, set a shared size with `cui_bridge_set_design_size`. [Design sizes](DESIGN_SIZES.md#build-a-form-with-an-adjustable-size)

## TimeField

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_time_state and cui_time value; additive localized route retains cui_time_field_state_v1 and immutable borrowed locale/options.

**Interaction:** Legacy plain functions return bool after applying edits. V1 returns cui_time_field_result_v1: changed is net value mutation, status is operation outcome and validation is edit validation; optional cui_time_change_fn observes one copied aggregate after Base semantics or Styled submission.

**Usage:** Use the ordinary localized route for per-segment Tab and optional IME. Set box text defaults to share the localized segments' face, size and line height with their container. A named TimeField size sets the font size while inheriting the face and line height. The One stop per field gallery mode uses a direct C roster before dispatch. In that mode a finger pan preserves the current segment and a completed tap selects it before later input in the batch. After frame completion use cui_semantic_text_value_v1 to read the ordered field's localized committed value. An accessibility host can use cui_queue_accessibility_action with CUI_ACCESSIBILITY_FOCUS to select an eligible segment for the following ordered frame while logical focus stays on the field. Use either cui_time_handler or changed for any given side effect. Keep state, options and locale resources alive and check status and validation. Retained C can poll the copied default TimeField change using CUI_BRIDGE_VALUE_TIME_V1. Python, JavaScript, TypeScript and Rust use on_time_value_change. Go uses OnTimeValueChange. Localized configured TimeField uses its separate change queue. Both retained forms fit in definite Rows and Columns beside a growing document, with inherited typography.

API: `cui_time_field`. [Public header](../include/cui/cui_picker.h); [guide](PICKERS.md).

Additional event includes: `cui/cui_picker_events.h`.

Pure locale and domain text helpers use `cui/cui_time_text.h`. Localized C
widgets use `cui/cui_time_field_v1.h` with explicit locale and domain options.
[TimeField text values](TIME_FIELD_TEXT.md) · [Localized widget](TIME_FIELD_LOCALIZED.md)

The retained bridge uses owned records in `cui/cui_bridge.h`. Python, Node,
Go and Rust have localized examples verified from the alpha.5 packages.
Ordered dispatch with delegated segment focus uses the direct C route.
[Retained bridge](BRIDGE_TIME_FIELD_LOCALIZED.md) · [Binding coverage](binding-coverage.json) · [Runnable examples](TIME_FIELD_LOCALIZED_EXAMPLE.md)

## Carousel

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains state, geometry workspace and slide data.

**Interaction:** cui_carousel_selection_fn receives copied applied index and ID changes with input evidence when available. cui_carousel_change_fn keeps its legacy selection notification. cui_carousel_render_fn composes slides. A disabled Carousel also disables its built-in arrows and pagination.

**Usage:** Initialize capacity once, submit slides each frame and handle selected-index changes separately from slide rendering. Pass a borrowed handler to cui_carousel_with_layout_observe and the observing arrow and marker helpers for applied transitions. Base select and step also offer observed variants. In immediate C, use cui_carousel_with_basis to show several items with viewport-relative slides in either orientation. Trailing positions within floating-point rounding share one navigation stop. Use cui_carousel_with_layout and retain one cui_carousel_fit for each content-sized slide. In retained C, use cui_bridge_set_carousel_slide_fit_v1 for content sizing, cui_bridge_set_carousel_control_sizes_v1 for named arrow and marker sizes and cui_bridge_carousel_slot_create_v1 for passive control content. Use cui_bridge_carousel_adjacent_v1 and cui_bridge_carousel_step_v1 with application-owned navigation buttons. Retained slide captions inherit scoped typography within the assigned slide.

API: `cui_carousel_state_init`, `cui_carousel`, `cui_carousel_with_basis`, `cui_carousel_with_layout`, `cui_carousel_with_layout_observe`, `cui_carousel_select_observe` and `cui_carousel_step_observe`. [Public header](../include/cui/cui_carousel.h); [guide](CAROUSEL.md).

Retained API `cui_bridge_carousel_adjacent_v1`, `cui_bridge_carousel_step_v1`, `cui_bridge_set_carousel_slide_fit_v1`, `cui_bridge_set_carousel_control_sizes_v1` and `cui_bridge_carousel_slot_create_v1`. [Bridge header](../include/cui/cui_bridge.h)

## DescriptionList

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller owns item descriptors/content; no separate list model.

**Interaction:** cui_description_render_fn composes custom values; child controls provide actions.

**Usage:** Submit label/value descriptors each frame. Default horizontal labels use half their allocated cell width, up to 120 logical pixels, including in a growing Row pane. Built-in text inherits scoped typography. In retained C, use cui_bridge_set_visual_size for fixed or growing width with intrinsic height, and cui_bridge_set_design_size for a named size. In a definite Column the list can reserve its wrapped height beside a filling viewport, including inside a definite Row with an action.

API: `cui_description_list`, `cui_bridge_set_visual_size`, `cui_bridge_set_text_defaults_v2`, `cui_bridge_set_design_size`. [Public header](../include/cui/cui_description.h); [guide](DESCRIPTION_LIST.md).

## Dialog

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Immediate C retains surface, layout and child data through end_frame and borrows the frame token during the active callback. The retained bridge owns copied options and child handles.

**Interaction:** In immediate C, cui_surface_decision_fn can veto close and cui_surface_closed_fn observes closure. Retained Footer actions queue a Button click followed by the owner close result. Retained close retires child choice, menu, DatePicker, DateTimePicker, palette ColorPicker, Popover, HoverCard and Tooltip panels without changing applied values or enqueuing child dismissal events. Linux AT-SPI ScrollTo reveals mounted controls in the scrolling composed Body and preserves focus.

**Usage:** Retain surface and layout, then use cui_dialog_compose_v1 or its Base counterpart for six independent slots and current-frame sizing. Tab and Shift+Tab reveal newly focused Body controls while the Footer stays fixed. A C host can use cui_queue_accessibility_scroll_into_view_v1 for an explicit reveal. Alternatively register the styled composition with cui_root_dialog_open_composed_v1 and let Root submit it. Keep storage through end_frame and through mounted ownership. For retained C, configure the owner with cui_bridge_dialog_configure_v1, create containers with cui_bridge_dialog_slot_create_v1, and assign typed Footer actions with cui_bridge_dialog_set_action_v1. Use cui_bridge_set_responsive_panes_v1 on a named Body to stack its child layouts at the current dialog width. Closing the retained surface also retires nested confirmations in Command slots and child choice popups while preserving their values. Use cui_dialog_refinement_v2 for backdrop paint and cui_bridge_dialog_set_backdrop_v1 for retained C. Use cui_bridge_dialog_set_style_v1 for copied panel and slot refinements. The conditional POPUP shadow target uses the shared retained shadow API. Named slots and typed Footer actions are available in the five retained language builders. Retained C can observe copied named action activations with cui_bridge_poll_value_notification_v1. Python uses poll_dialog_action_notifications_v1. JavaScript, TypeScript and Rust use poll_dialog_action_notification_v1. Go uses PollDialogActionNotificationV1. Retained C can also request known built-in dismissal causes through CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1. Python uses poll_dialog_notifications_v1 for built-in causes. JavaScript, TypeScript and Rust use poll_dialog_notification_v1. Go uses PollDialogNotificationV1. Python, JavaScript, TypeScript and Rust offer on_dialog_action on named Footer Buttons and on_close_notification on the owner for typed post-step dispatch. Go offers OnDialogAction and OnCloseNotification for equivalent dispatch. In retained C, guard dismissal with CUI_BRIDGE_DIALOG_DISMISS_REQUESTS_V1, poll requests with cui_bridge_poll_collection_notification_v2 and schedule an explicit result with cui_bridge_dialog_close_v1. The five language builders omit that policy. Set a Draw V2 palette on a named Button with cui_dialog_action_surface_v2 in immediate C or cui_bridge_button_set_background_v1 in retained C. Built-in Title and Description inherit box typography. Explicit slot size or ink wins; fallback text clears Close and wraps before AUTO height placement. Native window modal services remain open. Removing a focused open retained Dialog or its containing subtree restores its eligible surviving opener without a Close event.

API: `cui_queue_accessibility_scroll_into_view_v1`, `cui_surface_init`, `cui_surface_begin`, `cui_surface_end`, `cui_surface_take_result`. [Public header](../include/cui/cui_surface.h); [guide](SURFACES.md).

Additional event includes: `cui/cui_surface_events.h`.

Additive C six-slot Base/Styled route: `cui/cui_dialog_composition.h` and
`cui/cui_dialog_composition_styled.h`; [composition guide](DIALOG_COMPOSITION.md).

## Dock

**Composition:** application model + frame composition. **Scope:** styled frame adapter + retained base model.

**State:** Application retains cui_dock, cui_dock_view and the panel registry; keep callback data alive through renderer completion.

**Interaction:** Panel render callbacks compose active content; on_event reports select, close, reorder, move, split and resize; allow_operation may veto structural actions. Retained C can use cui_bridge_dock_set_panel_closable_v1 and poll a typed close request before deciding whether to remove a panel.

**Usage:** Create the model and view once, register stable panel keys, submit cui_dock_view_render each frame and serialize the model between frames. Retained C can opt into opening, renaming and removing Item panels between steps with cui_bridge_dock_enable_live_panels_v1. Mount a panel toolbar with cui_bridge_dock_panel_toolbar_create_v1 and handle its child events in the regular queue, including Input and InputGroup Submit, addon activation, NumberInput scalar changes, Select and Combobox changes, typed Menu or DropdownButton commands, and DatePicker, DateTimePicker and palette ColorPicker changes. Pass -1 to cui_bridge_set_visual_size on either Dock axis to fill the container, including sharing a definite Row or filling a nested Column between fixed-height siblings. A growing workspace Row inside that Column passes its current height to the Dock during resize. A Dock with definite width uses the new height for tabs, nested splits and divider ranges on the edit frame when a trailing Textarea grows. Set built-in control placement per Item with cui_bridge_dock_set_panel_controls_v1. Save a retained layout with cui_bridge_dock_save_layout_v1 and restore it with cui_bridge_dock_restore_layout_v1 after recreating the same Item keys. Scope typography on a parent box for built-in tab and single-panel titles. A scoped single-panel title shortens in its current lane, preserving its baseline and full accessible name.

API: `cui_dock_view_create`, `cui_dock_view_render`, `cui_dock_view_destroy`. [Public header](../include/cui/cui_dock.h); [guide](DOCK.md), [guide](DOCK_MODEL.md).

## List

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_list_state, selected cui_id and item array.

**Interaction:** Returns changes; cui_choice_activation_fn / cui_choice_confirm_fn / cui_choice_cancel_fn handle list interaction. UTF-8 typeahead moves the option cursor without changing selection.

**Usage:** Keep item keys stable. In immediate C, submit items and selection and handle activation callbacks synchronously. In retained C, use cui_bridge_list_set_visible_rows_v1 to bound the number of visible rows. The optional per-node scrollbar style leaves selection unchanged. In retained apps, observe the selected Item after step. Built-in option and multiselect rows inherit box typography. Fixed heights and custom rows keep explicit geometry.

API: `cui_list`, `cui_bridge_list_set_visible_rows_v1`. [Public header](../include/cui/cui_choice.h) · [retained C header](../include/cui/cui_bridge.h) · [bounded retained layout](CHOICE.md#bounded-tabs-and-list-in-retained-c).

Additional event includes: `cui/cui_list_events.h`.

Set a [shared size](DESIGN_SIZES.md#retained-c-controls) with `cui_bridge_set_design_size` in retained C.

## Menu

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains menu entries and popup/menu-tree state.

**Interaction:** Returns activation and writes the activated cui_id through the action pointer; check/radio entries update caller values. cui_menu_render_fn composes custom content. UTF-8 typeahead moves focus within the current menu level. Retained C and all five language builders can poll for typed Item activation, with the final Item and available input evidence captured for the step. All five language builders can dispatch these records through optional typed handlers, with a legacy Change fallback.

**Usage:** Initialize menu-tree state once and submit stable entry IDs each frame; invoke application actions from the returned activation and action key. Escape closes one submenu level at a time. Root dismissal honors the overlay setting. A nonmodal flat Menu owns Escape from its focused trigger. Retained C styles the control box and popup independently in standard layouts, supported surface bodies and Item panels. Set a cursor on the trigger or its individual Items with cui_bridge_set_control_cursor_v1. Menu triggers and built-in flat Menu rows inherit box typography. A definite retained Row reserves the ordinary trigger’s current width. Hierarchical Menu rows have their own presentation. A retained Menu trigger reserves its height beside a filling viewport and the open menu keeps that reservation. [Shadow targets](BRIDGE_PART_SHADOWS.md#choice-controls-and-their-popup-panels)

[Cursor guide](CHOICE.md#set-cursors-on-triggers-and-items).

API: `cui_menu_tree`, `cui_menu`. [Public header](../include/cui/cui_choice.h); [guide](CHOICE.md).

Set a [shared size](DESIGN_SIZES.md#retained-c-controls) with `cui_bridge_set_design_size` in retained C.

## Popover

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_surface_state and child form/application data.

**Interaction:** Immediate C supports legacy veto and opt-in model-owned open state with typed synchronous dismissal requests. The retained secondary press can toggle the anchored panel. Retained C can opt into typed dismissal proposals and accept with an explicit owner close. Completed closure uses the separate queued CLOSE result. Retained close retires child choice, menu, DatePicker, DateTimePicker, palette ColorPicker, Popover, HoverCard and Tooltip panels without changing applied values or enqueuing child dismissal events.

**Usage:** Initialize the surface kind and open from an action. Pair end only when begin succeeds. On the opening action, applications may use cui_focus for an enabled child in that successful frame. Call cui_popover_link_trigger after the trigger and panel with the current begin result, or false when omitted. Choose CUI_POPOVER_OUTSIDE_FOCUS_KEEP_POINTER with an outside-focus begin function to preserve existing pointer focus on accepted nonmodal outside dismissal. Other closes restore the trigger. Consume result once. Use cui_popover_begin for explicit anchor/offset/arrow positioning. Arrow rendering requires a mesh-capable adapter; SDL3 and browser adapters support bounded analytic meshes with documented limits. Call cui_popover_take_secondary_press after submitting an enabled trigger to opt into right-click handling. The gallery shows outside dismissal and both trigger modes in legacy and source anchor placements. Source anchors expose all eight popup anchors, signed custom gap, arrow toggle, app/host reference rem and edge clamping. The complete C11 snippet follows the current mode. Retained Python, JS/TS, Go, Rust and C bridge builders offer optional placement, focus and a right-click toggle. Use the capability probe with older providers. See the account menus in the Popover anchor guide. Retained C can set panel appearance, paint, padding and the shared POPUP shadow target. For retained dismissal policy, enable CUI_BRIDGE_POPOVER_DISMISS_REQUESTS_V1 and poll CUI_BRIDGE_VALUE_POPOVER_DISMISS_V1. Accept via cui_bridge_set_open(app, panel, 0) after the step or leave the panel open. For immediate model-owned open state, pass a stable trigger, owner boolean and optional dismissal policy to cui_popover_begin_controlled_v1. Only submitted frames need a matching end. Persist acceptance in the app model. An open nested nonmodal Popover receives Escape while its trigger keeps focus. A dismissal guard can leave it open without routing the key to its parent. A primary press routed to a nested Popover control outside its parent panel keeps the parent open without a dismissal request. Removing a retained Popover with focus anywhere inside it restores its eligible trigger, including when a nested trapped Sheet held focus.

API: `cui_surface_init`, `cui_surface_begin`, `cui_popover_begin_controlled_v1`, `cui_surface_end`, `cui_surface_take_result`, `cui_bridge_popover_set_style_v1`, `cui_bridge_set_target_box_shadows_v1`. [Public header](../include/cui/cui_surface.h) · [controlled Popover](POPOVER_ANCHORS.md#control-open-state-in-c) · [retained C header](../include/cui/cui_bridge.h) · [retained styling](POPOVER_ANCHORS.md#style-the-retained-panel-in-c).

Additional event includes: `cui/cui_surface_events.h`.

## Resizable

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains state, slots and panel descriptors.

**Interaction:** Mouse and touch drag the handle. The focused separator responds to arrow keys. Immediate C can observe copied applied changes and commits per input.

**Usage:** Initialize slot storage and submit panel descriptors within a feasible combined min/max range. Copy each event in a submission handler and save sizes on commit. For a retained horizontal split, pass width and height -1 to cui_bridge_set_visual_size to fill the workspace allocated by a definite Row or Column. Set a TextView inside a pane to height -1 to fill below the wrapped pane title and fixed siblings. The built-in title inherits scoped typography before the viewport is sized. A single filling split before an auto-growing Textarea in a definite retained Column resizes its panes and divider on the edit frame.

API: `cui_resizable_state_init`, `cui_resizable`, `cui_resizable_observe`, `cui_base_resize_handle_observe`. [Public header](../include/cui/cui_resizable.h) · [Guide](RESIZABLE.md#observe-divider-changes-and-commits).

## Root View

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_root, plugin instance storage, registry and bound surface/notification storage.

**Interaction:** cui_root_content_fn composes application content; cui_root_copy_fn handles copy; plugins have explicit lifecycle hooks.

**Usage:** Initialize root and plugin storage, render content and facilities each frame, then dispose after use. Use cui_root_dialog_open_composed_v1 for a six-slot Dialog or AlertDialog and cui_root_dialog_close_top to request closure of the top dialog. Use cui_root_sheet_open_composed_v2 to mount a Sheet with fixed Header and Footer callbacks, the current viewport and an explicit input policy. Use cui_root_sheet_replace_composed_v2 in Root application content to switch a previously mounted Sheet while preserving its original opener. Use cui_root_render_with_notification_events to receive admitted Notification activations and completed in-app closes. For an SDL_Renderer window, opt into cui_bridge_set_window_close_guard_v1 and resolve its copied close request after the app decides.

API: `cui_root_init`, `cui_root_render`, `cui_root_render_with_notification_events`, `cui_root_sheet_open_composed_v2`, `cui_root_sheet_replace_composed_v2` and `cui_root_dispose`. [Public header](../include/cui/cui_root.h); [guide](ROOT.md).

## Scrollable

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_scroll_state offsets and supplies content/viewport dimensions.

**Interaction:** Legacy begin/end reduce scroll input. Finish accepts wheel events deferred by children and preserves the consumption status of events already considered at the same target. Optional paired observers report one applied final offset after children and finish; normalization is not evidence of user input.

**Usage:** Preserve caller offsets. Base observer begin may return false for a valid no-change pair and must still be finished. Styled observer begin returns admission: end only after true. Handlers are borrowed by finish/end; do not mix pairing layers. Pair a vertical-only auto-measured C Scrollable with cui_scrollable_end_reveal_y for a named child after reflow. Keep state writable through end_frame. Use zero when no reveal is needed. In retained C, set horizontal or two-axis scrolling and supply the content extent. Enable a keyboard Tab stop with cui_scrollable_begin_keyboard_v1 or cui_base_scrollable_keyboard_v1. Retained C uses cui_bridge_scrollable_set_keyboard_v1. The pane scrolls even with hidden bars. Set height to -1 and choose a growing, default or fixed width for a Scrollable in a definite ordinary Column. A trailing auto-growing Textarea can update or reopen its viewport and scrollbars on the edit frame. A fixed or default-height Scrollable in a definite retained preview Row reserves height beside a filling document on the resize step.

API: `cui_scrollable_begin`, `cui_scrollable_end_ex`, `cui_scrollable_end_reveal_y`, `cui_base_scrollable_events`, `cui_base_scrollable_finish_events`, `cui_scrollable_begin_events`, `cui_scrollable_end_events`, `cui_scrollable_begin_keyboard_v1`, `cui_base_scrollable_keyboard_v1`, `cui_bridge_scrollable_set_keyboard_v1`, `cui_bridge_set_scrollbar_style_v1`, `cui_bridge_scrollbar_style_supported_v1`, `cui_bridge_scrollable_set_axes_v1`, `cui_bridge_set_scroll_extent`. [Public header](../include/cui/cui_scroll.h) · [event header](../include/cui/cui_scroll_events.h) · [retained C header](../include/cui/cui_bridge.h) · [guide](SCROLL.md) · [scroll layout guide](SCROLL_LAYOUT.md) · [event guide](SCROLL_EVENTS.md) · [scrollbar guide](SCROLLBAR_APPEARANCE.md).

## Settings

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Immediate C retains page state, descriptors and values. The Settings node owns its retained C workspace.

**Interaction:** cui_setting_render_fn composes controls; cui_setting_dirty_fn and cui_setting_reset_fn implement application dirty/reset behavior. ScrollTo reveals a mounted scroll-pane control or virtual workspace navigation row without changing the selected group.

**Usage:** Initialize page/query storage; submit descriptors and implement custom fields through their render/dirty/reset functions. The default search matches Unicode lowercase substrings in titles, descriptions and keywords. Set width to -1 in immediate C or use cui_bridge_set_visual_size in retained C to fill a parent. Growing Settings uses its share of the remaining width in a definite retained Row with known pane widths, including supported content-sized label groups. A single filling Settings pane before an auto-growing Textarea in a definite retained Column fits its page and navigation on the edit frame. Retained C Settings accepts checked Select fields with leaf Item options. Use cui_bridge_set_selected before the first frame to capture the reset default. Use cui_settings_with_content to compose a description in immediate C. In retained C, use cui_bridge_settings_live_description_create_v1 to mount an independent help action, Boolean control, Input, Select or Combobox. Mounted children keep their ordinary events. An active description popup closes when the Settings pane moves. The plain item detail remains searchable and is the fallback. A sized Settings pane can be mounted in a composed Dialog Body. For a long immediate page, allocate a cui_settings_virtual workspace and call cui_settings_virtualized. Retained C enables the same viewport with cui_bridge_settings_set_virtualization_v1. Search and reset still use the full model. Style a retained Select's trigger and checked menu independently through the field handle. Scope typography to the parent for built-in Settings content headings and plain descriptions. Virtual groups remeasure when the scope or font metrics change.

Functions include `cui_settings_state_init`, `cui_settings`, `cui_settings_with_content` and `cui_settings_virtualized`. [Settings header](../include/cui/cui_settings.h) · [Events and composition header](../include/cui/cui_settings_events.h) · [Guide](SETTINGS.md)

Additional event includes: `cui/cui_settings_events.h`.

In retained C, use `cui_bridge_set_design_size` on the Settings owner to size its built-in controls. Set text defaults on the parent for built-in content headings and plain descriptions. Virtual groups remeasure when typography or font metrics change. [Design sizes](DESIGN_SIZES.md#build-a-form-with-an-adjustable-size) · [Parent layout](SETTINGS.md#fit-settings-to-a-parent-layout) · [Settings typography](SETTINGS.md#set-typography-for-the-preferences-pane)

## Sheet

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_surface_state and child form/application data.

**Interaction:** cui_surface_decision_fn may veto close; cui_surface_closed_fn and retained C's queued Close observe completion, including exit motion. take_result consumes the immediate result. Retained close retires child choice, menu, DatePicker, DateTimePicker, palette ColorPicker, Popover, HoverCard and Tooltip panels without changing applied values or enqueuing child dismissal events. Animated Sheets retire them when exit begins. Managed Styled Sheets accept direct Set Value for their resize handle through the optional Linux numeric host. The value is a width or height in logical pixels and applies before later dismissal decisions in the same input batch. Linux AT-SPI ScrollTo reveals mounted controls in the measured Styled Body and preserves focus.

**Usage:** Initialize the Sheet state, open from an action and pair end with a successful begin. Use cui_sheet_begin_composed_v2 for a fixed header, panel styling, viewport insets and an explicit modal, nonmodal or trapped-keyboard policy. The trapped-keyboard policy permits workspace pointer actions. Use cui_surface_footer_begin for fixed actions. Set box typography for the built-in title and description to wrap at the current panel width. The measured Body scrolls to newly focused controls and permits later manual scrolling. A C host can use cui_queue_accessibility_scroll_into_view_v1 for an explicit reveal. Base Sheet uses cui_base_surface_submit_body with the clipped body viewport and named content box. In retained C, configure placement, motion and input while closed. Use cui_bridge_sheet_header_create_v1 or cui_bridge_sheet_footer_create_v1 for fixed rows. Handle child activations separately from the completed Close in the existing extended event queue. Guard retained drafts with CUI_BRIDGE_SHEET_DISMISS_REQUESTS_V1 and apply an explicit result with cui_bridge_sheet_close_v1. Removing a focused open retained Sheet restores its eligible surviving opener, including a trapped Sheet inside a Popover.

API: `cui_queue_accessibility_scroll_into_view_v1`, `cui_surface_init`, `cui_surface_begin`, `cui_surface_end`, `cui_surface_take_result`, `cui_sheet_begin_v1`, `cui_sheet_present_v1`, `cui_sheet_present_nonmodal_v1`, `cui_sheet_begin_composed_v1`, `cui_base_sheet_begin_nonmodal_v1`, `cui_sheet_inset_viewport_v1`, `cui_bridge_sheet_configure_v1`, `cui_bridge_sheet_set_style_v1`, `cui_bridge_sheet_set_insets_v1`, `cui_surface_footer_begin`, `cui_bridge_sheet_footer_create_v1`, `cui_bridge_sheet_header_create_v1`. [Public header](../include/cui/cui_surface.h) · [guide](SURFACES.md#compose-a-fixed-sheet-header).

Additional includes: `cui/cui_surface_events.h` and `cui/cui_bridge.h`.

[Guard a retained draft](SURFACES.md#keep-a-draft-open-on-a-dismissal-request) · [Replace a mounted Sheet in Root](ROOT.md#replace-a-mounted-sheet)

## Sidebar

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains sidebar state/cache, entry descriptors and selected application route.

**Interaction:** cui_sidebar_content_fn composes regions. Menu-item results report activation. Enabled rows accept targeted accessibility Activate and separate Focus.

**Usage:** Initialize measurement cache, submit current entries, and update routing from menu-item events. The body reveals newly keyboard-focused mounted rows between pinned regions. Hidden scrollbars return their lane to the rows. In retained C, use cui_bridge_sidebar_slot_create_v1 to compose expanded and compact pinned regions. Pinned Buttons use ordinary Click records. Pinned Menus own their action Items and use the ordinary Menu Change with optional typed command evidence. Expanded slots also mount Input, Select, Combobox and DropdownButton with their usual notifications. The split primary action is independent of its menu commands and the selected route. Use a positive height in a composed Dialog or use zero to fill a direct fixed-height Row in immediate C. Percentage and grow widths work beside siblings. Retained C accepts Sidebar height -1 to fill a definite Row or share remaining height in a definite Column. The pinned account area moves with the rail while the body scrolls. A single filling Sidebar in a definite Column updates its pinned footer and scrollbar as a trailing auto-growing Textarea changes height. Use a pixel width. Apply box typography to built-in expanded navigation labels and group headings. Update immediate entry estimates and revisions when their typography changes. Nest body Items to group routes, read caret changes through the disclosure notification, and use the Item text to label its optional decorative SVG artwork.

API: `cui_sidebar_state_init`, `cui_sidebar`, `cui_bridge_sidebar_slot_create_v1`.
[Frame header](../include/cui/cui_sidebar.h) · [retained C header](../include/cui/cui_bridge.h)
· [guide](SIDEBAR.md).

## StatusBar

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller owns left/center/right descriptors and displayed data.

**Interaction:** cui_chrome_render_fn composes regions; child controls handle actions.

**Usage:** Submit region content each frame or create retained text Items. Built-in labels inherit box typography. A retained StatusBar in a definite Column reserves its wrapped height beside a growing viewport, including inside a content-sized footer with a caption and padding.

API: `cui_status_bar`. [Public header](../include/cui/cui_chrome.h); [guide](CHROME.md).

## Tabs

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains selected cui_id, item array and optional motion/scroll state.

**Interaction:** Returns selection changes; cui_tab_panel_fn composes selected panel content.

**Usage:** Submit tab descriptors and the selected key. In immediate C, retain scroll state and specify bar_extent for a bounded strip. Retained C uses cui_bridge_tabs_set_layout_v1 for an opt-in strip extent, both axes, manual activation and the All tabs menu. The selected panel stays outside the strip. A visible scrollbar uses the current viewport from the first overflowing frame. A bounded styled strip scrolls when a dragged tab is held near either edge. Select Enable reordering in the gallery for copyable immediate C usage. The gallery and SDL3 adapter translate Shift plus vertical-only wheel into horizontal scrolling. In retained apps, observe the selected Item after step. In immediate C, use cui_tabs_reorder_events_v1 for keyboard and optional pointer moves. Retained C enables keyboard and pointer reorder independently and polls CUI_BRIDGE_VALUE_TABS_REORDER_V1. Applications apply the copied request with cui_bridge_tabs_move_before_v1. Built-in labels share box typography for truncation and scroll range. Nonzero tracking requires a capable text provider.

API: `cui_tabs`, `cui_bridge_tabs_set_layout_v1`. [Public header](../include/cui/cui_choice.h) · [retained C header](../include/cui/cui_bridge.h) · [bounded retained layout](CHOICE.md#bounded-tabs-and-list-in-retained-c).

Event API includes: `cui/cui_tabs_events.h`.

Set a [shared size](DESIGN_SIZES.md#retained-c-controls) with `cui_bridge_set_design_size` in retained C.

## Theme

**Composition:** application model + frame composition. **Scope:** application style data; passed during frame submission.

**State:** Caller retains cui_theme value and any icon-loader user/backing storage.

**Interaction:** cui_theme_icon_loader_fn resolves icon SVG; theme selection is an application event.

**Usage:** Choose or copy a preset and pass its address to styled controls. Invalidate after changing it. Use the initialized software or SDL_Renderer query and matching V2 submission for background values. Retained C can enable SDL Draw V2 or compose a borrowed list for a caller-owned renderer with a fresh support query. Retained C can copy Draw V2 Button backgrounds. Use cui_text_weight_number to map a named C weight to its numeric value. The browser Theme preview compares Noto Sans regular and condensed widths. Register separate native family IDs with the same variable file and distinct wdth coordinates to reproduce the comparison. The retained typography example compares both widths in a native SDL window. The optional Linux native C adapter resolves installed families and generic aliases by name. General Canvas, SDL_GPU, Sokol and foreign Draw V2 access remain open.

API: `cui_theme_light`, `cui_theme_preset_get`, `cui_text_weight_number`. [Theme header](../include/cui/cui_theme.h) · [Core header](../include/cui/cui.h) · [Theme guide](THEME_GUIDE.md) · [Weight guide](TYPOGRAPHY.md#choose-a-font-weight).

Pure background values: explicitly include [`cui/cui_background.h`](../include/cui/cui_background.h)
and read [background sampling and ownership](BACKGROUND_VALUES.md). These
development APIs sample colors. Explicit [`cui/cui_draw_v2.h`](../include/cui/cui_draw_v2.h)
adds [Core V2 background transport](CORE_DRAW_V2.md); renderer paths and foreign
authoring remain pending. Maintainer-only [CPU preparation](BACKGROUND_PREPARATION.md)
is an allocation-free building block, not a renderer.

## TitleBar

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_title_bar_state and window interface binding.

**Interaction:** on_close callback handles application close; window host functions implement native window behavior.

**Usage:** Provide cui_sdl3_window_interface or an equivalent host. Decorated Cocoa windows use native traffic lights, and SDL borderless windows use client controls. Keep host/user pointers valid during calls. Scoped title labels inherit box typography and clip to the title lane. A retained TitleBar reserves its fixed height above a filling viewport on the resize frame.

API: `cui_title_bar`. [Public header](../include/cui/cui_chrome.h); [guide](CHROME.md).

## Toolbar

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller owns item/command descriptors and command user data.

**Interaction:** cui_toolbar_render_fn composes items; cui_toolbar_command.on_activate handles command activation.

**Usage:** Submit command descriptors each frame and perform application actions in on_activate. Use cui_bridge_set_design_size for a named size on a retained C node. Set box text defaults to share typography with built-in commands and retained passive Items. The default bar fits taller hosted controls under that scope. Retained Toolbar reserves its caption, standard Button, Clipboard and definite-width Input widths before a growing sibling wraps. In a definite-height Column, a Toolbar can also reserve its current height beside a filling viewport.

API: `cui_toolbar`, `cui_toolbar_command_render`. [Public header](../include/cui/cui_toolbar.h); [guide](TOOLBAR.md).

Additional event includes: `cui/cui_toolbar_events.h`.

## Tree

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains model/state, selected cui_id and borrowed node/expansion arrays and optional immutable row heights until next successful rebuild. Immediate multi-selection uses a caller-owned set and key buffer. Retained C owns the opt-in set and exposes live Item handles.

**Interaction:** cui_tree_result separates selection_changed, expansion_changed and activated key. Immediate C provides synchronous observers for each transition and invocation. cui_tree_present_interactions adds optional context request callbacks and a frame result. Retained C and all five bindings can poll typed net selection and expansion changes and opt into Item invocation records on the shared queue. Retained C can also opt into queued Item context requests. All five bindings also dispatch typed change and activation handlers on the Tree. Ordinary Change and Item Click delivery remain available. Multi-selection emits synchronous committed membership deltas before activation and keeps navigation separate from membership. Retained C queues exact membership changes and optional drag requests in the wide collection poll. Trees in a shared nonzero group can report the captured Item, destination Tree, historical anchor and placement after Step. The app owns acceptance and the move. ScrollTo reveals mounted rows or branch buttons in Styled and retained Tree without changing selection or expansion.

**Usage:** Rebuild preorder data when it changes. Submit visible rows every frame. Use cui_tree_present for passive icons or other file row content. Tree keeps its node label for semantics and UTF-8 typeahead. Use the activated key to open the application item. Tap a row or chevron to select or expand, and drag to pan an overflowing Tree. Use cui_tree_rebuild_branches for unloaded folders and busy feedback. Retained C configures branch state and appends logical children between steps. Use cui_tree_set_filter for temporary label search in immediate C or cui_bridge_tree_set_filter_v1 between retained steps. For multiple selection in immediate C, initialize caller-owned key storage and use cui_tree_present_multi. In retained C, use cui_bridge_tree_set_selection_v1 and cui_bridge_tree_get_selection_v1. Use cui_tree_reveal_item before submission to align a loaded row by key, optionally opening its ancestors. In retained C, queue a reveal with cui_bridge_tree_reveal_item_v1 between steps. Opt into drop requests, set a shared drop group for transfers, and accept a proposal with cui_bridge_tree_items_move_v1. Set explicit heights with cui_tree_rebuild_rows or cui_bridge_tree_item_set_row_height_v1. The Tree fallback remains available for other rows. Styled C and retained C accept width -1 to fit a definite column. In an ordinary definite Column, set height -1 on the sole filling Tree before an auto-growing Textarea. The Tree uses the edit frame for the viewport, visible rows, scrollbar and Item reveals. In a filling Row above the editor, width 0 keeps the Tree at its default width when a growing sibling can use the remaining space. Built-in labels use scoped typography and clip to one line while preserving their full semantic names. A fixed or default-height Tree in a definite retained preview Row reserves height beside a filling document on the resize step.

Set width to `-1` in Styled C and retained C to fit a definite inner width. Built-in labels use one clipped line and inherit box typography. Use explicit row heights and passive composition for multiline labels. [Responsive Tree guide](TREE.md#fit-the-file-tree-to-its-pane)

API includes `cui_tree_create`, `cui_tree_rebuild`, `cui_tree_rebuild_rows`, `cui_tree_row_metrics`, `cui_tree_present`, `cui_tree_reveal_item` and `cui_tree_destroy`. [Public header](../include/cui/cui_tree.h) · [Guide](TREE.md)

Event API includes: `cui/cui_tree_events.h`.

## VirtualList

**Composition:** application model + frame composition. **Scope:** styled frame adapter + retained base model.

**State:** Application retains cui_virtual_list and cui_virtual_widget_state; keyed extents live in the model and row controls remain application-owned.

**Interaction:** cui_virtual_render_item_fn composes the visible window; cui_virtual_measure_item_fn supplies intrinsic measurement; optional cui_scroll_handler observes aggregate final offsets after composition, with UNKNOWN source.

**Usage:** Capture with cui_virtual_capture_anchor before model updates and apply cui_virtual_restore_anchor before drawing again. Keep keys and extents stable during row callbacks. Use cui_virtual_list_draw_events for final-offset observation; inspect changed separately from delivered change_count and the unchanged deferred control_result. Retained C and all five language builders use complete row projections and optional anchor preservation. A filling VirtualList above an auto-growing Textarea in a definite retained Column resizes or reopens its mounted items and scrollbar in the edit frame on either axis. It can share that height with another supported filling pane such as a TextView. Retained row captions inherit scoped typography inside the configured item extents. A fixed or default-height VirtualList in a definite retained preview Row reserves height beside a filling document on the resize step.

API: `cui_virtual_list_draw`, `cui_base_virtual_list`, `cui_virtual_list_draw_events`, `cui_base_virtual_list_events`, `cui_virtual_capture_anchor`, `cui_virtual_restore_anchor`. [Public header](../include/cui/cui_virtual_scroll.h); [guide](VIRTUAL_LIST.md), [guide](VIRTUALIZATION.md), [guide](VIRTUAL_EVENTS.md). [Retained C live updates](VIRTUAL_LIST.md#live-updates-in-the-retained-c-bridge) · [Language builders](VIRTUAL_LIST.md#live-updates-from-the-language-builders)

Additional event includes: `cui/cui_virtual_events.h`.

## Chart

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains cui_chart_state, its RGBA pixel buffer/byte capacity, data arrays and resources used by options.

**Interaction:** Direct C hit testing identifies data, and tooltip, format and paint callbacks customize presentation. Retained C can opt in to copied pointer activations and independent, silent keyboard datum browsing. Enter, Space and targeted accessibility Activate report through the same typed queue. The app owns selection. Retained C can build a typed pointer tooltip during paint.

**Usage:** Submit direct C data/options each frame. For a scaled Line or Area bitmap, convert the desired logical stroke width to bitmap pixels with the scale ratio. With CUI_CHART_LAYOUT_SOURCE_POINT, set show_dots on a Line to add eight-logical-pixel series markers. Route application actions from explicit hit testing or child controls. In retained C, use cui_bridge_chart_set_model_v1 between steps to atomically copy data and the kind, including optional series, OHLC and Sankey links. Use cui_bridge_chart_set_axes_v1 for copied category density, grid and value-axis options on versioned models. Use cui_chart_with_axis_fit_v1 in immediate C or the independent AUTO_CATEGORY_V1 and AUTO_VALUE_V1 bridge flags to fit measured captions. Scoped typography reserves a category caption lane on Line, Area, vertical Bar and Candlestick. On vertical Bars, enable show_bar_values in immediate C or CUI_BRIDGE_CHART_AXES_BAR_VALUES_V1 in retained C to reserve tip clearance for signed values. Styled hover and retained activation use the adjusted plot geometry. Built-in Radar dimension labels and passive Line/Area legends use scoped typography and fit their available space. Shortened labels stay centered in their line height. On Pie, scoped typography fits single-line outside captions and their corresponding leaders together. Use cui_bridge_chart_set_tooltip_v1 for copied appearance or a borrowed typed builder. Compose a Checkbox legend for Line, Area or Radar using a source-order mask. In immediate C, pass an owned view and scratch through paint to cui_chart_project_series_v1. In retained C, use cui_bridge_chart_set_series_visibility_v1 between steps. The existing foreign builders use the scalar subset. Immediate C can pick the nearest Line, Area or Radar point with cui_chart_hit_series_v1 using a logical radius and the visible view. In retained C, optionally use cui_bridge_chart_set_series_activation_v1 to report original series slots and raw point values through the wide queue. Pointer capture and datum navigation stay independent.

API: `cui_chart`, `cui_chart_with_axis_fit_v1`, `cui_chart_with_category_fit_v1`, `cui_chart_hit_test`, `cui_chart_hit_series_v1`, `cui_chart_project_series_v1`, `cui_bridge_chart_set_series_activation_v1`, `cui_bridge_chart_set_model_v1`, `cui_bridge_chart_capture_activation_v1`, `cui_bridge_chart_set_datum_navigation_v1`, `cui_bridge_chart_set_axes_v1`, `cui_bridge_chart_set_series_visibility_v1`, `cui_bridge_chart_set_tooltip_v1`, `cui_bridge_chart_tooltip_set_title_v1`, `cui_bridge_chart_tooltip_add_row_v1`. [Public header](../include/cui/cui_chart.h) · [Retained Chart header](../include/cui/cui_bridge_chart.h) · [Guide](CHART.md)

Compose a Checkbox legend for Line, Area or Radar with a source-order visibility mask. Immediate C uses `cui_chart_project_series_v1` with caller-owned view and scratch through paint. Retained C copies the mask with `cui_bridge_chart_set_series_visibility_v1` between steps. [Series legend guide](CHART.md#compose-an-interactive-series-legend).

[Retained C dashboard example](CHART.md#open-details-from-a-retained-chart-datum).

The gallery custom tooltip toggle uses `cui_chart_tooltip_build_fn` with copied row strings. See [the callback example](CHART_TYPED_TOOLTIP.md), [point-axis layout](CHART_SOURCE_POINT_AXIS.md), [Radar title policy](CHART_RADAR_TOOLTIP_TITLE.md) and [current-frame painting](PLOT_CHART_CURRENT_FRAME.md).

## Command

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains command state, row workspace, cui_edit query and command descriptors.

**Interaction:** on_select/on_query/on_confirm/on_cancel observe synchronous interaction. Plain Up/Down move between results, while Command+Up/Down move the query caret or extend selection with Shift. An item action or the opt-in immediate C host dispatcher invokes application work before confirmation observers. The hosted event copies the app action ID and actual confirmation evidence. Retained C and all five language builders can opt into distinct Query, Selection and Item activation notifications on the existing queue. All five language builders also dispatch these records through optional typed change and confirmation handlers. Retained C uses manual polling. Legacy callbacks continue across all bindings. ScrollTo reveals a mounted result without changing the query or highlight.

**Usage:** Initialize bounded query/row storage and submit entries each frame. In immediate C use cui_command_with_actions_v1 for action IDs shared with a host keymap. Default rows look up the first focus-scoped shortcut, then the global fallback. Copy work from the typed dispatcher and process it after the frame. Use cui_command_with_actions_v2 to skip confirmation when an action retires its owner. The app owns registration and deferred lifetimes. Default search matches Unicode lowercase substrings in labels and keywords. Set width=-1 to grow inside a Dialog. Set box text defaults for query, result, heading and empty-state typography. In immediate and retained C, font style and line height apply to caret, row and hit geometry. The language builders expose size and ordinary foreground. The completed semantic snapshot publishes the final highlight on the submitted Option. The visible result also becomes the accessibility active option while the palette has keyboard focus. Custom heights use the current width in an unclipped column with a resolvable width (such as fixed, percentage or a fitting grow cap). Use cui_responsive_panes to submit fixed and flexible panes at their current widths. When layout resolves a sibling's intrinsic width, custom heights and retained Header, Footer and Empty settle on a follow-up frame. Padding that fills a definite column yields zero row width immediately. In a composed Dialog Body, a positive palette width can leave zero space for its rows. Custom row measurement must accept zero available width and return a positive height. In retained C, create groups with cui_bridge_command_group_create_v1 and pass -1 as the Command visual width to fill its parent. Use cui_bridge_set_responsive_panes_v1 on a named Header, Footer or Empty to stack its child layouts as the palette narrows. Use cui_bridge_command_item_set_action_v1 to copy a resolved shortcut and app action ID into an Item. The optional wide poll returns the ID captured on the existing Item activation. Use cui_bridge_command_set_presentation_v1 for quick actions, app-filtered results, or a borderless palette. Use cui_bridge_command_separator_create_v1 to divide results with a passive line that follows filtering. Use cui_bridge_command_set_highlight_v1 to reveal a suggested Item silently and cui_bridge_command_request_focus_v1 when opening the palette. Use cui_command_with_surfaces_v1 for frame, search and action-row fills, borders and corners. Draw V2 supports phase-specific brushes on all three parts. In retained C, use cui_bridge_command_set_part_style_v1 for copied styles and individual Item overrides. Use cui_bridge_command_set_search_background_v1 for search brushes. For single-line built-in result titles, use cui_command_with_surfaces_v2 or cui_bridge_command_set_result_text_gradient_v1 to configure paint for normal, selected and disabled states. Fitted result titles stay centered in their line height and reserve the full line for the gradient axis. ROOT and MAIN shadow targets address the frame and Item rows. Retained C uses the conditional SEARCH shadow target on the Command handle. The language builders omit the part styling setters.

API: `cui_command_init`, `cui_command`. [Public header](../include/cui/cui_command.h); [guide](COMMAND.md).

Event API includes: `cui/cui_command_events.h`.

## DataTable

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains allocated model/state, data rows/columns and any borrowed label storage. The immediate model copies padding overrides by key. Retained C copies them by source index and keeps them on same-count keyed replacement.

**Interaction:** cui_table_result reports interaction; cui_table_label_fn provides accessibility text and cui_table_cell_fn composes visible cells. On Linux, the AccessKit adapter exposes the sort direction and announces published sort changes to AT-SPI. Retained C can configure column resizing and reordering and opt into copied width and order changes in the shared queue. Retained C and all five language bindings can pin a leading prefix in display order. It also supports configurable multi-selection, copied set replacement and exact before/after sets through the collection poll. Python, JavaScript, TypeScript, Go and Rust expose the same set management and optional after-step handling. Retained C, Python, JavaScript, TypeScript, Go and Rust can add sticky numbered row headers and capture activation and context by stable row key. Row mode enables header selection.

**Usage:** Bind data when changed, submit virtual cells each frame, and handle selection/sort actions from the result. Capture with cui_table_capture_row_anchor before a live update and apply cui_table_restore_row_anchor after a successful bind. Immediate paging uses result.load_more and caller-owned request state. For a known logical count, cui_table_bind_window_v1 binds a borrowed window with optional holes. Use result.rows to request missing ranges. Loaded rows keep their real IDs and direct C events. Prioritize a pending exact keyboard destination with cui_table_window_focus_index_v1. Arrival transfers focus. The WASM Indexed inbox demonstrates this with simulated asynchronous delivery. Retained C can claim, append or cancel a page by request ID while displayed rows stay interactive. For a known logical count, retained C can claim a missing row range after layout and complete it with a copied bounded window. When a retained table should hide body rows, set its loading state to show a busy status and pause paging. Set a retained DataTable's width to -1 with cui_bridge_set_visual_size to use the definite column width during resizing. Use height -1 in an ordinary definite Column with the DataTable as its sole filling child before an auto-growing Textarea. Its visible rows, scrollbar and data requests follow the editor in the same frame. In a filling Row above the editor, width 0 keeps the table at its default width when a growing sibling can use the remaining space. Built-in text inherits scoped typography. Retained rows and automatic summary height grow, and immediate C keeps caller-supplied heights. Striped body cells alternate in model order and selection takes precedence. Wheel ticks use the Scrollable default of 48 logical pixels; mark pixel deltas scroll_precise. Enabled movable headers own touch reorder; body/nonmovable headers retain pan, and touch drops use indexed clipped-region admission. Retained C and all five language builders can compose passive content in keyed cells and source column headings. Matrix text remains the accessible name. Retained C also supports display-span groups and passive row headings, group headings and status regions. A retained keyed body cell can instead host one Button, Checkbox, Switch, Toggle, single-line Input or Select with independent focus and notifications. Input keeps its draft while suspended. Select closes if its trigger is suspended and retains the selected option. A live Row can compose ordinary controls, Select, Combobox, Menu, DropdownButton, DatePicker, DateTimePicker and palette ColorPicker in one keyed body cell. Command menus and picker popups close if sorting or pane scrolling moves their cell. Resolve each control's live address by node handle. Opt into semantic header rows and a fixed summary footer with cui_data_table_with_parts_v1. Retained C offers passive and live summary slots. Live footer controls keep their ordinary events and are disabled during loading. A bound fixed-height DataTable in a definite retained preview Row reserves its body, headings and summary beside a filling document on the resize step. [Retained row windows](BRIDGE_COMPONENTS.md#load-a-retained-datatable-row-window) · [Live footer actions](TABLE.md#keep-datatable-actions-in-the-footer) · [Summary footer](TABLE.md#add-a-fixed-datatable-summary) [Live cell layouts](BRIDGE_COMPONENTS.md#compose-controls-in-a-keyed-datatable-cell) · [ColorPicker cells](BRIDGE_COMPONENTS.md#edit-a-color-in-a-keyed-datatable-cell) · [Select cells](BRIDGE_COMPONENTS.md#choose-a-value-in-a-keyed-datatable-cell) · [Input cells](BRIDGE_COMPONENTS.md#edit-a-keyed-datatable-cell-in-c) · [Boolean cell controls](BRIDGE_COMPONENTS.md#put-a-boolean-control-in-a-keyed-datatable-cell) · [Loading state](BRIDGE_COMPONENTS.md#show-a-retained-datatable-loading-state) · [Region guide](BRIDGE_COMPONENTS.md#group-retained-c-columns-and-customize-row-and-status-content)

API: `cui_table_create`, `cui_table_bind`, `cui_table_bind_window_v1`, `cui_table_window_focus_index_v1`, `cui_table_cancel_window_focus_v1`, `cui_data_table`, `cui_table_destroy`, `cui_table_capture_row_anchor`, `cui_table_restore_row_anchor`. [Public header](../include/cui/cui_table.h); [guide](TABLE.md).

Include `cui/cui_table_events.h` for immediate observers. [Retained column guide](BRIDGE_COMPONENTS.md#resize-and-reorder-retained-datatable-columns-in-c) · [Pin columns](BRIDGE_COMPONENTS.md#pin-retained-datatable-columns-in-c) · [Retained C row headers](BRIDGE_COMPONENTS.md#enable-retained-datatable-row-headers-in-c) · [Python row headers](BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md#enable-datatable-row-headers) · [JS/TS row headers](BRIDGE_VALUE_NOTIFICATIONS_JS.md#enable-datatable-row-headers) · [Go](BRIDGE_VALUE_NOTIFICATIONS_GO.md#enable-datatable-row-headers) · [Rust](BRIDGE_VALUE_NOTIFICATIONS_RUST.md#enable-datatable-row-headers) · [Retained C multi-selection](BRIDGE_COMPONENTS.md#select-multiple-retained-datatable-rows-or-cells-in-c) · [Rust multi-selection](BRIDGE_VALUE_NOTIFICATIONS_RUST.md#select-and-archive-several-datatable-rows)

For a retained table, `cui_bridge_data_table_set_keyed` copies the matrix and
preserves the viewport during replacement. See the [keyed C bridge guide](BRIDGE_COMPONENTS.md#replace-datatable-rows-without-losing-the-viewport).

## Plot

**Composition:** application model + frame composition. **Scope:** styled frame adapter for axes, marks and bitmap views; standalone numeric and categorical models; bounded software rasterizer.

**State:** Immediate C callers retain scales, samples, paths, pixels, labels and callback state. An opted-in retained C Plot owns its viewport, samples, numeric ticks, category labels and optional mark and tooltip styles. Its keyed series own copied labels, samples, visibility and individual marks. The tooltip handler borrows its userdata through removal or reset and receives point data and a builder for the duration of the call.

**Interaction:** cui_plot_activate_fn receives validated pointer positions. The optional viewport handles Shift-drag, Ctrl-wheel, touch pan and pinch. CUI_PLOT_TOUCH_YIELD_VERTICAL offers unconsumed vertical touch pan to the host when the Y domain cannot move. Retained C can queue copied point coordinates from a pointer pick, focused keyboard activation or targeted Core accessibility Activate. Optional keyboard browsing has one Tab stop and follows source order. Keyed series activation carries the source series and point keys. Set a retained hover radius for a current-frame mouse or pen coordinate badge. cui_bridge_plot_set_tooltip_v1 and cui_bridge_plot_set_series_tooltip_v1 can build custom rows with current point data.

**Usage:** For named categories, project explicit strings with immediate Band or Point axis helpers. The Weekly deployments recipe shares a Band scale with the bars. In retained C, use cui_bridge_plot_set_axis_categories_v1 for Band or Point axes with copied labels and zero-based point coordinates. For numeric axes, cui_bridge_plot_set_axis_ticks_v1 copies authored labels and data positions. Use cui_bridge_plot_set_bars_v1 for bars and cui_bridge_plot_set_connected_v1 for a Linear, Natural or Step After line or area. Bars use the painted body for picks, while connected marks use the original sample positions. Use cui_bridge_plot_set_series_v1 to combine keyed marks and cui_bridge_plot_set_series_visible_v1 to drive a legend checkbox. Use cui_bridge_plot_set_bar_layout_v1 to group or stack the keyed Bar series. For a bitmap plot, reduce the viewport before projection, keep label text and pixels alive through rendering, and bind after submission.

API: `cui_plot_view`, `cui_plot_axis`, `cui_plot_raster`, `cui_plot_path`, `cui_plot_map`, `cui_plot_viewport_reduce_with_touch_policy`, `cui_bridge_plot_configure_viewport_v1`, `cui_bridge_plot_configure_axes_v1`, `cui_bridge_plot_set_axis_ticks_v1`, `cui_bridge_plot_set_axis_categories_v1`, `cui_bridge_plot_set_bars_v1`, `cui_bridge_plot_set_connected_v1`, `cui_bridge_plot_set_series_v1`, `cui_bridge_plot_set_series_visible_v1`, `cui_bridge_plot_set_bar_layout_v1`, `cui_bridge_plot_set_series_tooltip_v1`, `cui_bridge_plot_set_hover_radius_v1`, `cui_bridge_plot_capture_activation_v1`, `cui_bridge_plot_set_point_navigation_v1`. [Public header](../include/cui/cui_plot_view.h) · [Retained C header](../include/cui/cui_bridge_plot.h) · [Guide](PLOT.md) · [Numeric model](PLOT_MODEL.md) · [Viewport interaction](PLOT_INTERACTIONS.md)

Call `cui_bridge_plot_set_bars_v1` for vertical or horizontal bars on the same retained viewport and data. Bar bodies use the existing typed activation path. [Retained bars](PLOT_INTERACTIONS.md#show-retained-plot-samples-as-bars).
Call `cui_bridge_plot_set_connected_v1` for Linear, Natural or Step After lines and an optional fill to a numeric Y baseline. Area takes monotonic X. The original source points keep their interaction targets. [Retained Line and Area](PLOT_INTERACTIONS.md#connect-retained-plot-samples).
Use [keyed series](PLOT_INTERACTIONS.md#combine-series-in-one-retained-plot) for mixed marks with series visibility and stable datum keys. [Arrange the bars in groups or stacks](PLOT_INTERACTIONS.md#group-or-stack-retained-bars).

## Table

**Composition:** immediate frame submission. **Scope:** styled frame component.

**State:** Caller owns row/cell hierarchy and data; no retained table model is required.

**Interaction:** Composition only; child controls handle actions.

**Usage:** Submit sections, rows and cells using balanced begin/end nesting each frame. Set row colors, resolve combined widths for spans, and opt into cell-level insets and paint. In retained C, set a named size, column widths, alignment and row colors on the Table node, and spans and cell styles on cell Items. Use cui_bridge_table_cell_content_create_v1 to replace the built-in label with passive retained children while keeping the cell's accessible name. Use cui_bridge_table_section_create_v1 for explicit Header, Body and Footer groups and cui_bridge_table_caption_create_v1 for a caption below the grid. Use the checked immediate styled APIs or cui_bridge_table_set_part_style_v1 for paint on each table part. Use cui_bridge_table_cell_live_content_create_v1 for in-flow controls that keep their own events and focus. Retained C also accepts Select, Combobox, Menu and DropdownButton with Item children, plus DatePicker, DateTimePicker and palette ColorPicker. Their nonmodal popups can extend beyond the cell and use the ordinary typed events. Resolve proportional tracks with cui_table_resolve_grid_v1 or choose the same grid policy in retained C with cui_bridge_table_configure_grid_v1. Built-in retained Table cells and captions use the enclosing typography. Register a separate font family for condensed text, and set it with cui_bridge_set_text_defaults_v2. Set width -1 with cui_bridge_set_visual_size to fit a retained Table to a definite column's inner width as a responsive pane resizes.

API: `cui_table_begin`, `cui_table_begin_row_ex`, `cui_table_begin_row_checked`, `cui_table_begin_cell_styled_v1`, `cui_table_begin_section_styled_v1`, `cui_bridge_table_set_part_style_v1`. [Public header](../include/cui/cui_table.h); [guide](TABLE.md).

## TextView

**Composition:** application model + frame composition. **Scope:** styled frame component.

**State:** Caller retains state and all source/rendered/layout workspace buffers.

**Interaction:** cui_text_view_link_fn observes admitted link activations with input evidence. on_link/open_url keep their original navigation contracts. on_reveal requests host scrolling in Fit mode. Touch pans preserve selection in ordinary and shared TextViews. A tap changes selection on release. Directional drags between prose blocks in one TextView use their logical text edges, including a pointer in a line gutter. Cross-cell table drags retain visual row selection. An overflowing document is a keyboard stop with line and page scrolling even when the scrollbar is hidden. Scroll keys use the current range after a resize and consume events only when they move the document. Ordinary wheel and keyboard scroll events routed to the document apply in queue order. In a surface, a focused TextView clears its selection on Escape. After that frame, another Escape reaches the surface.

**Usage:** Initialize bounded workspace, set text on changes, then submit each frame. Reparse identical source at runtime with cui_text_view_set_format or the existing cui_bridge_set_text_view_format. Mappable Markdown and plain text selections follow the source bytes. Copy the callback-borrowed URI into bounded storage for deferred use. Set box typography for the immediate or retained C reading pane. Markup and code preserve their own emphasis and font roles. Inline style changes move with a word when it wraps. Words wider than the pane may break at grapheme boundaries. Explicit custom sizes and colors take precedence. A growing view wraps at the current width of a definite column. Use cui_text_view_with_scroll_anchor_v1 in immediate C to preserve the reading line as width or typography changes. Use cui_bridge_text_view_set_reflow_policy_v1 to choose visible-line or pixel-offset scrolling in retained C. The default keeps a line at height -1 and the offset at other heights. Line anchoring also works when a zero-sized retained pane reopens at a different width. Use width -1 with cui_bridge_set_visual_size to opt into the same layout in retained C. Set width -1 on ordinary nested reading columns to pass the width through to the document. A definite retained Row can share the remaining width among growing panes after accounting for supported fixed siblings and fitting label groups. Changes to those labels reflow adjacent TextViews in the current frame. A filling retained TextView below a responsive header also receives its current height after the header's panes align or stack. An ordinary fitting summary Column can reserve its wrapped title and measurable actions above or below the filling TextView. Leave it at its natural width within the page or assign an explicit width. A single height-filling TextView in a definite ordinary Column can resize or reopen on the frame a trailing auto-growing Textarea changes height. For tracking, use a capable native provider. With contextual color spans enabled, native syntax highlighting and streaming fades preserve the shape of each visual run. Native bidirectional text preserves paragraph direction across compatible formatting spans through reflow. A span can paint in multiple visual fragments, with separate hit regions for a split link. A fixed-height TextView in a definite retained preview Row reserves height beside a filling document on the resize step.

API: `cui_text_view_init`, `cui_text_view_set_text`, `cui_text_view_set_format`, `cui_bridge_set_text_view_format`, `cui_text_view`, `cui_text_view_with_link_events`, `cui_text_view_with_scroll_anchor_v1`, `cui_bridge_text_view_set_reflow_policy_v1`. [Public header](../include/cui/cui_text_view.h) · [TextView guide](TEXT_VIEW.md) · [Responsive layout](RESPONSIVE_LAYOUT.md#fill-the-remaining-width-beside-a-fixed-pane).

## Core layout constraints

**Scope:** Opt-in C Core only: current intrinsic Y body allocation, standalone Y clamping and fixed real overlay track/thumb boxes with independent visibility/interactivity and current final paint/hit geometry. Widths remain independent of allocated Y. Absolute children attached to their actual parent with inherited clipping can fill either axis. Existing Scrollable/Base/Dialog composition APIs and all five foreign builders remain unchanged; this is not full slot composition or general constraint closure.

**Capacity:** 32 body links, 64 total clamps (two per body) and 64 optional tracks, one per clamp; copied 80/32/48-byte records and distinct application offset destinations borrowed through end_frame. LP64 lazy payload 12856 bytes, bounded by 16 KiB; zero-opt-in legacy frames allocate none.

Read [SCROLL_LAYOUT.md](SCROLL_LAYOUT.md) and the exact declarations in
[Core public header](../include/cui/cui.h); these APIs do not change the 78-component manifest.
