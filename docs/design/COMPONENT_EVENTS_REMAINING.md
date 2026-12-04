# Remaining component event coverage

Source checkpoint: `18d3c17d` (78 frozen manifest families). Documentation-only
audit, not a parity/status promotion or a claim of 78 uniform event APIs. The
[contract](COMPONENT_EVENTS_CONTRACT.md), original [matrix](COMPONENT_EVENTS_COVERAGE.md)
and [binding audit](COMPONENT_EVENTS_BINDINGS.md) retain their historical scope;
current headers and implemented guides take precedence over their older absence
statements. No production behavior or tests changed and no runtime builds were
run for this audit. Linked tests are evidence to inspect, not newly executed proof.

## User-facing priority

Button, Input, Checkbox, Switch, Toggle, controlled double Slider, selections,
menus and completed dialog close already have additive C APIs. The remaining
objective is discoverable use and honest boundaries, rather than inventing a
new callback for every render family. Legacy shared-integer Radio and float
Slider preserve their existing transition and callback timing.
Controlled requests permit owner rejection; applied notifications do not. Enter
submission, gesture commit and completed surface close are distinct events.

Immediate handlers are submission-borrowed and payloads callback-borrowed unless
their guide says otherwise. Text/arrays require checked owned copies. Shared
metadata never establishes an unavailable cause. Context destruction, recursive
composition and freeing active storage during callbacks remain unsupported.
Surface is retained; Speech is pumped; retained models and deferred rendering
retain their longer lifetimes. None is silently retimed to end-frame.

## Exhaustive disposition (78/78)

A = additive facade exists for the stated scope; T = existing typed API with a
justified timing/lifetime exception; N = render/child composition; H = host,
resource or deferred-render exception; G = genuine gap or pending slice. A is not
full-family verification. Each family links its authoritative public header.

| Family | Class | Current boundary and next work |
| --- | --- | --- |
| [Accordion](../../include/cui/cui_disclosure.h) | A | [DISCLOSURE_EVENTS](../DISCLOSURE_EVENTS.md): Every applied expansion transition; no controlled veto added. Retained C, Python, JS/TS, Go and Rust poll typed aggregate expansion on the existing queue. Each language builder also has an optional owner handler. |
| [AlertDialog](../../include/cui/cui_surface.h) | A | [SURFACE_EVENTS](../SURFACE_EVENTS.md): Retained completed-close observer and [named Footer activations in the C bridge](../DIALOG_COMPOSITION.md#observe-a-named-footer-action-from-retained-c). Existing decision policy stays separate. All five language builders expose copied manual polls for named activations. The C bridge can [guard dismissal before close](../DIALOG_COMPOSITION.md#guard-dismissal-in-retained-c) and exposes [built-in close causes](../DIALOG_COMPOSITION.md#observe-a-built-in-close-from-retained-c). The five language builders omit the guard and explicit result setter. All five have copied typed close polls and dispatch typed Footer actions and completed closes to opt-in handlers. [Callback guide](../DIALOG_COMPOSITION.md#use-typed-callbacks-in-python) |
| [Alert](../../include/cui/cui_content.h) | A | [ALERT_EVENTS](../ALERT_EVENTS.md): coalesced completed Dismiss action after legacy visibility assignment; frame-only metadata, no per-input observer or close/veto promise. Child actions remain separate. |
| [Attachment](../../include/cui/cui_media.h) | A | [ATTACHMENT_EVENTS](../ATTACHMENT_EVENTS.md): Coalesced Open, Remove and Retry in category order after the old immediate callbacks. Retained C and five language builders support typed polling after step. All five language builders also dispatch to an optional owner handler. Retained C uses the typed poll. |
| [Avatar](../../include/cui/cui_content.h) | A | [AVATAR_EVENTS](../AVATAR_EVENTS.md): single and visible-stack per-event activation observers preserve genuine child evidence and legacy aggregate order. Legacy void Avatar remains presentational; foreign callback facades are omitted. |
| [Badge](../../include/cui/cui_components.h) | N | Rendering/container or child composition; successful submission is not activation. Child controls retain their own event contracts. |
| [Bubble](../../include/cui/cui_content.h) | N | Rendering/container or child composition; successful submission is not activation. Child controls retain their own event contracts. |
| [Button](../../include/cui/cui_components.h) | A | [CONTROL_EVENTS](../CONTROL_EVENTS.md): Per-activation Button. [ButtonGroup](../BUTTON_GROUP.md) covers immediate controlled requests and retained copied selection changes. [Retained shared segment style](RETAINED_BUTTON_GROUP_STYLE.md) preserves that event order. |
| [Checkbox](../../include/cui/cui_components.h) | A | [CONTROL_EVENTS](../CONTROL_EVENTS.md): Per-activation Button; immutable controlled Check requests, not confirmed owner changes. |
| [Clipboard](../../include/cui/cui_clipboard.h) | A | [Clipboard](../CLIPBOARD.md) observes committed writes and failed requests in immediate and retained C. In immediate C a deferred provider owns the copied bytes and resolves a ticket. Retained C uses the native provider and the wide collection FIFO. Host get/set and editing shortcuts remain distinct. |
| [Collapsible](../../include/cui/cui_disclosure.h) | A | [DISCLOSURE_EVENTS](../DISCLOSURE_EVENTS.md): Every applied expansion transition; no controlled veto added. Retained C, Python, JS/TS, Go and Rust poll typed aggregate expansion on the existing queue. Each language builder also has an optional owner handler. |
| [DropdownButton](../../include/cui/cui_choice.h) | A | [DROPDOWN_EVENTS](../DROPDOWN_EVENTS.md): Action phase then every menu command; indices can decrease across phases. |
| [Empty](../../include/cui/cui_content.h) | N | Rendering/container or child composition; successful submission is not activation. Child controls retain their own event contracts. |
| [Focus Trap](../../include/cui/cui_overlay.h) | N | Reviewed primitive exception in [checkpoint](LIFECYCLE_RESULT_EVENTS_SLICE.md): caller-owned scope begin/end is composition, not open/close lifecycle. Optional overlay-operation observer absent; Surface close separate. |
| [GroupBox](../../include/cui/cui_content.h) | N | Rendering/container or child composition; successful submission is not activation. Child controls retain their own event contracts. |
| [HoverCard](../../include/cui/cui_content.h) | A | [HOVER_EVENTS](../HOVER_EVENTS.md): Pure Base and Styled final open-model transitions; not actual visibility or animation completion. With the [opt-in focus scope](../HOVER_CARD_EXTENDED.md#put-interactive-content-in-the-card), an applied close handles focus before model observation. Retained C exposes optional desktop configuration with one existing queued Change after child composition. Child activations stay independent. Opt-in retained tap mode uses the Button handler before queue admission and retains one applied model edge. Foreign configuration remains open. |
| [Icon](../../include/cui/cui_icon.h) | H | Resource loading/style/rendering, not activation; loader users/resources follow resource lifetime. |
| [Image](../../include/cui/cui_media.h) | H | Loader/result and borrowed frame resources through render completion; no implied image activation or async load-change event. |
| [Kbd](../../include/cui/cui_content.h) | N | Rendering/container or child composition; successful submission is not activation. Child controls retain their own event contracts. |
| [Label](../../include/cui/cui_components.h) | N | Rendering/container or child composition; successful submission is not activation. Child controls retain their own event contracts. |
| [Marker](../../include/cui/cui_status.h) | N | Rendering/container or child composition; successful submission is not activation. Child controls retain their own event contracts. |
| [Message](../../include/cui/cui_message.h) | N | Passive container. Child controls in [retained C slots](../MESSAGE.md#compose-a-conversation-in-retained-c) keep their own focus and queued events. |
| [MessageScroller](../../include/cui/cui_message.h) | A | [MESSAGE_EVENTS](../MESSAGE_EVENTS.md) describes Base/Styled exact double-offset and following policy after composition. Explicit mutators stay outside immediate call-local observation. Retained C can opt into a copied offset and following-policy Change after submission while preserving the legacy offset projection. Row actions retain their own events. |
| [Notification](../../include/cui/cui_status.h) | A | [Base, Styled and Root](../STATUS_COMPONENTS.md#observe-activations-in-c) observe built-in card, action, and Close activation, recognized system responses and completed in-app removals. Custom children, including slot Menu, DropdownButton, Select and Combobox, own their events. The geometry-based middle shortcut shares completed close. [Retained C](../NOTIFICATION_COMPOSITION.md#observe-activation-and-completed-close-in-retained-c) adds typed views of activations and close causes plus opt-in Close-control activation. Language builders keep ordinary Click and Close. |
| [Pagination](../../include/cui/cui_numeric.h) | A | [NUMERIC_SELECTION_EVENTS](../NUMERIC_SELECTION_EVENTS.md): Aggregate applied page. Styled ellipsis jumps use the Menu activation index in the existing ordered reducer. Opening and dismissal leave the page unchanged. |
| [Progress](../../include/cui/cui_components.h) | N | Rendering/container or child composition; successful submission is not activation. Child controls retain their own event contracts. |
| [Radio](../../include/cui/cui_components.h) | A | [SELECTION_EVENTS](../SELECTION_EVENTS.md): RadioGroup Base/Styled transitions. [BOOLEAN_EVENTS](../BOOLEAN_EVENTS.md#standalone-radio) covers Base/Styled standalone typed requests. |
| [Rating](../../include/cui/cui_numeric.h) | A | [NUMERIC_SELECTION_EVENTS](../NUMERIC_SELECTION_EVENTS.md): Aggregate applied page/index/rating; normalization is not automatically notification. |
| [Shimmer](../../include/cui/cui_status.h) | N | Rendering/container or child composition; successful submission is not activation. Child controls retain their own event contracts. |
| [Skeleton](../../include/cui/cui_content.h) | N | Rendering/container or child composition; successful submission is not activation. Child controls retain their own event contracts. |
| [Spinner](../../include/cui/cui_content.h) | N | Rendering/container or child composition; successful submission is not activation. Child controls retain their own event contracts. |
| [Stepper](../../include/cui/cui_numeric.h) | A | [NUMERIC_SELECTION_EVENTS](../NUMERIC_SELECTION_EVENTS.md): Aggregate applied page/index/rating; normalization is not automatically notification. |
| [Switch](../../include/cui/cui_components.h) | A | [BOOLEAN_EVENTS](../BOOLEAN_EVENTS.md): Base/Styled immutable entry requests; ToggleGroup transitions are separately covered by LIST_EVENTS. |
| [Tag](../../include/cui/cui_status.h) | N | Rendering/container or child composition; successful submission is not activation. Child controls retain their own event contracts. |
| [Toggle](../../include/cui/cui_components.h) | A | [BOOLEAN_EVENTS](../BOOLEAN_EVENTS.md): Base/Styled immutable entry requests; ToggleGroup transitions are separately covered by LIST_EVENTS. |
| [Tooltip](../../include/cui/cui_content.h) | A | [HOVER_EVENTS](../HOVER_EVENTS.md): Aggregate applied open-model transition, distinct from composition admission. An immediate C group reports one final open, replacement or close per eligible frame. Omission retains no listener and delivers no synthetic close. |
| [Calendar](../../include/cui/cui_picker.h) | A | [PICKER_EVENTS](../PICKER_EVENTS.md): Aggregate applied dates/RGBA; navigation/latent HSV/popup lifecycle excluded. |
| [ColorPicker](../../include/cui/cui_picker.h) | A | [PICKER_EVENTS](../PICKER_EVENTS.md): Aggregate applied RGBA for inline pickers. [Popup](../COLOR_PICKER_POPUP.md) adds separate live changes, lifecycle and explicit confirmation in immediate and retained C. Foreign builders retain inline RGBA events. |
| [Combobox](../../include/cui/cui_choice.h) | A | [COMBOBOX_EVENTS](../COMBOBOX_EVENTS.md): Selection only; query editing and submission are not derived from selection notifications. |
| [DatePicker](../../include/cui/cui_picker.h) | A | [PICKER_EVENTS](../PICKER_EVENTS.md) and [Date-only actions](../DATE_PICKER_ACTIONS.md#observe-preset-and-clear-changes): Aggregate applied dates with Calendar forwarding and typed dates/shape for preset and clear. The [DateTime observer](../DATE_TIME_PICKER.md#observe-applied-date-and-time-changes) reports final civil selections after silent configuration and owner sync. The [single-date and range editors](../DATE_LOCALE_YEAR.md#let-users-type-a-date) accept each Enter, then report one net change with the last value transition’s evidence. [Range entry](DATE_RANGE_ENTRY.md) validates and commits both endpoints together. Base and Styled C provide [typed net popup events](../PICKER_EVENTS.md#datepicker-popup-events) for standard dates, presets/clear and DateTime. Retained C queues [typed popup events](../BRIDGE_VALUE_NOTIFICATIONS.md#observe-a-retained-datepicker-popup-in-c) after single-date or [range changes](../BRIDGE_VALUE_NOTIFICATIONS.md#pick-a-date-range-in-retained-c). [Retained locale and trigger presentation](../DATE_LOCALE_YEAR.md#localize-a-retained-picker-or-calendar-in-c) preserves canonical values and is silent. [Retained presets and Clear](../DATE_PICKER_ACTIONS.md#add-presets-and-clear-to-a-retained-datepicker-in-c) use the existing queue. A value change precedes its optional popup edge. An optional retained C date field shares the same applied selection and queue. A separate retained DateTime node reports a copied civil date and time through DATE_TIME, followed by its optional popup edge. [Retained DateTime](../DATE_TIME_PICKER.md#schedule-an-appointment-in-retained-c) Rejected drafts and identical commits are silent. [Retained date entry](../DATE_LOCALE_YEAR.md#pair-a-retained-datepicker-with-a-text-field) The standalone trigger remains caller-owned and the foreign builders keep typed dates. |
| [Editor](../../include/cui/cui_editor.h) | A | [MULTILINE_EVENTS](../MULTILINE_EVENTS.md): Aggregate revision CHANGE after whole reducer; Editor completion included, no invented cause or submit. |
| [Form](../../include/cui/cui_form.h) | N | Rendering/container or child composition; successful submission is not activation. Child controls retain their own event contracts. |
| [Input](../../include/cui/cui_components.h) | A | [TEXT_INPUT_STYLED_EVENTS](../TEXT_INPUT_STYLED_EVENTS.md): Base/Styled committed per-event text CHANGE and eligible SUBMIT; secure payload redaction. |
| [Input Group](../../include/cui/cui_form.h) | A | [INPUT_GROUP_EVENTS](../INPUT_GROUP_EVENTS.md): Addon activations plus nested Input changes/submits; custom children remain independent. |
| [NumberInput](../../include/cui/cui_numeric.h) | A | [NUMBER_EVENTS](../NUMBER_EVENTS.md): Aggregate exact-double applied change; draft revisions distinct, no inferred commit. |
| [OtpInput](../../include/cui/cui_otp.h) | A | [OTP_EVENTS](../OTP_EVENTS.md): Aggregate final borrowed text and operation/completion counts; masked redaction, no submit claim. |
| [Questionnaire](../../include/cui/cui_questionnaire.h) | A | [Persistent C observer](../QUESTIONNAIRE_OBSERVER.md) freezes bounded names, answers and Completed/Submit before the synchronous legacy callbacks. The state pointer extension requires a matching-header/library rebuild. Attached handler and caller-owned arenas stay alive until detach and in-flight returns. Base input origin is UNKNOWN. Validators and [copy-out snapshots](../QUESTIONNAIRE_SNAPSHOTS.md) keep their independent contracts. [Retained C queue projection](../QUESTIONNAIRE.md#read-typed-events-in-retained-c) covers navigation, accepted choices, completion and submission. A whole-survey payload and typed foreign builders are outside the retained projection. |
| [Select](../../include/cui/cui_choice.h) | A | [SELECT_EVENTS](../SELECT_EVENTS.md): Per-transition selection. Enabled options in the prior open popup admit targeted accessibility FOCUS and ACTIVATE with actual frame/index evidence. A full activation snapshot remains unavailable at this reducer seam. |
| [Slider](../../include/cui/cui_components.h) | A | [STYLED_SLIDER_EVENTS](../STYLED_SLIDER_EVENTS.md): Controlled double Base/Styled BEGIN/UPDATE/COMMIT/CANCEL; legacy float path stays separate. |
| [Speech](../../include/cui/cui_speech.h) | T | Typed bounded provider reports delivered by owner-thread pump only; generation/session checks and pump lifetime cannot become immediate handlers. |
| [Textarea](../../include/cui/cui_textarea.h) | A | [MULTILINE_EVENTS](../MULTILINE_EVENTS.md): Aggregate revision CHANGE after whole reducer; Editor completion included, no invented cause or submit. |
| [TimeField](../../include/cui/cui_picker.h) | A | [TIME_FIELD_EVENTS](../TIME_FIELD_EVENTS.md): Final aggregate typed time; draft/submit/cause excluded. |
| [Carousel](../../include/cui/cui_carousel.h) | A | [Immediate C](../CAROUSEL.md#observe-selection-changes-in-c) observes copied applied changes for Base navigation and Styled input and built-in controls. Legacy index notification still runs first. Low-level gesture helpers and retained builder queues keep their existing contract. |
| [DescriptionList](../../include/cui/cui_description.h) | N | Rendering/container or child composition; successful submission is not activation. Child controls retain their own event contracts. |
| [Dialog](../../include/cui/cui_surface.h) | A | [SURFACE_EVENTS](../SURFACE_EVENTS.md): Retained completed-close observer and [named Footer activations in the C bridge](../DIALOG_COMPOSITION.md#observe-a-named-footer-action-from-retained-c). Existing decision policy stays separate. All five language builders expose copied manual polls for named activations. The C bridge can [guard dismissal before close](../DIALOG_COMPOSITION.md#guard-dismissal-in-retained-c) and exposes [built-in close causes](../DIALOG_COMPOSITION.md#observe-a-built-in-close-from-retained-c). The five language builders omit the guard and explicit result setter. All five have copied typed close polls and dispatch typed Footer actions and completed closes to opt-in handlers. [Callback guide](../DIALOG_COMPOSITION.md#use-typed-callbacks-in-python) |
| [Dock](../../include/cui/cui_dock.h) | T | Typed event/panel/node, resize and transfer requests, explicit lifecycle capture/dispatch and retained descriptors. Retained C offers opt-in [close requests](../DOCK.md#confirm-before-closing-a-retained-tab) from the tab icon, shortcut or [Panel actions menu](../DOCK.md#place-the-built-in-panel-controls) with copied input evidence. The app approves removal between steps. Live-panel writes and layout restoration are silent. Explicit activation and user selection retain the existing Change queue. [Toolbar command Items](../DOCK.md#add-a-command-menu-to-a-retained-panel-toolbar) use typed copied Menu activations. A split primary action keeps its own Click. [Toolbar calendars](../DOCK.md#pick-a-date-from-a-retained-panel-toolbar) use the ordinary typed picker queue. Layout-driven popup retirement is silent and preserves committed values. |
| [List](../../include/cui/cui_choice.h) | A | [LIST_EVENTS](../LIST_EVENTS.md): Ordered ID transitions and confirmation; ToggleGroup per-item changes separate. |
| [Menu](../../include/cui/cui_choice.h) | A | [MENU_EVENTS](../MENU_EVENTS.md): MenuTree, SimpleMenu and ContextMenu forwarding implemented; opening is not command activation. |
| [Popover](../../include/cui/cui_surface.h) | A | [Controlled open](../POPOVER_ANCHORS.md#control-open-state-in-c): Immediate C has typed synchronous dismissal requests, silent owner synchronization and completed-close policy. [Retained C](../POPOVER_ANCHORS.md#guard-dismissal-in-retained-c) queues opt-in requests and keeps explicit completed Close. [Nested pointer routing](../POPOVER_ANCHORS.md#dismiss-a-nested-popover-before-its-parent) treats a routed descendant press as inside its parent. Foreign builders omit request capture. |
| [Resizable](../../include/cui/cui_resizable.h) | A | [Base and Styled C](../RESIZABLE.md#observe-divider-changes-and-commits) deliver copied per-input movement and commit notifications. The legacy retained completion keeps its borrowed live state and timing. Explicit model writes and foreign builders omit the new observer. |
| [Root View](../../include/cui/cui_root.h) | H | Retained plugin build/render/destroy/copy services and explicit dispose ordering. In styled C, [composed Sheet mounting](ROOT_COMPOSED_SHEET.md) borrows the descriptor and uses the existing Surface close and child event paths. The [native close guard](../ROOT.md#confirm-before-closing-a-native-window) is an optional SDL host request with an owning window and explicit resolution. It is separate from the retained component queue and its completed Close events. |
| [Scrollable](../../include/cui/cui_scroll.h) | A | [SCROLL_EVENTS](../SCROLL_EVENTS.md): Paired Base/Styled final-offset observer after children/finish; aggregate normalization included, no fabricated per-input transitions. Overlay, virtual and message paths remain separate. |
| [Settings](../../include/cui/cui_settings.h) | A | [SETTINGS_EVENTS](../SETTINGS_EVENTS.md): Applied navigation/built-in values/text/reset; custom controls and custom reset hooks separate. |
| [Sheet](../../include/cui/cui_surface.h) | A | [SURFACE_EVENTS](../SURFACE_EVENTS.md) covers the retained completed-close event and separate decision policy. Fixed Header and Footer Buttons report ordinary Click under their own handles. [Header composition](SHEET_HEADER.md) keeps its renderer borrowed during submission. A nonmodal inspector keeps workspace input and the same close delivery. The [trapped-focus variant](../SURFACES.md#keep-keyboard-focus-in-an-inspector) also allows outside pointer activation. Retained C can [guard built-in dismissal](../SURFACES.md#keep-a-draft-open-on-a-dismissal-request) and separately schedule a completion result. The five language builders omit the guard and explicit trapped-focus configuration. |
| [Sidebar](../../include/cui/cui_sidebar.h) | A | [SIDEBAR_EVENTS](../SIDEBAR_EVENTS.md) covers row and caret events in immediate C and nested retained C. Retained carets use the typed disclosure record and rows keep Change then Click. Section actions and enabled Item rows support targeted accessibility activation. Item Focus is independent. [Pinned Input and choices](../SIDEBAR.md#add-a-workspace-picker-or-search-box) use their ordinary typed notifications. [Pinned split actions](../SIDEBAR.md#pair-a-primary-account-action-with-a-menu) queue ordinary primary Click and copied Menu commands. |
| [StatusBar](../../include/cui/cui_chrome.h) | N | Rendering/container or child composition; successful submission is not activation. Child controls retain their own event contracts. |
| [Tabs](../../include/cui/cui_choice.h) | A | [TABS_EVENTS](../TABS_EVENTS.md): Aggregate stable-ID selection. Immediate C copies opt-in keyboard and pointer move requests. Retained C queues both with independent input switches and offers a separate silent move. Overflow and scroll lifecycle stay separate. [Keyboard reorder checkpoint](TABS_KEYBOARD_REORDER.md) |
| [Theme](../../include/cui/cui_theme.h) | H | Explicit value projection/loading and icon-loader policy; no ambient theme-change event bus. |
| [TitleBar](../../include/cui/cui_chrome.h) | H | Reviewed host-service exception in [checkpoint](TITLE_BAR_EVENTS_SLICE.md): existing perform/close hooks remain synchronous services, not confirmed OS lifecycle or value notifications. No proposed observer implemented. |
| [Toolbar](../../include/cui/cui_toolbar.h) | A | [TOOLBAR_EVENTS](../TOOLBAR_EVENTS.md): Aggregate command activation after paint/legacy callback; custom renderer opt-in. |
| [Tree](../../include/cui/cui_tree.h) | A | [TREE_EVENTS](../TREE_EVENTS.md) covers applied selection, expansion and invocation. Immediate C adds [membership deltas](../TREE_EVENTS.md#observe-selection-membership) for caller-owned multi-selection. Context requests are synchronous in immediate C and opt in to a [queue in retained C](../BRIDGE_VALUE_NOTIFICATIONS.md#retained-tree-context-requests). Retained C can also queue exact membership changes. |
| [VirtualList](../../include/cui/cui_virtual_scroll.h) | A | [VIRTUAL_EVENTS](../VIRTUAL_EVENTS.md): Base/Styled aggregate final float-offset observers; deferred rendered window remains result-only and can lag one frame. Rows own item events. |
| [Chart](../../include/cui/cui_chart.h) | A | Direct C keeps pure hit testing and paint/tooltip callbacks with borrowed frame data. The retained C model copies chart data and can [queue an opt-in owning datum activation](../CHART.md#open-details-from-a-retained-chart-datum) from an admitted primary release, focused Enter or Space, or targeted accessibility Activate. Hover, model replacement and cursor navigation are silent. The app owns selection. The [optional retained tooltip callback](../CHART.md#customize-a-retained-chart-tooltip) builds paint synchronously and keeps activation on the existing queue. |
| [Command](../../include/cui/cui_command.h) | A | [COMMAND_EVENTS](../COMMAND_EVENTS.md): Base operations and Styled forwarding implemented. Query-before-old-hook exception preserves borrowed query lifetime; cancel is separate. Immediate C can borrow a host action adapter during submission and guard confirmation against action owner retirement. Retained C can request the action ID captured on an Item activation after step. |
| [DataTable](../../include/cui/cui_table.h) | A | [TABLE_EVENTS](../TABLE_EVENTS.md): Sort, selection, set snapshots, columns, actions and ROW requests. Immediate C V2 also reports a final visible-range CHANGE and a dense paging REQUEST. [Immediate row windows](../TABLE.md#show-a-bounded-window-of-remote-rows) preserve loaded-key events and report visible logical positions in the result. Retained keyed cell Buttons, Boolean controls and single-line Inputs keep their own events. [Boolean cell contract](RETAINED_DATA_TABLE_BOOLEAN_CELLS.md) · [Input cell contract](RETAINED_DATA_TABLE_INPUT_CELLS.md). [Cell NumberInput](../BRIDGE_COMPONENTS.md#edit-a-number-in-a-keyed-datatable-cell) reports ordinary scalar changes with address lookup. [Cell command menus](../BRIDGE_COMPONENTS.md#put-a-command-menu-in-a-keyed-datatable-cell) keep their typed Item command in the existing queue with no change to grid selection. [Cell calendar pickers](RETAINED_DATA_TABLE_CALENDAR_CELLS.md) and [cell ColorPicker](RETAINED_DATA_TABLE_COLOR_CELLS.md) keep their ordinary typed values and optional popup notices. |
| [Plot](../../include/cui/cui_plot_view.h) | A | Prepaint appearance callback and hover/result. Deferred resolver/paint resources live through render completion. Direct C and the retained C viewport offer vertical touch yield while preserving the event target. Retained C offers copied scale snapshots and opt-in ACTIVATE records for admitted pointer picks with historical coordinates and for keyboard or targeted Core accessibility activation. Viewport and point navigation stay silent. [Category axes](../PLOT_INTERACTIONS.md#use-band-or-point-categories-in-retained-c) keep zero-based coordinates and existing input evidence. [Bar body picks](../PLOT_INTERACTIONS.md#show-retained-plot-samples-as-bars) use the painted rectangle and preserve the typed source point. [Connected lines and areas](../PLOT_INTERACTIONS.md#connect-retained-plot-samples) keep the existing point targets when dots are hidden. [Point browsing](../PLOT_INTERACTIONS.md#browse-points-in-retained-c) · [Point picking](../PLOT_INTERACTIONS.md#show-details-for-a-point-in-retained-c) · [Retained viewport](../PLOT_INTERACTIONS.md#add-a-viewport-to-a-retained-plot) |
| [Table](../../include/cui/cui_table.h) | N | Rendering/container or child composition; successful submission is not activation. Child controls retain their own event contracts. [Retained Table choices](../TABLE.md#put-a-choice-menu-in-a-retained-table-cell) use existing typed selection, query and command records. [Retained Table pickers](../TABLE.md#put-a-date-time-or-color-picker-in-a-retained-table-cell) use ordinary typed values and opt-in popup events. |
| [TextView](../../include/cui/cui_text_view.h) | A | [TextView link events](../TEXT_VIEW.md#observe-link-activations) report accepted primary, keyboard and accessibility evidence or raw secondary release. Selection readback and the Fit reveal host request keep their separate contracts. [Escape routing](../TEXT_VIEW.md#escape-inside-a-surface) preserves focused selection clearing and lets a later key reach the surface. |

## Updated implementation disposition

Command Base/Styled forwarding and Scrollable Base/Styled pairing are implemented. TitleBar remains an explicitly reviewed host-service exception: host dispatch success is not confirmed OS state, and existing host/close hooks already provide synchronous extension points. TextView observes link activation after the legacy hook and consumption. The Fit reveal host request keeps its original synchronous timing. The original coverage matrix remains a historical checkpoint, not a current absence claim.

[Dock toolbar editors](../DOCK.md#add-a-filter-and-numeric-limit-to-a-retained-panel-toolbar)
reuse ordinary InputGroup text, Submit and addon activation records and
NumberInput scalar changes. A toolbar layout transition cancels the old
interaction targets and preserves the editor drafts.

HoverCard and Tooltip now have final open-model observers. Focus Trap bracketing and virtual-window completion are explicitly accepted primitive/result exceptions in the [lifecycle checkpoint](LIFECYCLE_RESULT_EVENTS_SLICE.md). VirtualList now exposes aggregate final-offset observers. MessageScroller now exposes exact double-offset/following-tail observers. Deferred window completion remains result-only and is not a claimed callback API. No universal lifecycle coverage is asserted. Foreign binding allowlists remain separately bounded. The follow-up list records the original review plan; the status above supersedes completed/in-flight descriptions in that historical plan.

## Remaining review boundaries

The earlier follow-up plan has landed for Command forwarding, Scrollable,
HoverCard/Tooltip, VirtualList and MessageScroller. TitleBar and Focus Trap
retain the documented host and composition exceptions. Current classification
is A53, N18, H5, T2, G0 across exactly 78 families. This is a
**disposition count**, not uniform event semantics or complete family parity.

Further work must target demonstrated application needs rather than repeat those
slices. Deferred virtual-window/render completion stays result-only; applied
notification is not a controlled request or veto. Optional visibility observers
describe the open model, not pixels or animation completion. Retained Carousel,
Notification, Questionnaire, Resizable, Dock and Speech keep their explicit
registration/pump/user-lifetime rules. A future metadata adapter must separately
preserve those rules and existing mutation/ordering behavior.

Foreign binding coverage below remains narrower than direct C. Full platform and
accessibility acceptance also remains separate from headless event evidence. Each
future behavior change needs strict public headers, legacy comparisons, owned-copy
and ordering tests plus private-display CTest; no desktop or GPU proof is implied.

## Binding coverage is a separate axis

[Initial V1](../BRIDGE_NOTIFICATIONS.md) exposes CLICK, audited boolean/table and
surface-close views. [Opt-in values](../BRIDGE_VALUE_NOTIFICATIONS.md) add only:

- SCALAR: Slider, NumberInput, Rating, Pagination.
- TEXT: Input, Textarea, Editor, InputGroup.
- SELECTION: RadioGroup, Tabs, Select, List, Stepper.
  [Retained owner callback checkpoint](RETAINED_SELECTION_CALLBACKS.md)

Python, JS/TypeScript, Go and Rust have owning manual value polls documented in
those guides. They preserve the existing shared queue, aggregate producer timing,
full historical handles and uint64 frames, bounded capacity negotiation, optional
symbol availability and LEGACY downgrade. Rust static builds require their paired
SDK; dynamic availability does not promise mismatched static-library compatibility.
These are applied bridge notifications, not exports of the new synchronous C
request handlers, per-transition C selection observers or Slider gesture phases.
No foreign synchronous rejection, callback auto-fanout or independent queue exists.

The retained [ButtonGroup](../BUTTON_GROUP.md) adds a separate owning poll view
on the same FIFO. All five builders support joined actions and committed Single
and Multiple selection, legacy Clicks, manual polling, and typed callbacks.
The immediate controlled request remains available in C. The group change copies
the committed selection and reports source and event index when present.

The retained [ComboBox view](../BRIDGE_VALUE_NOTIFICATIONS.md#combobox-change-reasons)
adds an opt-in reason to the existing query and selection records in C and
all five language builders. The ordinary value polls retain their existing
LEGACY ComboBox view. All five language builders also dispatch both reasons
through a typed owner handler with ordinary Change fallback. Retained C uses
manual polling. [ComboBox callback checkpoint](RETAINED_COMBOBOX_CALLBACKS.md)
The retained [Menu and DropdownButton poll](../BRIDGE_VALUE_NOTIFICATIONS.md#menu-and-dropdownbutton-command-activations)
provides an opt-in ACTIVATE view of the aggregate CHANGE record in C and all
five language builders. Each builder also dispatches this view through an
optional typed command handler, with the original CHANGE available as a fallback.
The [shared typed stream](../BRIDGE_VALUE_NOTIFICATIONS.md#read-one-typed-interaction-stream)
is available in retained C and all five language builders. It offers opt-in
typed Calendar and DatePicker dates, default TimeField times and ColorPicker
RGBA. All five language builders also dispatch them through optional typed
owner handlers. Retained C uses manual polling and adds owned DatePicker ranges with a typed queue snapshot. Foreign range and popup authoring and decoding remain open. [Picker callback checkpoint](RETAINED_PICKER_CALLBACKS.md) · [Retained range checkpoint](RETAINED_DATE_PICKER_RANGE.md)
Initial V1 provides applied Checkbox, Switch and Toggle values in retained C
and all five language builders. Each language builder also dispatches an
optional typed owner handler with ordinary Change fallback.
[Boolean callback checkpoint](RETAINED_BOOLEAN_CALLBACKS.md)
All five language builders dispatch typed scalar snapshots for Slider,
NumberInput, Rating and Pagination. Retained C uses the shared typed poll.
SliderModel uses its request and receipt path.
[Scalar callback checkpoint](RETAINED_SCALAR_CALLBACKS.md)
The [plain-text callback checkpoint](RETAINED_TEXT_CALLBACKS.md) audits Input,
Textarea, Editor and InputGroup. All five language builders dispatch typed
owner handlers.
Retained C and all five builders have the manual TEXT poll.
All five language builders also dispatch typed single-selection owner
handlers. Retained C uses manual SELECTION polling.
[Selection callback checkpoint](RETAINED_SELECTION_CALLBACKS.md)
The same stream exposes [Command reasons and input evidence](../BRIDGE_VALUE_NOTIFICATIONS.md#command-query-selection-and-activation)
in retained C and all five language builders. Each language builder also has
separate post-step handlers for changes and confirmations, with ordinary
Change and Item Click as fallbacks.
[Command callbacks](RETAINED_COMMAND_CALLBACKS.md)
[Grouped retained C palettes](../COMMAND.md#group-a-retained-c-command-palette)
reuse this queue with stable action handles and passive headings.
The same runtimes expose
[Tree selection and expansion](../BRIDGE_VALUE_NOTIFICATIONS.md#tree-selection-and-expansion).
Retained C and all five language bindings also expose
[opt-in Tree row activation](../BRIDGE_VALUE_NOTIFICATIONS.md#tree-row-activation).
All five language bindings dispatch both through owner handlers on the shared
FIFO. Retained C uses the typed poll.
[Tree callback checkpoint](RETAINED_TREE_CALLBACKS.md)
[Input and InputGroup submits](../INPUT_SUBMIT.md) are opt-in in retained C
and all five language bindings. The builders support post-step callbacks
and manual typed polling over the same queue. Existing aggregate Change
delivery continues.
Retained Settings Select fields expose applied and reset values through
SELECTION. Page navigation, Sidebar, Dock and other unaudited producers
retain their existing tags. [Settings dropdown guide](../SETTINGS.md#add-a-dropdown-to-retained-settings)
[Picker contract](../BRIDGE_VALUE_NOTIFICATIONS.md#typed-picker-changes)
Retained C Input and InputGroup can opt into masking with typed and legacy
queue redaction. Settings and the foreign language builders use the plain
contract. [Password field checkpoint](RETAINED_PASSWORD_INPUT.md)
Bridge Item slot/generation handles have their own representation, separate
from Core IDs. C selection intermediate transitions and query/submit reasons cannot be
recovered by parsing the existing final JSON payload.

The next binding slices should audit actual enqueue producers individually,
capture typed data at enqueue without JSON parsing, negotiate categories on the
same queue, and test real queued UI input separately from synthetic protocol
fixtures. Preserve old/new polling interleave, FIFO/capacity atomicity, removal and
historical generations, malformed-tag failure, older-library no-drain, UTF-8
ownership and numeric precision in every language. A new C facade alone does not
close any of these binding gaps.

## Verified delivery checkpoints

The Scroll/Command/Sidebar checkpoint at `5da9648f` passed the warning-enabled
native build and all **292/292** CTest cases through the private-display wrapper
(87.12 seconds). Scroll additionally passed 5/5 WASI and 5/5 ASan/UBSan cases.
The subsequent Hover Base/Styled and standalone Content dependency changes passed
6/6 applicable native cases, 5/5 ASan/UBSan cases, 4/4 WASI suites, strict generated
all-implementation C11 syntax, 11/11 documentation tests and 11/11 skill tests.
This is broad baseline plus focused subsequent proof, not a claim that the earlier
292-case run included APIs added afterward. All 78 manifest entries remain intact.

The separately rebuilt optional async host example passed 5/5 deterministic offline
cases at `5da9648f`, including actual SDL frames and pending-work shutdown under
private Xvfb. Cancellation means immediate logical invalidation plus cooperative
transport cancellation subject to configured timeouts, not a hard real-time abort.
No networking or worker pool was added to Core. Unsupported GPU hardware and
physical macOS/Wayland behavior remain outside this headless proof.

Go/Rust owning notification integration also passed a fresh 52/52-case run after
the Command/Sidebar/InputGroup fixes and before Scroll/Hover additions. That proof
includes actual older-library no-drain behavior and static/dynamic SDK cases; it
neither exports the newer native observers nor implies foreign synchronous request
acceptance. Binding omissions above remain explicit. No new hash-pair claim is
made for that run.
