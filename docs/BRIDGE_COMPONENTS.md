# C bridge component coverage

Retained C apps can opt into Draw V2 on SDL_Renderer or compose for a
caller-owned software target. [Retained Draw V2 guide](BRIDGE_DRAW_V2.md)

The bridge ABI remains version 1. Existing numeric enum values, option layout,
event layout, and functions are unchanged. New kinds are appended.

Input, Textarea, Editor, Input Group and NumberInput can reserve individual
editing key combinations per field in retained C, Python, JavaScript,
TypeScript, Go and Rust.
[Keyboard configuration](INPUT.md#default-keyboard-editing)
· [Retained Input and InputGroup submits](INPUT_SUBMIT.md)

| Kind | Native CUI renderer | State and events | Current limit |
| --- | --- | --- | --- |
| Row, Column | `cui_begin_box` | Gap, padding, alignment, sizing and scoped typography | One root, depth 128. [Layout](RESPONSIVE_LAYOUT.md#set-padding-and-alignment-in-retained-c) · [Text defaults](TYPOGRAPHY.md#share-defaults-in-a-retained-ui) |
| Label | `cui_label` | Copied UTF-8 text | Inherits scoped typography. [Retained C layout](LABEL.md#align-a-retained-label-at-its-allocated-width) · [Retained C gradient paint](LABEL.md#paint-a-retained-heading-with-a-gradient) |
| Button | `cui_button_focus_ex`, `cui_button_group_focus_ex` | Copied text, queued click, optional keyboard focus paint. C and all five language builders support joined action and selection groups with copied group changes. | [Focus options](#choose-focus-paint-for-a-retained-button) · [ButtonGroup guide](BUTTON_GROUP.md) |
| ButtonGroup | `cui_button_group_focus_ex` | Joined Button children, shared orientation and focus, action or single/multiple selection | Same FIFO as Button Clicks. C supports [shared segment style](BUTTON_GROUP.md#share-segment-styles-in-retained-c) and [wrapping and shell styling](BUTTON_GROUP.md#style-the-retained-group-shell). [Copied Change notifications](BUTTON_GROUP.md#retained-single-and-multiple-selection-in-c). |
| Checkbox | `cui_checkbox` | checked, change, disabled | Boolean only |
| Radio | `cui_radio_present` | checked, change, disabled, optional animated selection | Standalone radio; use RadioGroup for exclusivity |
| Switch | `cui_switch_ex` | checked, change, disabled | Boolean only |
| Toggle | `cui_toggle` | checked, change, disabled | Boolean only |
| Slider | `cui_slider` | value, range, step, change, disabled | Float native precision |
| SliderModel (C, Python, JavaScript, TypeScript, Go, Rust) | `cui_styled_slider_model_events_v1` | Owned double Single/Range with a separate copied request FIFO and explicit receipt acceptance. Retained C accepts [copied palettes](SLIDER_PALETTE.md#use-a-palette-on-a-retained-slider) and per-part Draw V2 brushes. Native numeric adapter opt-in, V2 rendering and typed-part shadows remain open in the language builders. | [Exact contract](BRIDGE_SLIDER_MODEL.md) · [Python](PYTHON_SLIDER_MODEL.md) · [JavaScript and TypeScript](NODE_SLIDER_MODEL.md) · [Go](GO_SLIDER_MODEL.md) · [Rust](RUST_SLIDER_MODEL.md) |
| Progress | `cui_progress` | value in [0,1] | Width fixed at 160 |
| Badge | `cui_badge`, optional `cui_badge_ex` and `cui_badge_with_icon` | Legacy text pill, or a configured count, dot or artwork indicator around retained children | Configured Badge preserves ordinary child actions and reports current indicator geometry. [Retained C guide](BRIDGE_BADGE.md). |
| Input | `cui_input_ex` | per-node edit model, text, change, disabled. Options for width, height, design size, read-only, alignment and a placeholder in C, Python, JavaScript, TypeScript, Go and Rust. | [Input guide](INPUT.md#configure-retained-input-in-c). 4096 UTF-8 bytes each for text and placeholder. Retained C supports [redacted password fields](INPUT.md#mask-a-retained-c-password-field). |
| Textarea | `cui_textarea` | Per-node multiline edit model, copied text changes, disabled, optional width, row sizing, wrapping, read-only and Tab policy in C and all five language builders | 4096 UTF-8 bytes, 512 layout lines. [C](TEXTAREA.md#configure-a-retained-textarea-in-c) · [Python and JS/TS](TEXTAREA.md#configure-a-retained-textarea-in-python-or-javascript) · [Go and Rust](TEXTAREA.md#configure-a-retained-textarea-in-go-or-rust). |
| NumberInput | `cui_number_input` | per-node numeric editor, value, range, step, change, disabled | Finite values; 127-byte draft |
| Collapsible | `cui_collapsible`, optional `cui_collapsible_present` | open state, change, disabled | Child subtree is panel. [Retained C presentation](#style-retained-accordion-and-collapsible-from-c). |
| Alert | `cui_alert` | copied title/message, optional severity | [Theme severity](ALERT_BUBBLE_GUIDE.md#choose-severity-in-retained-c) |
| Bubble | `cui_bubble` | copied message, optional severity | [Theme severity](ALERT_BUBBLE_GUIDE.md#choose-severity-in-retained-c) |
| RadioGroup | `cui_radio_group_present_with_content` | selected Item, description, change, disabled, optional animated selection and decorative children | Up to 64 Items |
| Tabs | `cui_tabs` | selected Item, change, disabled | Up to 64 Items. Item subtree is the panel. [Bounded retained strip](CHOICE.md#bounded-tabs-and-list-in-retained-c). |
| Accordion | `cui_accordion`, optional `cui_accordion_present` | per-Item open state, change, disabled | Up to 64 Items. [Retained C presentation and opening policy](#style-retained-accordion-and-collapsible-from-c). |
| Item | Composite descriptor | label, disabled, optional panel children | Must belong to group |
| Select | `cui_select` | selected Item, change, disabled | Up to 64 Items; viewport is app surface |
| ComboBox | `cui_combobox` | query edit model, selected Item, change, disabled. Opt-in [query and selection reasons](BRIDGE_VALUE_NOTIFICATIONS.md#combobox-change-reasons) in retained C and the builders. | Up to 64 Items, 4096 UTF-8 query bytes |
| DropdownButton | `cui_dropdown_button` | action click, selected menu Item, change, disabled. Retained C and all five bindings can opt into [Item activations](BRIDGE_VALUE_NOTIFICATIONS.md#menu-and-dropdownbutton-command-activations). | Up to 64 leaf menu actions |
| Dialog | `cui_surface_begin`, `cui_dialog_compose_v1` | open, close result, child body, optional six-slot layout in C | [Retained C composition](DIALOG_COMPOSITION.md#compose-a-retained-c-dialog) |
| AlertDialog | `cui_alert_dialog`, `cui_dialog_compose_v1` | open, accept/cancel/close result, optional six-slot layout in C | [Retained C composition](DIALOG_COMPOSITION.md#compose-a-retained-c-dialog) |
| Sheet | `cui_surface_begin`, `cui_sheet_begin_composed_v1`, `cui_sheet_present_v1`, `cui_sheet_present_nonmodal_v1` | Open, queued Close and scrolling child body. Retained C can choose the edge, thickness, dismissal, motion, panel and backdrop style, and viewport insets. Use `CUI_BRIDGE_SHEET_NONMODAL_V1` for a persistent inspector. Use fixed Header and Footer Rows for titles and actions, and a conditional POPUP shadow for the panel. | Defaults to an immediate modal left-edge Sheet. [C drawer example](SURFACES.md#configure-a-retained-sheet-in-c) [Guard a draft](SURFACES.md#keep-a-draft-open-on-a-dismissal-request). |
| Popover | `cui_surface_begin`, `cui_popover_begin_with_outside_focus` | open, close result, anchor, child body, optional placement and focus | Anchor must be a live node. [Account menu and options](POPOVER_ANCHORS.md#retained-account-menu) |
| Tooltip | `cui_tooltip` | native hover lifecycle, open/close change, disabled, [scoped text](CONTENT.md#fit-centered-text-on-a-retained-tooltip) | Anchor must be a live node |
| HoverCard | `cui_begin_hover_card` | native hover lifecycle, open/close change, disabled, child body | Anchor must be a live node |
| Avatar | `cui_avatar` | copied name, size | Initials avatar |
| Bubble | `cui_bubble` | copied message | Default variant |
| Empty | `cui_empty` | copied title/description, width | Static state |
| GroupBox | `cui_begin_group_box` | copied title, width, child tree | Native group container |
| Kbd | `cui_kbd` / `cui_kbd_ex` | Copied literal or typed single stroke, platform key labels, plain and outline modes, optional accessible label | [Retained C and language builders](KBD.md#show-a-shortcut-in-a-retained-ui). Custom box, typography and text paint are immediate C. |
| Skeleton | `cui_skeleton`, optional retained presentation | Legacy fixed dimensions and responsive sizing, styling and wake hints in [Python](PYTHON_SKELETON.md), [JS/TS](NODE_SKELETON.md), [Go](GO_SKELETON.md) and [Rust](RUST_SKELETON.md) | Direct C palette lookup, custom easing and full Core box descriptor |
| Spinner | `cui_spinner_ex` | Opt-in rotation, sizes, color, built-in easing and motion samples | C and language builders support catalog icons and optional shared Icon artwork. [Spinner guide](SPINNER.md) |
| Tag | `cui_tag` | copied text | Default style |
| Marker | `cui_marker` | copied text, retained state | Single text child |
| Shimmer | `cui_shimmer_text` | copied text, retained state | Single line |
| List | `cui_list` | selected Item, change, disabled | Up to 64 Items. [Optional visible-row limit](CHOICE.md#bounded-tabs-and-list-in-retained-c). |
| Menu | `cui_menu` | menu Item action, change, disabled. Retained C and all five bindings can opt into [Item activations](BRIDGE_VALUE_NOTIFICATIONS.md#menu-and-dropdownbutton-command-activations). | Up to 64 leaf actions |
| Pagination | `cui_pagination` | current page, total, change, disabled | One-based page, total <= 1,000,000. The retained bridge and language bindings add sizing, wrapping, page budgets, jump menus and localized navigation. [C](#configure-a-retained-pager-from-c) · [Python](BINDING_BUILDERS.md#configure-pagination-from-python) · [JS/TS](BINDING_BUILDERS.md#configure-pagination-from-javascript-and-typescript) · [Go](GO_BUILDERS.md#configure-pagination-from-go) · [Rust](RUST_BUILDERS.md#configure-pagination-from-rust). |
| Rating | `cui_rating`, `cui_rating_present` | Value, maximum, queued change and disabled. Opt in to half steps, shared sizing, color and SVG masks. | Maximum 10. [Retained C example](#configure-a-retained-rating-from-c). |
| Stepper | `cui_stepper`, `cui_stepper_visual_navigation`, `cui_stepper_present` | Selected Item, status, aggregate change, disabled, shared size and copied RGBA Item icons. Choose fixed connectors, Fill, Wrapped Fill or Centered Fill with an explicit axis. | Up to 64 Items. Visual selection paints on the next submission. Synchronous controlled requests and custom indicator palettes use the immediate C API. |
| DescriptionList | `cui_description_list` | Item label/value pairs | Up to 64 Items, default columns |
| Scrollable | `cui_scrollable_begin/end_ex` | Child tree, viewport and extents, axis choice, vertical offset changes, disable scrolling | [Per-node scrollbar style](SCROLLBAR_APPEARANCE.md#set-a-style-on-one-retained-c-viewport) and [Linux AT-SPI value adjustment](SCROLL.md#adjust-a-scrollbar-with-assistive-technology). |
| StatusBar | `cui_status_bar` | Item labels in left/center/right regions | Set Item step status to 0/1/2 for region |
| Toolbar | `cui_toolbar` | Item child controls, inherited disabled state | Up to 64 Items; child controls own actions |
| TitleBar | `cui_title_bar` | Item text labels, retained title state | No native window host controls |
| Icon | `cui_icon_named`, optional `cui_icon` | Legacy catalog name and dimensions, or a shared owned resource and full copied Icon options | An unknown legacy name fails the frame. A configured Icon reports its own artwork error separately. [C presentation guide](BRIDGE_ICON_PRESENTATION.md). |
| Message | `cui_message` | Copied body/header, width | Incoming filled bubble, one body |
| Attachment | `cui_attachment` | Copied labels, transfer status and fractional progress. Optional named sizes, metadata styles, axis and decoded previews in C and the language builders | Retained C can queue built-in Open, Remove and Retry. The application owns file operations. [Presentation and examples](#configure-a-retained-attachment-from-c) · [Actions](ATTACHMENT_EVENTS.md#retained-actions) |
| Image | `cui_image` | Owned RGBA8 pixels, revision, description, size | At most 16 MiB; no path, URI, animated loader |
| Tree | `cui_tree_events` | 64 flat Item records with preorder depth, [typed selection and expansion](BRIDGE_VALUE_NOTIFICATIONS.md#tree-selection-and-expansion), and [opt-in row activation](BRIDGE_VALUE_NOTIFICATIONS.md#tree-row-activation) in retained C and all five bindings | Item step status is depth 0..63. Retained C supports [lazy loading and logical-child insertion](TREE.md#load-a-retained-c-folder) and [label filtering](TREE.md#filter-a-retained-tree-from-an-input). Custom row content remains open. Retained C supports [multiple selection](TREE.md#select-files-in-a-retained-c-tree) and [keyed reveal](TREE.md#reveal-a-retained-c-item). |
| TimeField | `cui_time_field` | HH:MM:SS state, keyboard change, copied event text, disabled | 24-hour fixed format |
| ColorPicker | `cui_color_picker` | Packed RGBA, hue/plane/alpha input, copied hex event text, disabled | Default picker, no custom palette |
| Calendar | `cui_calendar` | Single selected date, pointer/keyboard change, disabled | Default English labels, one month |
| DatePicker | `cui_date_picker` | Retained popup, single selected date, open state and copied change text | Default English labels, no range mode |
| OtpInput | `cui_otp` | Owned value buffer, target length, text input and copied change text, disabled | 1..256 cells, 4096 UTF-8 bytes; default six cells |
| Form | `cui_form` | Item field labels/descriptions, child controls, inherited disabled state | Up to 64 fields; no built-in validation or nested Form |
| Input Group | `cui_input_group` | Owned editor, Item button addons, alignment, copied text/change, disabled | Up to 64 addons. Item step status 0..3 selects position. Retained C supports [redacted password fields](INPUT.md#mask-a-retained-c-password-field). |
| Notification | `cui_notifications` | Shared retained in-app stack with copied title/message, Body and Actions slots or a single Button action, timed dismissal and queued Click and Close | Up to 128 active cards. The retained capability query reports eligible descendants, including fitted Menu, DropdownButton, Select and Combobox lists. OS delivery is available through immediate C host hooks. [Retained Notification guide](NOTIFICATION_COMPOSITION.md) |
| Focus Trap | `cui_begin_focus_scope` | Modal scope around child nodes, explicit open state, pointer/focus exclusion outside scope | Child content only; no backdrop or automatic close |
| MessageScroller | `cui_message_scroller` and `cui_message` | Up to 64 Item message records, native virtualized viewport, retained scroll/follow, Item sender/body and direction, copied scroll CHANGE | Fixed default bubble style; no host message store or custom row callback |
| Carousel | `cui_carousel` / `cui_carousel_with_basis` | Up to 64 Item slides, [optional slide basis, axis, looping and controls](CAROUSEL.md#retained-slides), wheel/drag/key navigation, retained selection, copied selected Item CHANGE, disabled | Text and child content. Nested Carousel and custom control content remain open. |
| Resizable | `cui_resizable` | Up to 64 Item panels with native draggable handles, retained sizes, fixed or [fill width](RESIZABLE.md#fit-a-split-to-the-current-container), copied resize CHANGE, disabled | Horizontal split, default min 100px; no hidden panels or custom handle appearance |
| TextView | `cui_text_view` | Owned Markdown/HTML/plain document parser, native read-only selection, copied selection CHANGE, plain copy, disabled | Source up to 4096 bytes; bounded parser workspace, no image/URL callbacks or host clipboard |
| Editor | `cui_editor` | Owned multiline UTF-8 model, native line-numbered editing, copied text CHANGE, language label, disabled state and SDL keyboard clipboard | 4096 UTF-8 bytes and 512 layout lines. Host syntax highlighting, completion, search and custom clipboard callbacks remain open. |
| Chart | `cui_chart` | Copied data, scalar readback, disabled and a stock hover tooltip. The [retained C model](CHART.md#build-a-retained-chart-with-copied-data) adds multiple series, Radar, Candlestick and Sankey, and [opt-in typed datum activations](CHART.md#open-details-from-a-retained-chart-datum) for pointer, keyboard and targeted accessibility input. | Up to 64 labeled points and 512×512 pixels. Foreign builders offer single-series Line, Area, Bar and Pie. A [typed tooltip builder and copied appearance](CHART.md#customize-a-retained-chart-tooltip) are available in retained C. Set [category and value axes](CHART.md#configure-axes-on-a-retained-chart) on a versioned model. |
| Table | `cui_table_begin_ex`, checked row/cell APIs | Item rows and nested cell Items with copied text, native table semantics and layout; first row is header. C accepts optional column widths, alignment, spans and per-cell insets and paint. [Table guide](TABLE.md) | Up to 64 rows and 64 logical columns per row. Cells render copied text. Use DataTable for sorting, selection and virtualization. |
| DataTable | `cui_data_table` | Copied matrix, virtualized viewport, optional keyed replacement, row/column/cell selection, sortable headers, cell/state/bounds queries, copied CHANGE snapshots and optional near-end polling | Up to 32 rows through ordinary setters or 10,000 via opt-in C, Python and JS/TS APIs, 16 columns and 128 UTF-8 bytes per header or cell, caller-owned sorting and page delivery |
| Plot | `cui_plot_dots` | Copied up to 256 Cartesian (x,y) samples. The [retained C viewport](PLOT_INTERACTIONS.md#add-a-viewport-to-a-retained-plot) adds axes, grid, pan, zoom, reset, and [pointer tooltips](PLOT_INTERACTIONS.md#customize-the-retained-pointer-tooltip) with stock coordinates or custom rows. [Authored ticks](PLOT_INTERACTIONS.md#label-retained-plot-axes) place app labels in numeric data space. [Band and Point axes](PLOT_INTERACTIONS.md#use-band-or-point-categories-in-retained-c) copy labels and project indexed coordinates. Choose dots, [bars](PLOT_INTERACTIONS.md#show-retained-plot-samples-as-bars) or [a line or area](PLOT_INTERACTIONS.md#connect-retained-plot-samples). Opt-in [point browsing](PLOT_INTERACTIONS.md#browse-points-in-retained-c) shares typed activation with pointer picking. | Coordinates within ±16384. Custom paths, arbitrary keys and multiple series use immediate C. Language builders expose pixel-coordinate Plot. |
| Command | `cui_command` | Owned UTF-8 query editor, native keyword filtering, keyboard and pointer selection. [Retained C groups and fill-width palettes](COMMAND.md#group-a-retained-c-command-palette) use the same [typed events](BRIDGE_VALUE_NOTIFICATIONS.md#command-query-selection-and-activation) as flat actions. | One group level and 64 total heading and action slots. Item detail is one keyword string. Custom rows use immediate C. The application owns action dispatch. |
| VirtualList | `cui_virtual_list_draw` | Up to 64 keyed Item rows, native overscanned vertical viewport, wheel/keyboard scroll, copied offset CHANGE, visible Item bounds, disabled | Fixed 32px rows, vertical only; no intrinsic row sizing or host data provider |
| Sidebar | `cui_sidebar`, `cui_sidebar_menu` | Up to 64 Item actions, collapsible rail, copied selected CHANGE and Item CLICK, open state and disabled | Retained C [expanded and compact pinned regions](SIDEBAR.md#pin-a-header-and-account-footer-in-retained-c), nested Items, independent disclosure changes and one decorative Icon per Item. |
| Theme | `cui_theme_preset_count`, `cui_theme_preset_name`, `cui_theme_preset_get` | Enumerate native palettes, copy preset names, select a palette per bridge app, and apply it to subsequent component frames | Preset selection only; no custom token import, host preference watcher, or theme-editor widget |
| Root View | `cui_root_init`, `cui_root_render` | Root node owns full viewport background, renders bridge children, supports bounded padding and app theme changes | One app root with no host plugin factories, copy hook, or root-managed surface facilities; dialogs and notifications use their existing bridge paths |
| Clipboard | `cui_sdl3_clipboard_interface` | Explicit UTF-8 clipboard read and write through the SDL app. [Retained text fields](INPUT.md#use-the-clipboard-in-retained-sdl-apps) also use the system clipboard from the keyboard. | Explicit calls use the owner thread between frames and accept up to 64 KiB. Headless apps report BACKEND_UNAVAILABLE. |
| Speech | `cui_speech_state`, `cui_speech_button` | Native retained speech lifecycle and button, externally supplied UTF-8 hypothesis/phrase/finish reports, copied transcript and CHANGE event snapshots | Bridge has no microphone or recognizer provider; host supplies reports outside a frame, 4096-byte transcript and bounded queue; no audio waveform input |
| Questionnaire | `cui_questionnaire_state`, composable styled controls | Questionnaire->Item questions->Item choices, native required/single/multiple answers, current/selected queries, next/previous navigation, copied JSON event snapshots | Up to 16 questions×16 choices and 256 choices total; choice-only schema freezes after first render; no freeform input, custom validators, or host content callbacks |
| Dock | `cui_dock`, `cui_dock_view` | Retained tab and split tree over Item panels and their child content. Activate, split, query bounds and poll copied selected Item CHANGE. C supports [live panels](DOCK.md#open-and-close-panels-in-retained-c), [layout save and restore](DOCK.md#save-a-retained-workspace) [per-panel close requests](DOCK.md#confirm-before-closing-a-retained-tab) and [toolbar command menus](DOCK.md#add-a-command-menu-to-a-retained-panel-toolbar). | Up to 64 panels in the center workspace. Panel membership and titles freeze by default. The app recreates Item keys, supplies saved bytes and confirms panel removal. |
| Settings | `cui_settings` | Settings with Item pages, Item groups, and Switch, Checkbox, Input, NumberInput or Select fields. Includes native navigation and field interaction, copied filter query, page and field CHANGE snapshots, and reset to first-render values. A [live description](SETTINGS.md#edit-a-template-in-a-live-description) can own independent editors with typed Change records. | Up to 8 pages, 32 groups, 128 fields and 64 choices per Select. The built-in Settings topology and titles freeze after the first successful frame. Disable fields and Select options individually. Custom fields, persistence and custom search remain open. |

Removing retained Attachment or disclosure nodes releases their copied options
and child options immediately. The application may shut down after removing
those nodes.

`cui_bridge_poll_event_ex` copies queued CHANGE snapshots, including editable
text. A capacity failure preserves the event for retry. The legacy event poll
returns CLICK events and skips CHANGE events.

The table covers all 78 manifest families plus four bridge-only structural kinds
(Row, Column, RadioGroup, Item). Each row describes the supported subset; this
does not imply full source component parity.

Settings uses Item page and group nodes. Use `set_text` for page, group,
Boolean field and Select titles. Use `set_detail_text` for Input and
NumberInput titles. Set Input content with `set_text` and NumberInput values
with `set_value`. A Select holds leaf Item options, and its value is an Item
handle set through `cui_bridge_set_selected`. The first successful frame
captures reset defaults and freezes field topology and titles.
`settings_set_query` copies up to 256 UTF-8 bytes. `settings_get_page` and
`settings_field_bounds` require an initialized frame. Page navigation copies
the page handle. Field CHANGE events copy the applied value, including a
typed SELECTION snapshot for a Select when enabled. Reset restores the
captured defaults and reports each eligible field, including those already
at their default. [Retained Settings dropdown example](SETTINGS.md#add-a-dropdown-to-retained-settings)

DataTable CHANGE events include copied JSON text with `reason` (`selection` or `sort`),
`row`, `column`, `sortColumn`, and `sortDirection`. The numeric event value
and `row` in the JSON and typed snapshot report the selected row key. Zero
means no selected row. The legacy setter assigns one-based row keys, so its
event values keep their original meaning. Columns and sort columns stay
one-based. The application can supply a reordered matrix after a step to apply
a sort request.

### Choose focus paint for a retained Button

Call `cui_bridge_set_button_focus_v1(app, button, CUI_BRIDGE_BUTTON_FOCUS_OUTER_RING_V1)`
on the app owner thread between steps. The bridge copies the mode and uses it
whenever keyboard focus is visible. Choose `CUI_BRIDGE_BUTTON_FOCUS_VARIANT_V1` for
variant-specific paint or `CUI_BRIDGE_BUTTON_FOCUS_LEGACY_V1` to reset to classic
paint. An invalid mode or node is rejected before any mutation. Dialog and
Notification action Buttons accept the same setter. Dialog activation queues
Click before reducing the owner action and queuing the Close result.
[Button focus paint](BUTTON_STYLES.md#choose-how-keyboard-focus-appears) ·
[Language examples](BINDING_BUILDERS.md#choose-button-focus-paint)

### Compose retained Button actions

Create a `CUI_BRIDGE_BUTTON_GROUP` with direct Button children and set its
orientation and focus treatment through `cui_bridge_button_group_configure_v1`.
Each child queues its ordinary Click for the owner thread to handle.
[Retained C example and limits](BUTTON_GROUP.md#retained-action-groups-in-c)

### Animate retained Radio selection from C

Pass a Radio or RadioGroup handle to `cui_bridge_radio_set_motion_v1` to enable
the theme spring for the selection mark and circular fill. RadioGroup owns the
motion for all of its options. The selected handle and its queued change event
are available on the activation frame. The fade never queues additional events.

```c
#include <cui/cui_bridge.h>

cui_bridge_status animate_delivery(cui_bridge_app *app, cui_bridge_node radio_group) {
    return cui_bridge_radio_set_motion_v1(app, radio_group, 1);
}
```

The first frame after enabling snaps to the selected value. Repeated enable
calls preserve active motion. Passing `0` snaps the next frame to the current
value and frees the node's motion state. Removing the node also frees that
state. The bridge allocates a slot index on first use and one bounded state per
enabled node. In an application that calls `cui_bridge_step` directly, keep
passing elapsed time on successive frames. A dynamically loaded provider must
export this optional symbol for the setting. Native hosts can pass `0` when
their own preference handling calls for reduced motion.

Python, JavaScript and TypeScript expose `.animate_selection()` on `radio()` and
`radio_group()` before or after mounting. If your app supports older bridge
releases, pass `app.supports_radio_motion()` as the argument to opt in only
when supported. Pass false to honor your app's reduced-motion setting. Trying
to enable motion against an older provider fails before mounting any nodes,
and the same tree can be mounted after turning the option off.

The delivery form updates the estimated arrival in its existing `on_change`
callback. The Python example runs with an installed binding and matching bridge.
Omit the font argument for a headless check.
[Python delivery form](../bindings/python/examples/radio_delivery.py)

```sh
python bindings/python/examples/radio_delivery.py
python bindings/python/examples/radio_delivery.py --font third_party/inter/Inter-Regular.otf
```

The JavaScript checkout example uses the SDL3-backed Node addon to open the same
form. Build with CMake, Ninja, Node development headers and the native SDL3/text
dependencies in the [native starter](NATIVE_APP_STARTER.md). Omit the font argument
for a headless check. Node 25 also runs the TypeScript version headlessly.
[JavaScript delivery form](../bindings/node/examples/radio-delivery.cjs) ·
[TypeScript delivery form](../bindings/typescript/examples/radio_delivery.ts)

```sh
cmake -S bindings/node -B build-node -G Ninja -DCUI_BUILD_NATIVE=ON
cmake --build build-node --target cui_node_bindings
node bindings/node/examples/radio-delivery.cjs third_party/inter/Inter-Regular.otf
node bindings/typescript/examples/radio_delivery.ts
```

Go builders opt in with `AnimateSelection(enabled)` after checking
`app.SupportsRadioMotion()`. Use `SetRadioMotion(enabled)` to handle a mounted
update or a fallback directly. The Go delivery form can run headlessly or open
an SDL window. [Go guide and runnable form](GO_BUILDERS.md#animate-radio-selection-from-go)

Rust uses `app.supports_radio_motion()` and `Builder::animate_selection(enabled)`.
Use `app.animate_selection(node, enabled)` to update a mounted control. Its
delivery form also supports headless and native execution.
[Rust guide and runnable form](RUST_BUILDERS.md#animate-radio-selection-from-rust)

### Describe retained Radio options

Set copied supporting text on a RadioGroup's direct Item with
`cui_bridge_set_detail_text(app, item, text)`. It appears under the label and
is published as the option's semantic description. Pass an empty string to
remove it. The whole row remains one radio target and selection produces the
same queued change event.

Use `item.detail(text)` in Python, JavaScript or TypeScript, `item.Detail(text)`
in Go, and `app.detail_text(item, text)` or `Builder::detail_text(text)` in
Rust. The delivery form examples above include a described option. Earlier
bridge releases accept the same Item detail setter and keep ordinary
RadioGroup labels.

### Compose retained Radio option content

Enable decorative children on a direct RadioGroup Item from C with
`cui_bridge_radio_item_set_content_v1`. This example adds a tag below an
existing delivery option. Set the Item's label and detail for the option's
accessible name and description.

```c
#include <cui/cui_bridge.h>

cui_bridge_status add_recommendation(cui_bridge_app *app, cui_bridge_node item) {
    cui_bridge_node tag;
    cui_bridge_status status =
        cui_bridge_node_create(app, item, CUI_BRIDGE_TAG, "recommended", &tag);
    if (status != CUI_BRIDGE_OK)
        return status;
    status = cui_bridge_set_text(app, tag, "Recommended");
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_radio_item_set_content_v1(app, item, 1);
    if (status != CUI_BRIDGE_OK)
        cui_bridge_node_remove(app, tag);
    return status;
}
```

Use Row and Column to lay out Label, plain Badge, Avatar, Kbd, Tag, Icon and
Image nodes. The entire rendered row is a single radio target with one focus
stop and the group's usual selection event. Decorative children only paint
and contribute layout. Leave interactive controls outside the Item and put
meaningful decoration text in the Item's label or detail.

Children are hidden by default. Enabling with an unsupported descendant
returns `CUI_BRIDGE_INVALID_STATE` and leaves the Item unchanged. An enabled
Item rejects attempts to create an unsupported descendant. Passing `0` hides
the children while keeping their handles valid. Use `cui_bridge_node_bounds`
after a step to measure a visible decoration.

This is an optional C bridge symbol. Probe its availability when loading a
provider dynamically.

Python, JavaScript and TypeScript use `item.decorate_content()`. Check
`app.supports_radio_item_content()` for compatibility with earlier providers.
The delivery forms attach a recommendation tag to the Priority item and
update the estimate through the group's existing `on_change` callback.
[Python](../bindings/python/examples/radio_delivery.py) ·
[JavaScript](../bindings/node/examples/radio-delivery.cjs) ·
[TypeScript](../bindings/typescript/examples/radio_delivery.ts)

```python
priority = (
    item("priority", "Priority")
    .detail("Tracked delivery. Recommended.")
    .children(tag("recommended", "Recommended"))
    .decorate_content(app.supports_radio_item_content())
)
```

Rust supports the same capability probe and provides
`Builder::decorate_content(enabled)` and `app.decorate_content(item, enabled)`.
[Runnable Rust delivery form](RUST_BUILDERS.md#compose-radio-options-from-rust)

Go uses `item.DecorateContent(enabled)` and
`item.SetRadioItemContent(enabled)`. Check `app.SupportsRadioItemContent()`
for the provider capability. [Runnable Go delivery form](GO_BUILDERS.md#compose-radio-options-from-go)

For arbitrary frame-local decorative drawing, use the
[immediate C presenter](RADIO_GROUP.md#add-descriptions-and-custom-content).

### Add tooltips to retained radio options

Pass a standalone Radio or a direct RadioGroup Item to
`cui_bridge_radio_set_tooltip_v1`. The bridge copies the UTF-8 hint and keeps
its hover state. A short hint about the Priority delivery option can be added
after creating the Item.

```c
#include <cui/cui_bridge.h>

cui_bridge_status add_priority_hint(cui_bridge_app *app, cui_bridge_node priority) {
    return cui_bridge_radio_set_tooltip_v1(app, priority, "Track your parcel online", 350);
}
```

The text limit is 256 UTF-8 bytes. Use a brief label that fits in a compact
tooltip. The delay is in milliseconds, with zero opening on the first eligible
frame and 10,000 the maximum. Pass NULL or empty text to clear the hint.
Setting new text preserves the current open state and updates any pending
delay. Errors leave the previous hint in place. Call from the app's owner
thread between steps. The bridge frees the hint when cleared or when its
option is removed.

The tooltip follows hover or keyboard focus. A tap can also open it when the
host focuses the option. Escape and disabled state dismiss it. Placement uses
the current window bounds. An Item's explicit detail text takes precedence as
its accessible description. Tooltip visibility adds no queued notifications
and leaves the existing selection callback and payload intact.

For a dynamically loaded bridge, check for the optional
`cui_bridge_radio_set_tooltip_v1` symbol.

In Python, check `app.supports_radio_tooltip()` and call
`priority.radio_tooltip("Track your parcel online", delay_ms=350)`. You can
set or clear the hint before mounting or between steps. Pass `None` or an
empty string to clear it. On earlier providers, skip the optional hint so the
same form mounts normally. The runnable delivery example uses this pattern.
[Python delivery form](../bindings/python/examples/radio_delivery.py)

JavaScript and TypeScript use the same capability probe and take the optional
delay as the second positional argument. Pass `null` or an empty string to
clear the hint.

```js
if (app.supports_radio_tooltip()) {
  priority.radio_tooltip('Track your parcel online', 350);
}
```

[JavaScript delivery form](../bindings/node/examples/radio-delivery.cjs) ·
[TypeScript delivery form](../bindings/typescript/examples/radio_delivery.ts)

Rust exposes `Builder::radio_tooltip(text, delay_ms)` and
`app.radio_tooltip(option, text, delay_ms)`. Supply `Some(text)` to set a
hint and `None` to clear it. Probe `app.supports_radio_tooltip()` before
opt-in for older providers. [Rust delivery form](RUST_BUILDERS.md#add-radio-tooltips-from-rust)

Go offers `option.RadioTooltip(text, delayMS...)` with a 350 ms default.
Use `option.SetRadioTooltip(text, delayMS...)` to handle a mounted update
error, and pass an empty string to clear. Check `app.SupportsRadioTooltip()`
before opting in. [Go delivery form](GO_BUILDERS.md#add-radio-tooltips-from-go)

### Set signed Radio tab order

Give a standalone Radio or a RadioGroup a signed index. Lower values come
first. Equal values follow submission order, with zero as the default. The
group has one Tab stop, which follows the focused or selected Item. Arrow keys
still follow Item order. Setting or clearing an index preserves selection and
the existing queued callbacks.

```c
#include <cui/cui_bridge.h>

cui_bridge_status prioritize_delivery(cui_bridge_app *app, cui_bridge_node delivery) {
    return cui_bridge_radio_set_tab_index_v1(app, delivery, 1, -2);
}
```

Call between steps on the app's owner thread. Pass `enabled = 0` to restore
default order. The setter stores the value on the owner and the next frame
submits it. A direct Item inherits the group's order. Disabled targets remain
ineligible. If you load the bridge dynamically, probe for this optional symbol.

In Python, call `delivery.tab_index(-2)` on a builder or a mounted widget
and `delivery.tab_index(None)` to clear. Use `app.supports_radio_tab_index()`
before opting in when using a dynamically loaded provider.

```python
if app.supports_radio_tab_index():
    delivery.tab_index(-2)
```

JavaScript and TypeScript use the same probe and `delivery.tab_index(-2)`.
Pass `null` to restore default order. All three builders validate the
signed 32-bit range and check support before attaching an opted-in tree.

The delivery forms put **Reset selection** above the group. With the opt-in,
Tab enters the group first, the arrows choose a service, and the next Tab
reaches Reset. [Python](../bindings/python/examples/radio_delivery.py) ·
[JavaScript](../bindings/node/examples/radio-delivery.cjs) ·
[TypeScript](../bindings/typescript/examples/radio_delivery.ts) ·
[Go](GO_BUILDERS.md#set-radio-tab-order-from-go) ·
[Rust](RUST_BUILDERS.md#set-radio-tab-order-from-rust)

### Style retained Radio states from C

Use `cui_bridge_radio_set_paint_v1` on a Radio, a RadioGroup, or one of the
group's direct Items. The bridge copies the supplied record. A dynamically
loaded provider must export this optional symbol. Python, JavaScript,
TypeScript, Go and Rust use the same copied layers.

This delivery form gives the group an inset frame and highlights the selected
Priority option. Pass the RadioGroup handle as `group` and its Priority Item
handle as `priority` after creating both with `cui_bridge_node_create`.

```c
#include <cui/cui_bridge.h>

cui_bridge_status style_delivery(cui_bridge_app *app, cui_bridge_node group,
                                 cui_bridge_node priority) {
    cui_bridge_radio_paint_v1 frame = {
        .struct_size = sizeof frame,
        .schema_version = 1,
        .fields = CUI_BRIDGE_RADIO_ROOT_BG | CUI_BRIDGE_RADIO_ROOT_RADIUS |
                  CUI_BRIDGE_RADIO_ROOT_PADDING | CUI_BRIDGE_RADIO_ROOT_GAP,
        .root_background_rgba = 0x1a2330ff,
        .root_radius = 10,
        .root_padding = 12,
        .root_gap = 8,
    };
    cui_bridge_status status = cui_bridge_radio_set_paint_v1(
        app, group, CUI_BRIDGE_RADIO_PAINT_BASE, &frame);
    if (status != CUI_BRIDGE_OK)
        return status;
    cui_bridge_radio_paint_v1 base = {
        .struct_size = sizeof base,
        .schema_version = 1,
        .fields = CUI_BRIDGE_RADIO_ROOT_RADIUS | CUI_BRIDGE_RADIO_ROOT_PADDING,
        .root_radius = 6,
        .root_padding = 8,
    };
    status = cui_bridge_radio_set_paint_v1(app, priority, CUI_BRIDGE_RADIO_PAINT_BASE, &base);
    if (status != CUI_BRIDGE_OK)
        return status;
    cui_bridge_radio_paint_v1 checked = {
        .struct_size = sizeof checked,
        .schema_version = 1,
        .fields = CUI_BRIDGE_RADIO_ROOT_BG | CUI_BRIDGE_RADIO_LABEL_COLOR,
        .root_background_rgba = 0x284664ff,
        .label_rgba = 0xedf6ffff,
    };
    return cui_bridge_radio_set_paint_v1(
        app, priority, CUI_BRIDGE_RADIO_PAINT_CHECKED, &checked);
}
```

Each call replaces one layer and leaves the other layers in place. Fields
selected by the mask override the resolved theme, and all others inherit the
previous layer. Color values use numeric `0xRRGGBBAA`, so zero explicitly clears
a color. Pass NULL or a valid record with no fields to remove a layer.

Enabled options apply base, checked, hovered, pressed and focused in that
order. Disabled options apply base, checked and disabled. A RadioGroup applies
base and disabled to its frame. Set individual option layers on its direct
Items. The base layer owns sizing, padding, radii, text size and weight. Layers
for changing states can edit colors and border widths. Root and indicator
border widths range from 0–64. Radii, padding and gaps range from 0–256.
Indicator extent ranges from 4–128 and text size from 1–128, in logical
pixels. Item descriptions keep their existing accessible text.

Motion still controls mark opacity. An explicit indicator fill overrides the
theme's fill interpolation for that layer. Shared part shadows, option
tooltips, keyboard order and queued selection notifications continue to work.
Update styles between steps on the owner thread. Invalid records and
allocation failure preserve the previous settings. Each styled node uses
528 bytes of paint storage, freed when its final layer is cleared or the
node is removed.

### Style Radio states in language builders

The delivery examples style a RadioGroup frame and one or more option rows.
Selecting a service still dispatches the existing change event and updates the
estimated arrival. Use the builder version from this checkout with a matching
bridge. With an older bridge, skip optional styles using the capability probe.

**Python**

```python
from cui_bridge import RadioPaint, RadioPaintLayer

if app.supports_radio_paint():
    delivery.radio_paint(RadioPaintLayer.BASE, RadioPaint(root_padding=8))
    priority.radio_paint(RadioPaintLayer.CHECKED,
                         RadioPaint(root_background_rgba=0x365C85FF, label_rgba=0xEAF4FFFF))
```

Pass `None` or an empty `RadioPaint()` to clear that layer. The same
method works on detached builders and mounted widgets.
[Runnable Python delivery form](../bindings/python/examples/radio_delivery.py)

**JavaScript and TypeScript**

```js
const {RadioPaintLayer} = require('@cui/native');

if (app.supports_radio_paint()) {
  delivery.radio_paint(RadioPaintLayer.BASE, {rootPadding: 8});
  priority.radio_paint(RadioPaintLayer.CHECKED, {rootBackground: 0xeaf1ffff});
}
```

TypeScript exposes the same methods and the `RadioPaint` type. Pass
`null` or an empty object to clear a layer.
[JavaScript delivery form](../bindings/node/examples/radio-delivery.cjs) ·
[TypeScript delivery form](../bindings/typescript/examples/radio_delivery.ts)

**Go**

```go
supported, err := app.SupportsRadioPaint()
if err != nil {
    return err
}
if supported {
    return priority.SetRadioPaint(cui.RadioPaintChecked, cui.RadioPaint{
        Fields: cui.RadioPaintRootBackground,
        RootBackground: 0xeaf1ffff,
    })
}
return nil
```

Use `RadioPaint(layer, paint)` to chain on a builder and `ClearRadioPaint(layer)`
to clear a layer. The fields mask distinguishes explicit zero from inheritance.
[Runnable Go delivery form](../bindings/go/examples/radio_delivery/main.go)

**Rust**

```rust
use cui_builders::{RadioPaint, RadioPaintLayer};

if app.supports_radio_paint() {
    app.radio_paint(priority, RadioPaintLayer::Checked, Some(&RadioPaint {
        root_background_rgba: Some(0xeaf1ffff),
        ..RadioPaint::default()
    }))?;
}
```

Rust accepts `Some(0)` as explicit zero and `None` as inheritance in each
field. Pass `None` as the paint argument to clear the layer. Rust creates
builder nodes immediately, so check support before adding paint if the
application can load older providers.
[Runnable Rust delivery form](../bindings/rust/examples/radio_delivery.rs)

Run each example from the repository root. Use the setup commands under
[Animate retained Radio selection from C](#animate-retained-radio-selection-from-c)
to build the matching provider. Omit the font argument to run headlessly.
The TypeScript example uses Node's TypeScript execution support.

### Size a retained form in C

Use `cui_bridge_set_design_size` on the Form for labels and spacing, and on
its fields for their own size. InputGroup sizes the editor and its addons as
one control. Set a Settings size on the owner to size its built-in fields.
See the runnable preferences form and Input layout precedence in the
[design sizes guide](DESIGN_SIZES.md#build-a-form-with-an-adjustable-size).

### Configure a retained Attachment from C

The bridge allocates each Attachment's presentation state at node creation
and releases it on removal. If allocation fails, creation returns
`CUI_BRIDGE_OUT_OF_MEMORY` and the parent and output handle remain unchanged.

Set the filename, detail, width, transfer status and fractional progress with
the ordinary bridge setters. Call `cui_bridge_attachment_configure_v1` to opt
into one-line metadata with ellipsis and full semantic labels. An empty title
or detail is omitted. All nonempty labels must be single lines while the
presentation is configured. Use `cui_bridge_set_design_size` with the shared
`XS` through `9XL` scale or `INHERIT` for the original density. Width set
through `cui_bridge_set_visual_size` overrides the default width.

```c
cui_bridge_status configure_preview(cui_bridge_app *app, cui_bridge_node file,
                                    const uint8_t *rgba, uint32_t width, uint32_t height,
                                    uint32_t stride, uint32_t bytes) {
    const cui_bridge_attachment_config_v1 presentation = {
        .struct_size = sizeof presentation,
        .schema_version = 1,
        .flags = CUI_BRIDGE_ATTACHMENT_VERTICAL_V1 | CUI_BRIDGE_ATTACHMENT_MEDIA_V1,
        .media_aspect = 16.0f / 9.0f,
        .title = {
            .flags = CUI_BRIDGE_ATTACHMENT_TEXT_STYLE_V1,
            .weight = 2, /* Semibold. */
        },
    };
    cui_bridge_status status = cui_bridge_attachment_configure_v1(app, file, &presentation);
    if (status != CUI_BRIDGE_OK)
        return status;
    return cui_bridge_attachment_set_preview_rgba_v1(
        app, file, rgba, width, height, stride, bytes);
}
```

The host provides the decoded RGBA8 rows. The bridge copies at most 16 MiB
per preview. Replacing or clearing it releases the old copy. Pass `NULL` and
four zero sizes to clear the pixels. With `MEDIA` set, the slot stays visible
for lifecycle feedback before pixels arrive. Vertical media uses the supplied
aspect or defaults to square. At very narrow widths the preview may collapse
while metadata labels remain available to assistive technology.

A value of `0.4` represents 40% during Uploading. Set `INDETERMINATE` to omit
the percentage and show an indeterminate media indicator. Use the child status
flags to let the title or description reflect a different stage from the card.
A text record can specify a size or color independently of its font style.
Color includes explicit transparency. Nonzero letter spacing needs a capable
text host. A NULL configuration restores the earlier metadata renderer and
orientation. Preview ownership and named size are independent.

Probe `cui_bridge_attachment_configure_v1` and
`cui_bridge_attachment_set_preview_rgba_v1` separately when loading a bridge
dynamically. Call the setters between steps on the owner thread. The
application owns file selection, decoding, transfer state and retry.
[Immediate C Attachment](MEDIA.md#fit-file-names-and-descriptions)

### Compose a retained Attachment from C

Call `cui_bridge_attachment_slot_create_v1` between steps. Create one
container per role and give each a unique key. Use ordinary node creation for
the children. The card can use any combination of these roles.

| Role | Layout and visibility |
| --- | --- |
| `CUI_BRIDGE_ATTACHMENT_SLOT_MEDIA_V1` | Centered fallback in the preview. An installed image or lifecycle feedback can take its place. |
| `CUI_BRIDGE_ATTACHMENT_SLOT_OVERLAY_V1` | Centered content over the preview, including when an image is installed. Built-in lifecycle feedback keeps its foreground layer. |
| `CUI_BRIDGE_ATTACHMENT_SLOT_METADATA_V1` | A column after the typed title and description. |
| `CUI_BRIDGE_ATTACHMENT_SLOT_ACTIONS_V1` | A row at the trailing end or in the upper-right corner of a vertical card. The lane fits within the card. |

Give the action row a preferred width in logical pixels, up to 4096. Pass 0
for the other roles. Use `cui_bridge_set_gap` on the slot and choose child
sizes that fit the lane. A slot with no room can be omitted. Slots inherit
ancestor clipping. App-wide Notifications belong outside the slot tree.

```c
cui_bridge_node actions, inspect;
cui_bridge_status status = cui_bridge_attachment_slot_create_v1(
    app, card, CUI_BRIDGE_ATTACHMENT_SLOT_ACTIONS_V1, "report-actions", 100, &actions);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_node_create(app, actions, CUI_BRIDGE_BUTTON, "inspect-report", &inspect);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_text(app, inspect, "Inspect");
```

A click on Inspect arrives with its Button handle and the usual activation
payload. The card can also opt into [built-in file actions](ATTACHMENT_EVENTS.md#retained-actions).
If both fire in a frame, child events can precede file actions. Keep handling
them through a single chosen queue reader. Disabling a slot or its card makes
the contents inert and preserves their settings. Removing a slot or its card
also removes the descendants and retires their unread events. For dynamically
loaded providers, probe the factory symbol independently.

Build and run the [project files example](../bindings/bridge/examples/attachment_slots.c)
to verify that Inspect updates the summary from an ordinary Button event.

```sh
cmake -S . -B build-bridge -G Ninja -DCUI_BUILD_NATIVE=OFF -DCUI_BUILD_BRIDGE=ON
cmake --build build-bridge --target bridge_attachment_slots_example
./build-bridge/bridge_attachment_slots_example
```

Run that example with a font path and an SDL-enabled bridge to open the
interactive native window. See [native setup](NATIVE_APP_STARTER.md) for prerequisites.

### Compose a retained Attachment in a language builder

Python, JavaScript and TypeScript use `attachment_slot(key, role, preferred_width)`
with `media`, `overlay`, `metadata` or `actions`. Supply a positive width for
`actions` and leave the other widths at zero. Probe `app.supports_attachment_slots()`
before composing slots when loading an older provider. Use the child widget's
usual event handlers.

```python
from cui_bridge import attachment, attachment_slot, button, label

summary = label("Select Inspect for file details.")
inspect = button("inspect").label("Inspect").on_click(
    lambda event: summary.label("Quarterly report.pdf · Finance team · 1.4 MB"))
card = (attachment("report", "Quarterly report.pdf").visual_size(380, 0)
        .detail("1.4 MB").attachment_status("complete").children(
            attachment_slot("preview", "media").children(label("PDF")),
            attachment_slot("actions", "actions", 100).children(inspect)))
```

Go uses `cui.AttachmentSlot(key, role, preferredWidth)` as a direct child of
`cui.Attachment`. `app.SupportsAttachmentSlots()` checks the loaded provider
before mounting the tree.

```go
card := cui.Attachment("report", "Quarterly report.pdf", "1.4 MB").Children(
    cui.AttachmentSlot("preview", cui.AttachmentSlotMedia, 0).Children(cui.Label("PDF")),
    cui.AttachmentSlot("actions", cui.AttachmentSlotActions, 100).Children(inspect),
)
```

Rust uses `App::create_attachment_slot` to return a node handle and
`App::build_attachment_slot` to apply fluent container properties. Probe
`app.supports_attachment_slots()` when selecting a provider at runtime.

```rust
let actions = app.build_attachment_slot(
    card, AttachmentSlot::Actions { preferred_width: 100. }, "report-actions",
)?.gap_px(4.)?.finish();
let inspect = app.build_child(actions, Kind::Button, "inspect")?
    .text("Inspect")?.finish();
```

Build and configure the bridge and addon as shown in the
[preview setup](#show-an-attachment-preview-in-a-language-builder), then run
one of these examples from the repository root. The examples run headlessly
by default and demonstrate a real Inspect activation.

```sh
PYTHONPATH=bindings/python python bindings/python/examples/attachment_slots.py
node bindings/node/examples/attachment-slots.cjs
node bindings/typescript/examples/attachment_slots.ts
(cd bindings/go && go run ./examples/attachment_slots)
cargo run --manifest-path bindings/rust/Cargo.toml --example attachment_slots
```

### Show an attachment preview in a language builder

Python, JavaScript and TypeScript use `attachment_options` to apply the copied
presentation and `attachment_preview_rgba` to install a decoded image. Set a
logical width with `visual_size` and choose a named size with `design_size`.
The bridge keeps the full labels for accessibility even when it paints an
ellipsis. With an older provider, probe `supports_attachment_options()`
before applying the new presentation or named size and probe
`supports_attachment_preview()` separately before setting pixels.

```python
from cui_bridge import App, AttachmentOptions, AttachmentTextStyle, attachment, column

with App(width=440, height=360) as app:
    upload = (attachment("hero", "Workspace landing page.png")
              .detail("Uploading").attachment_status("uploading")
              .value(.4).visual_size(240, 0))
    if app.supports_attachment_options():
        upload.design_size("lg").attachment_options(AttachmentOptions(
            vertical=True, media=True, media_aspect=16 / 9,
            title=AttachmentTextStyle(weight=2),
        ))
    if app.supports_attachment_preview():
        pixels = bytes([38, 84, 166, 255, 87, 187, 170, 255])
        upload.attachment_preview_rgba(pixels, 2, 1)
    app.mount(column().children(upload))
    app.step()
```

Use `attachment_options(None)` in Python or `attachment_options(null)` in
JavaScript and TypeScript to restore the earlier metadata and orientation.
`clear_attachment_preview()` releases the pixels while keeping the
presentation. `media=True` or `media: true` reserves a slot even when the
pixels are cleared. Reset and replacement preserve progress and status.

Go exposes the fluent `AttachmentOptions` and `AttachmentPreviewRGBA` methods.
Use `SetAttachmentOptions(nil)` to reset and `ClearAttachmentPreview` to clear.
Rust offers `attachment_options` and `attachment_preview_rgba` on the mounted
builder and `App::configure_attachment` and `App::clear_attachment_preview`
for updates. The Go and Rust upload examples include an application-owned
button that completes the transfer. Applications using the C bridge can opt
into built-in Open, Remove and Retry and read them from the notification queue.
The same cards can host ordinary child widgets. [Compose retained Attachment slots](#compose-a-retained-attachment-in-a-language-builder)

From the repository root, build the headless C bridge and Node addon,
then run the examples:

```sh
cmake -S . -B build-bridge -G Ninja -DCUI_BUILD_NATIVE=OFF -DCUI_BUILD_BRIDGE=ON
cmake --build build-bridge --target cui_bridge
cmake -S bindings/node -B build-node -G Ninja -DCUI_BUILD_NATIVE=OFF
cmake --build build-node --target cui_node_bindings

export CUI_BRIDGE_LIBRARY="$PWD/build-bridge/libcui_bridge.so"
export CUI_BRIDGE_LIB_DIR="$PWD/build-bridge"
export CUI_NODE_ADDON="$PWD/build-node/cui.node"
PYTHONPATH=bindings/python python bindings/python/examples/attachment_options.py
node bindings/node/examples/attachment-options.cjs
node bindings/typescript/examples/attachment_options.ts
(cd bindings/go && go run ./examples/attachment_upload)
cargo run --manifest-path bindings/rust/Cargo.toml --example attachment_upload
```

The TypeScript command uses Node 25's built-in type stripping. The shared
library paths above are for Linux. See the [builder setup](BINDING_BUILDERS.md)
for prerequisites and platform-specific paths.
Omit the C bridge environment variables to use the bundled Go or Rust provider
on supported hosts. For a native SDL window, use a bridge built with SDL support
and pass `--font /path/to/font.ttf` to the Go example or
`-- /path/to/font.ttf` after the Rust example name.

See [retained Attachment actions](ATTACHMENT_EVENTS.md#retained-actions-from-language-builders)
for optional Open, Remove and Retry builders and runnable event examples.
Python, JavaScript, TypeScript and Rust use `on_attachment_action`. Go uses
`OnAttachmentAction`. The managed runner and post-step dispatch both
deliver the copied action snapshot.

### Style retained Accordion and Collapsible from C

Create an Accordion with direct Item children and place each panel's content
under its Item. A Collapsible owns its panel children directly. Set the
initial expansion of each Item or Collapsible with `cui_bridge_set_checked`.

```c
#include <cui/cui_bridge.h>

cui_bridge_status style_disclosure(cui_bridge_app *app, cui_bridge_node accordion,
                                  cui_bridge_node item) {
    const cui_bridge_disclosure_config_v1 card = {
        .struct_size = sizeof card,
        .schema_version = 1,
        .flags = CUI_BRIDGE_DISCLOSURE_JOINED_V1 | CUI_BRIDGE_DISCLOSURE_BORDERED_V1 |
                 CUI_BRIDGE_DISCLOSURE_SINGLE_V1 | CUI_BRIDGE_DISCLOSURE_ALLOW_COLLAPSE_V1,
        .design_size = CUI_BRIDGE_SIZE_LG,
        .width = -1,
        .collapsed_icon = "plus",
        .expanded_icon = "minus",
    };
    const cui_bridge_disclosure_trigger_style_v1 style = {
        .struct_size = sizeof style,
        .schema_version = 1,
        .fields = CUI_BRIDGE_DISCLOSURE_HOVER_V1 | CUI_BRIDGE_DISCLOSURE_CURSOR_V1,
        .hover_rgba = 0x4879e02bu,
        .cursor = CUI_BRIDGE_DISCLOSURE_CURSOR_POINTER,
    };
    cui_bridge_status status = cui_bridge_disclosure_configure_v1(app, accordion, &card);
    return status == CUI_BRIDGE_OK
        ? cui_bridge_disclosure_set_trigger_style_v1(app, item, &style) : status;
}
```

Widths are `-1` to fill, `0` to fit, or positive logical pixels. The
`CUI_BRIDGE_SIZE_*` scale sets trigger and icon dimensions, and each empty
icon name uses the default chevron. Supply a name or path from the
provider's embedded catalog. Each wire field has room for 63 bytes and one
NUL. The `CUSTOM_CARD` flag accepts the outer background, border, radius,
padding and gap together, and `CLIP_CARD` clips its children. For a
standalone Collapsible, use `BORDERLESS` to remove its default trigger outline.

Set hover, press, expanded, disabled and focus colors or the cursor on any
direct Accordion Item or on a Collapsible. A named field may explicitly use
zero, including a transparent color. Style and configuration are copied
and can be cleared independently by passing NULL to the corresponding
setter. Invalid records leave installed values unchanged.

Accordion's default policy permits multiple open Items. An open Item can
close on activation with `ALLOW_COLLAPSE`. With `SINGLE`, opening an Item
closes its siblings. Explicit `set_checked` writes stay silent, even with
`SINGLE`. Configuration and paint also leave the event queue unchanged.
After stepping, use `cui_bridge_poll_event_ex` for queued CHANGE records.
Accordion emits one record per Item whose final expansion differs from
its previous value, in child order. Collapsible keeps its existing
frame-level change record. The records carry the resulting `checked`
value. Panel children follow expansion and share normal retained lifetimes.
Retained C can also opt into copied owner, previous and final values, and
available input evidence. [Retained expansion notifications](DISCLOSURE_EVENTS.md#retained-expansion-notifications)

#### Fit open disclosure panels to the current width

Set `width = -1` in the disclosure configuration to fill a definite
Column or share a definite Row. An open panel gives a growing TextView,
Textarea or nested Column its current inside width after the card and
panel padding, including in a joined or clipped card. For example, put a
TextView under the Notifications Item and let its guide wrap as the
preferences window changes size.

```c
/* notifications is an Item in the configured Accordion.
 * digest is its TextView child. */
cui_bridge_set_visual_size(app, digest, -1, 110);
```

A fixed disclosure width can also sit beside a growing sibling. Where the
parent cannot resolve a fill width during submission, ordinary grow layout
can need a follow-up frame. A zero allocation omits the disclosure and its
children. Expansion carries forward when they return.
[Runnable preferences example](../bindings/bridge/examples/disclosure_preferences.c) ·
[Responsive Rows](RESPONSIVE_LAYOUT.md#fill-the-remaining-width-beside-a-fixed-pane)

#### Resize retained disclosures

Use `cui_bridge_set_design_size` on the Accordion or Collapsible. It changes
the trigger's default height, spacing, title size and icon size. Accordion
uses the same size for all its triggers. A heading style can still supply
its own typography or box. Each panel child keeps its own settings.

```c
cui_bridge_status resize_preferences(cui_bridge_app *app, cui_bridge_node accordion,
                                     cui_bridge_node account, cui_bridge_node advanced) {
    cui_bridge_status status = cui_bridge_set_design_size(app, accordion, CUI_BRIDGE_SIZE_LG);
    if (status != CUI_BRIDGE_OK)
        return status;
    status = cui_bridge_set_design_size(app, advanced, CUI_BRIDGE_SIZE_SM);
    if (status != CUI_BRIDGE_OK)
        return status;
    return cui_bridge_set_control_cursor_v1(app, account, CUI_BRIDGE_CURSOR_POINTER_V1);
}
```

The shared setter and `cui_bridge_disclosure_configure_v1` both write the size.
The last successful write wins. Use `CUI_BRIDGE_SIZE_INHERIT` to restore theme
metrics and keep the current card, icons and expansion policy. Clearing the
whole configuration also resets the size. Both routes preserve expansion and
leave the event queue untouched.

Set the shared pointer cursor on a direct Accordion Item or on a Collapsible.
Setting it to `INHERIT` restores the cursor from that trigger's disclosure style
or the default cursor. Disabled triggers ignore the override. Build this
[workspace preferences example](../bindings/bridge/examples/disclosure_preferences.c)
with the `bridge_disclosure_preferences_example` target. The language builders
continue to accept sizes and cursors through their disclosure configuration and
trigger style records.

#### Style retained headings and dividers

To share a face, weight and line height across default titles, set typography on
the containing Row or Column. [Inherited disclosure typography](DISCLOSURE.md#share-typography-with-the-surrounding-pane)

Call `cui_bridge_disclosure_set_heading_v1` on an Accordion to set shared
heading styles. Use the same setter on a direct Item for overrides or on a
Collapsible for its standalone heading. Each layer can supply typography,
a vertically centered row box, and an explicit title color. Normal applies
first, then Expanded when open, then Disabled when disabled. At each layer
the Item takes precedence per field. The trigger feedback setter continues
to control hover, press and the focus outline.

```c
cui_bridge_status style_preferences_headings(cui_bridge_app *app, cui_bridge_node accordion) {
    const cui_bridge_disclosure_heading_v1 heading = {
        .struct_size = sizeof heading,
        .schema_version = 1,
        .fields = CUI_BRIDGE_DISCLOSURE_HEADING_TYPOGRAPHY,
        .font_size = 17,
        .line_height = 24,
        .weight = 1, /* Medium. */
        .text_flags = CUI_BRIDGE_DISCLOSURE_TITLE_WRAP,
    };
    const cui_bridge_disclosure_divider_v1 divider = {
        .struct_size = sizeof divider,
        .schema_version = 1,
        .thickness = 2,
        .inset_left = 12,
        .inset_right = 12,
        .color_rgba = 0x4d80c0aau,
    };
    cui_bridge_status status = cui_bridge_disclosure_set_heading_v1(
        app, accordion, CUI_BRIDGE_DISCLOSURE_HEADING_NORMAL, &heading);
    return status == CUI_BRIDGE_OK
        ? cui_bridge_disclosure_set_divider_v1(app, accordion, &divider) : status;
}
```

Give the group a bounded width to wrap titles. Set the divider once on the
Accordion and enable `JOINED` in its display configuration to show it after
each complete section. Zero thickness removes the divider and its layout
space. NULL restores the theme divider, or clears the specified heading layer.

Both setters copy their input and preserve the existing settings on errors.
The bridge allocates heading storage only on configured nodes and releases it
after the last layer is cleared or the node is removed. Divider storage follows
the Accordion lifetime and can be cleared independently. Setters are silent
and run between steps. The wire box covers width, height, padding, gap,
corner radius, background and border. Typography uses the host default or
monospace face. Nonzero letter spacing requires host support. Application-defined
font-family IDs and arbitrary `cui_box` properties are available in immediate C.

Build and run the [workspace preferences example](../bindings/bridge/examples/disclosure_preferences.c)
from the repository root. It applies shared heading typography, title feedback
and inset dividers. Its headless mode activates Notifications, closes the Account panel
and updates a status label.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_NATIVE=OFF -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_disclosure_preferences_example
./build/bridge_disclosure_preferences_example
```

For a native window, use a native-capable build with `CUI_BUILD_NATIVE=ON`
and pass a font file as the first argument. [Native prerequisites](NATIVE_APP_STARTER.md)

When dynamically loading providers, look up `cui_bridge_disclosure_configure_v1`
and `cui_bridge_disclosure_set_trigger_style_v1` for the original presentation
settings. Probe `cui_bridge_disclosure_set_heading_v1` and
`cui_bridge_disclosure_set_divider_v1` separately for headings and dividers.
Older providers still offer ordinary Accordion and Collapsible nodes.

Python, JavaScript and TypeScript support `on_disclosure_change` on an Accordion
or Collapsible after probing `supports_disclosure_change_notifications()`.
It observes the existing applied Change with the original and final values.
[Python example](DISCLOSURE_EVENTS.md#handle-expansion-in-python) · [JavaScript and TypeScript examples](DISCLOSURE_EVENTS.md#handle-expansion-in-javascript-and-typescript)

Go provides `OnDisclosureChange` and the mounted-node setter
`SetDisclosureChangeHandler`. Probe `SupportsDisclosureChangeNotifications`.
[Go example](DISCLOSURE_EVENTS.md#handle-expansion-in-go)

Rust uses `supports_disclosure_change_notifications()` and
`on_disclosure_change(owner, handler)`. Dispatch borrows the typed snapshot
for the call. Clone it to retain the values and historical handles.
[Rust example](DISCLOSURE_EVENTS.md#handle-expansion-in-rust)

#### Style retained titles for pointer and keyboard

Use `cui_bridge_disclosure_set_title_state_v1` with the same heading record to
set hover, keyboard-focus or press typography and title color. The record may
include either or both fields. Configure row geometry separately through a
normal, expanded or disabled heading. Clear a state by passing `NULL` or a
valid record with zero fields.

```c
cui_bridge_status style_preferences_focus(cui_bridge_app *app, cui_bridge_node accordion) {
    const cui_bridge_disclosure_heading_v1 focus = {
        .struct_size = sizeof focus,
        .schema_version = 1,
        .fields = CUI_BRIDGE_DISCLOSURE_HEADING_COLOR,
        .title_rgba = 0x275dccff,
    };
    return cui_bridge_disclosure_set_title_state_v1(
        app, accordion, CUI_BRIDGE_DISCLOSURE_TITLE_FOCUS_VISIBLE, &focus);
}
```

Configure an Accordion for shared styles, a direct Item for per-field
overrides or a Collapsible for its own title. States resolve in the same
order as the immediate C presenter. The bridge copies the record between
steps and releases the storage when the last state clears or the node is
removed. Expansion continues to enqueue its usual change records. Probe
`cui_bridge_disclosure_set_title_state_v1` independently of the ordinary
heading setter when loading a provider dynamically.
[Immediate C state order and sizing](DISCLOSURE.md#style-titles-for-pointer-and-keyboard)

### Style disclosure from language builders

Python, JavaScript, TypeScript, Go and Rust expose the same retained options.
Configure the Accordion as a group, or configure a Collapsible directly.
Set trigger style on a Collapsible or on an Item directly under an Accordion.
Read expansion from the ordinary checked/open state or from the copied
`checked` value delivered to your change callback.

| Language | Probe on the app | Apply or reset |
| --- | --- | --- |
| Python | `supports_disclosure_presentation()` | `widget.disclosure_configure(DisclosureConfig(...))` and `item.set_trigger_style(DisclosureTriggerStyle(...))`. Pass `None` to reset either. |
| JavaScript and TypeScript | `supports_disclosure_presentation()` | `node.disclosure_configure({...})` and `item.set_trigger_style({...})`. Pass `null` to reset either. |
| Go | `SupportsDisclosurePresentation()` | `group.ConfigureDisclosure(&config)` and `item.SetDisclosureTriggerStyle(&style)`. Pass `nil` to reset either. Draft builders also provide `DisclosureOptions(config)` and `DisclosureStyle(style)`. |
| Rust | `supports_disclosure_presentation()` | `app.configure_disclosure(group, Some(&config))` and `app.set_disclosure_trigger_style(item, Some(&style))`. Pass `None` to reset either. A mounted-node builder also provides `disclosure_options(&config)` and `disclosure_style(&style)`. |

```python
from cui_bridge import DisclosureConfig, DisclosureTriggerStyle, accordion, item, label

editor = item("editor", "Editor").children(label("Auto-save is enabled."))
sections = accordion("preferences").children(editor)
if app.supports_disclosure_presentation():
    sections.disclosure_configure(DisclosureConfig(
        width=-1, design_size="lg", joined=True, bordered=True,
        single=True, allow_collapse=True, collapsed_icon="plus", expanded_icon="minus",
    ))
    editor.set_trigger_style(DisclosureTriggerStyle(hover_rgba=0x4879E02B, cursor="pointer"))
editor.on_change(lambda event: print("Editor expanded:", event.checked))
```

Omit a trigger field to inherit. Set a field to zero for transparent paint.
Go uses pointers and Rust uses options to distinguish those values. Supply
`Card: &cui.DisclosureCard{...}` in Go, `card: Some(DisclosureCard { ... })`
in Rust, or the flat card fields with `custom_card=True` in Python and
`customCard: true` in JavaScript and TypeScript. The bridge copies the
settings and icon names. Configuration and styles reset independently and
do not change expansion or replay notifications. Older providers load and
run ordinary controls. Requesting an extended setter on an unsupported
provider reports an error.

#### Style heading layers and dividers from language builders

Python, JavaScript, TypeScript, Go and Rust support normal, expanded and
disabled heading layers, and optional hover, keyboard-focus and press title
styles. [Retained C title styles](#style-retained-titles-for-pointer-and-keyboard)
Set them on an Accordion for shared styles, its direct Item for per-field
overrides, or a Collapsible for its own heading. Probe heading and divider
support independently before configuring a provider. A divider belongs to
an Accordion and appears when its presentation uses `joined`.

| Language | App probes | Apply or reset |
| --- | --- | --- |
| Python | `supports_disclosure_heading()`, `supports_disclosure_divider()` | `widget.set_disclosure_heading(DisclosureHeadingLayer.NORMAL, heading)`, `group.set_disclosure_divider(divider)`. Pass `None` to clear. |
| JavaScript and TypeScript | `supports_disclosure_heading()`, `supports_disclosure_divider()` | `node.set_disclosure_heading("normal", heading)`, `group.set_disclosure_divider(divider)`. Pass `null` to clear. |
| Go | `SupportsDisclosureHeading()`, `SupportsDisclosureDivider()` | `node.SetDisclosureHeading(cui.DisclosureHeadingNormal, &heading)`, `group.SetDisclosureDivider(&divider)`. Pass `nil` to clear. Draft builders also provide `DisclosureHeading(layer, heading)` and `DisclosureDivider(divider)`. |
| Rust | `supports_disclosure_heading()`, `supports_disclosure_divider()` | `app.set_disclosure_heading(node, DisclosureHeadingLayer::Normal, Some(&heading))`, `app.set_disclosure_divider(group, Some(&divider))`. Pass `None` to clear. Mounted builders also provide `disclosure_heading(layer, &heading)` and `disclosure_divider(&divider)`. |

A heading can carry a `DisclosureTypography`, a `DisclosureHeadingBox`,
and a title color. Include a positive font size when supplying typography.
Wrap needs a bounded width. Set the font size and line height independently
for each layer, or omit typography to inherit it. An explicit zero title
color is transparent. Pass a divider with zero thickness to remove its
layout space. Clear the divider to restore the themed one-pixel line.

Probe title-state support separately from the heading and divider capabilities.
A `DisclosureTitleStyle` supplies title typography, an explicit color, or both.
Set a stable box through a normal heading when the title needs to keep its
hit geometry as text metrics change.

| Language | App probe | Apply or clear a title state |
| --- | --- | --- |
| Python | `supports_disclosure_title_state()` | `widget.set_disclosure_title_state(DisclosureTitleState.HOVERED, style)`. Pass `None` to clear. |
| JavaScript and TypeScript | `supports_disclosure_title_state()` | `node.set_disclosure_title_state("hovered", style)`. Pass `null` to clear. |
| Go | `SupportsDisclosureTitleState()` | `node.SetDisclosureTitleState(cui.DisclosureTitleHovered, &style)`. Pass `nil` to clear. Draft builders also provide `DisclosureTitleState(state, style)`. |
| Rust | `supports_disclosure_title_state()` | `app.set_disclosure_title_state(node, DisclosureTitleState::Hovered, Some(&style))`. Pass `None` to clear. Mounted builders also provide `disclosure_title_state(state, &style)`. |

```python
from cui_bridge import (
    DisclosureDivider, DisclosureHeading, DisclosureHeadingLayer,
    DisclosureTitleState, DisclosureTitleStyle, DisclosureTypography,
)

# Apply to the joined sections from the previous example.
if app.supports_disclosure_heading():
    sections.set_disclosure_heading(
        DisclosureHeadingLayer.NORMAL,
        DisclosureHeading(typography=DisclosureTypography(font_size=17, line_height=24, wrap=True)),
    )
    sections.set_disclosure_heading(
        DisclosureHeadingLayer.EXPANDED,
        DisclosureHeading(typography=DisclosureTypography(font_size=19, line_height=26, weight=3, wrap=True)),
    )
if app.supports_disclosure_title_state():
    sections.set_disclosure_title_state(
        DisclosureTitleState.HOVERED,
        DisclosureTitleStyle(typography=DisclosureTypography(font_size=17, line_height=24, weight=2, wrap=True)),
    )
    sections.set_disclosure_title_state(
        DisclosureTitleState.FOCUS_VISIBLE,
        DisclosureTitleStyle(title_rgba=0x275DCCFF),
    )
if app.supports_disclosure_divider():
    sections.set_disclosure_divider(DisclosureDivider(
        thickness=2, inset_left=12, inset_right=12, color_rgba=0x4D80C0AA,
    ))
```

Build your provider and follow the language setup guides to set the Python
import path, bridge library, or Node addon location. Go and Rust use bundled
sources by default. Run from the repository root without a font for a
headless click and an in-app status update. The five examples apply the heading
styles, title interaction styles and divider when supported by the provider.

```sh
PYTHONPATH=bindings/python python bindings/python/examples/workspace_preferences.py
node bindings/node/examples/workspace-preferences.cjs
node bindings/typescript/examples/workspace_preferences.ts
(cd bindings/go && go run ./examples/disclosure_preferences)
(cd bindings/rust && cargo run --example disclosure_preferences)
```

The TypeScript command needs Node with type stripping. With a native-capable
provider, pass `--font /path/to/font.ttf` in Python, a font path in JavaScript,
`-font /path/to/font.ttf` in Go or `-- /path/to/font.ttf` to the Cargo command.
Add `--features native` before the Cargo example name when building the
bundled native provider. [Python, JS and TS setup](BINDING_BUILDERS.md) ·
[Go setup](GO_BUILDERS.md) · [Rust setup](RUST_BUILDERS.md)

Immediate C also provides custom headers, measured reveal, application-defined
font families and synchronous observers. [Immediate C guide](DISCLOSURE.md)

### Configure a retained Rating from C

Create a `CUI_BRIDGE_RATING` node and set its label with `cui_bridge_set_text`.
Use the existing value and total setters. The default maximum is five, and
retained Rating accepts at most ten marks.

```c
#include <cui/cui_bridge.h>

cui_bridge_status configure_delivery_rating(cui_bridge_app *app, cui_bridge_node rating) {
    const cui_bridge_rating_config_v1 options = {
        .struct_size = sizeof options,
        .schema_version = 1,
        .flags = CUI_BRIDGE_RATING_HALF_STEPS_V1 |
                 CUI_BRIDGE_RATING_HOVER_PREVIEW_V1 |
                 CUI_BRIDGE_RATING_CLEARABLE_V1 |
                 CUI_BRIDGE_RATING_CUSTOM_FILL_V1,
        .design_size = CUI_BRIDGE_SIZE_SM,
        .width = 280,
        .fill_rgba = 0xbe3155ffu
    };
    cui_bridge_status status = cui_bridge_rating_configure_v1(app, rating, &options);
    return status == CUI_BRIDGE_OK ? cui_bridge_set_value(app, rating, 2.5) : status;
}
```

Width 0 uses the natural size. Set `outline_icon` and `fill_icon` to existing Icon
resource handles from the same app to replace either star mask. Use white
artwork for a monochrome tint. The bridge retains one reference per handle field and releases
it on option replacement, reset or node removal. Shared resources may be
updated between frames. An empty or unpreparable resource uses the default star
for that mask. The Icon resource budget and provider requirements still apply.
[Icon resource API](BRIDGE_ICON_RESOURCES.md)

The setter copies the configuration and leaves any queued change intact.
`cui_bridge_rating_get_config_v1` fills a size- and version-initialized record.
Use `cui_bridge_set_design_size` to resize an ordinary or configured Rating.
It updates the configured size and preserves any authored width and masks.
Pass NULL to the config setter to restore the inherited size and legacy presenter. The next step
normalizes the current numeric value to the active grid. Normalization can
queue a change as before. Hover preview leaves the value and event queue
untouched. Read-only and disabled prevent user changes. Use
`cui_bridge_set_control_cursor_v1` to set the cursor on enabled marks and
Clear. `CUI_BRIDGE_CURSOR_INHERIT_V1` restores the ordinary cursor.
[Report review example](../bindings/bridge/examples/notification_composition.c)

When loading a shared provider, require the configure, get and size symbols and
verify that the reported size equals your record size before offering these
options.

### Build a feedback form with Rating

The same retained Rating options are available in Python, JavaScript,
TypeScript, Go and Rust. Use the existing change callback to update an app
label or persist the committed score. A hover preview produces no change.
With half steps enabled the callback carries a number such as `3.5`.
The examples probe support and keep whole scores on earlier providers.

| Language | Probe | Configure, read and reset |
| --- | --- | --- |
| Python | `app.supports_rating_options()` | `rating.configure(RatingConfig(...))`, `rating.get_config()`, `rating.reset_config()` |
| JavaScript / TypeScript | `app.supports_rating_options()` | `rating.configure({...})`, `rating.get_config()`, `rating.reset_config()` |
| Go | `app.SupportsRatingOptions()` | `cui.ConfiguredRating(key, config)` or `rating.ConfigureRating(config)`, `rating.RatingConfig()`, `rating.ResetRating()` |
| Rust | `app.supports_rating_options()` | `app.configured_rating(parent, key, &config)` or `app.configure_rating(node, &config)`, `app.rating_config(node)`, `app.reset_rating(node)` |

Set up Python and the Node addon with the [builder guide](BINDING_BUILDERS.md).
Run the feedback examples from the repository root. The commands exercise the
UI, commit a rating, and update the visible feedback label in headless mode.
Set `CUI_BRIDGE_LIBRARY` and `CUI_NODE_ADDON` to your provider and addon paths
when running directly from a checkout. An installed package can supply them.

```sh
PYTHONPATH=bindings/python python bindings/python/examples/rating_options.py
node bindings/node/examples/rating-options.cjs
node bindings/typescript/examples/rating_options.ts
(cd bindings/go && go run ./examples/rating_options)
(cd bindings/rust && cargo run --example rating_options)
```

The TypeScript command needs Node with TypeScript execution support. To open a
native window, use an SDL-enabled provider and pass a TrueType font path.
Python takes `--font /path/to/font.ttf`. JavaScript takes the font as its first
argument. For a bundled Linux build use `go run -tags cui_native
./examples/rating_options -font /path/to/font.ttf` or `cargo run --features
native --example rating_options -- /path/to/font.ttf` from the respective
binding directory. Use the Go or Rust example to see how to create heart
masks as shared Icon resources. Release a mask after resetting or removing
the Rating. A config snapshot reuses those resources.

[Python](../bindings/python/examples/rating_options.py) ·
[JavaScript](../bindings/node/examples/rating-options.cjs) ·
[TypeScript](../bindings/typescript/examples/rating_options.ts) ·
[Go](../bindings/go/examples/rating_options/main.go) ·
[Rust](../bindings/rust/examples/rating_options.rs)

### Configure a retained pager from C

The bridge keeps the page on a `CUI_BRIDGE_PAGINATION` node. Set its total and initial value through `cui_bridge_set_total` and `cui_bridge_set_value`. Use the shared design-size setter for XS through 9XL and the V1 configuration for navigation and labels. For a dynamically loaded provider, probe the optional Pagination V1 symbols and check the version bit and exact layout size before using the extended options. A configured pager or one with an explicit design size or custom height uses the extended theme paint, including the current-page outline and pointer feedback. The default retained pager keeps the original paint.

```c
#include <cui/cui_bridge.h>

cui_bridge_status configure_results_pages(cui_bridge_app *app, cui_bridge_node pager,
                                          float content_width) {
    cui_bridge_pagination_config_v1 options = {
        .struct_size = sizeof options,
        .schema_version = CUI_BRIDGE_PAGINATION_V1,
        .flags = CUI_BRIDGE_PAGINATION_CHEVRONS | CUI_BRIDGE_PAGINATION_JUMP_MENU,
        .visible_pages = 5,
        .available_width = content_width,
        .group = "Pages de résultats",
        .previous = "Précédente",
        .next = "Suivante",
        .earlier_pages = "Pages précédentes",
        .later_pages = "Pages suivantes",
    };
    cui_bridge_status status = cui_bridge_pagination_configure_v1(app, pager, &options);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_design_size(app, pager, CUI_BRIDGE_SIZE_BASE);
    return status;
}
```

Run configuration on the bridge owner thread outside `cui_bridge_step`. A positive `available_width` wraps at that many logical pixels. A zero width uses one row with the default visual sizing. A control wider than the wrap width keeps its natural size. The jump menu places itself in the current host viewport and is available in numbered mode. `CUI_BRIDGE_PAGINATION_COUNTER` selects a page count. `CUI_BRIDGE_PAGINATION_ICON_ONLY` selects just Previous and Next SVG controls with accessible names and takes priority over the other flags.

#### Fit the pager to the current pane

When the parent has a definite width, opt into automatic wrapping once.
Leave `options.available_width` at zero in `configure_results_pages` to
wrap at the allocation. A positive override caps the width used for wrapping.

```c
cui_bridge_status status = configure_results_pages(app, pager, 0);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_visual_size(app, pager, -1, 0);
```

The pager fills the inner width of a definite Column or its share of a
definite Row. It wraps and lays out following controls in the resize frame.
A positive visual width reserves that much space in a Row. The pager clips
any control wider than its allocation. A zero allocation omits the pager
and its jump menu until space is available. Width zero restores the V1
sizing policy. An unresolved fill request also uses that policy. Keep height
zero here and use the independent custom height for individual controls.
The builder examples continue to use their explicit V1 wrap widths.

The bridge copies each label, up to 127 UTF-8 bytes plus NUL. Empty fields use English defaults. Labels are single-line and control characters are rejected. Configuration storage is allocated only on use, with one 916-byte configuration per configured node plus a single pointer table bounded by the app's node capacity. Invalid updates and allocation failures preserve the prior configuration. Read it back with a size- and version-initialized `cui_bridge_pagination_get_config_v1` output. Passing NULL to the configure call clears the override. Size, value and total use their independent setters. Both chevron layouts use the current bridge viewport for delayed mouse and pen hover labels. Touch and keyboard can still navigate using the same accessible names.

Set a custom height with `cui_bridge_pagination_set_custom_size(app, pager, 52.5f)` and read it back with `cui_bridge_pagination_get_custom_size`. These optional provider exports take a plain C `float`. Passing zero restores the named size. The V1 copied configuration and named size setter are independent and can be changed while the custom height is active. The Python, JS/TS, Go and Rust builders discover the custom height exports independently of V1 navigation. [Sizing rules](NUMERIC.md#pagination)

The existing scalar `CUI_BRIDGE_EVENT_CHANGE` delivers the final page via the normal bridge queue. Configuring, opening or dismissing a jump menu does not add an event. A committed jump uses the same queue and value as a Next action. The frame API's synchronous typed callback remains available through [immediate C submission](NUMERIC_SELECTION_EVENTS.md). Python, JS/TS, Go and Rust expose the V1 configuration with their existing page-change callbacks.

### Load a retained DataTable row window

Use an indexed source for a result with a known count and random access
by position. `cui_bridge_data_table_set_window_source_v1` copies the
headers and opens an empty window. The full count determines scroll
extent and accessible row positions, up to
`CUI_BRIDGE_DATA_TABLE_WINDOW_ROW_LIMIT_V1` (100,000). The resident capacity
is a separate row limit. It must be between 1 and
`cui_bridge_data_table_max_row_capacity_v1()`. CUI holds one copied window
within the app-wide 32 MiB DataTable budget.

After a successful step, call `cui_bridge_data_table_claim_window_v1` with
the exact size of `cui_bridge_data_table_window_request_v1`. A request
contains the zero-based offset `first`, `count`, a unique `id` and the
visible half-open interval `[visible_begin, visible_end)`. CUI includes
nearby rows when capacity allows. If the visible interval is taller than
capacity, CUI requests the leading rows and shifts the range when needed
to include a current or pending keyboard destination. `CUI_BRIDGE_EMPTY` means there is
no demand to claim. Use `cui_bridge_data_table_reveal_index_v1` between
steps for jumps or deep links.

```c
#include <cui/cui_bridge.h>

cui_bridge_status open_inbox(cui_bridge_app *app, cui_bridge_node table) {
    const char *const headers[] = {"Subject", "Status"};
    cui_bridge_status status = cui_bridge_data_table_set_window_source_v1(
        app, table, headers, 2, 100000, 24);
    if (status != CUI_BRIDGE_OK)
        return status;
    return cui_bridge_data_table_reveal_index_v1(app, table, 75000);
}

/* Invoke on the UI thread with worker-owned response data after a successful
   step. Use exactly request.count rows in the original source column order. */
cui_bridge_status apply_inbox_window(cui_bridge_app *app, cui_bridge_node table,
                                    cui_bridge_data_table_window_request_v1 request,
                                    const char *const *cells, const uint32_t *keys) {
    return cui_bridge_data_table_complete_window_v1(app, table, request.id, 2,
                                                     cells, keys, request.count);
}
```

Pass the copied claim to your worker. On completion, return the entire
requested interval with row-major cells and unique nonzero row keys. Keep
keys stable within the result set. CUI copies the data before returning.
CUI preserves the vertical offset and applied keyed selection when a new
window evicts the previous one. Loaded keyed cells keep their ordinary
input and notification APIs. Reads and bounds queries for unloaded positions
return `CUI_BRIDGE_EMPTY`. [Plain row navigation](TABLE.md#reach-unloaded-rows-from-the-keyboard)
can scroll into a missing range. Delivery moves focus to the real row
without selecting it or replaying activation. Shift selection still requires
loaded data throughout the range.

An allocation or payload error preserves the current rows and the claim.
A successful scroll beyond a claimed range, a changed programmatic jump,
a disabled or loading table, an omitted or failed step, or source
replacement can retire a pending claim. Discard `CUI_BRIDGE_STALE_HANDLE`.
Use `cui_bridge_data_table_cancel_window_v1` with `retry=1` to make another
claim for the current viewport, or `retry=0` to wait for a new visible
range or keyboard destination. Cancellation retires the logical request. The application owns I/O
and transport cancellation. Use a new indexed source when the total or sort
order changes. This clears selection and returns the viewport to the top.
Use dense page appends for a server cursor that only advances forward.
Language builders currently expose dense snapshots and page appends.

Build and run the [offline inbox](../bindings/bridge/examples/data_table_window.c).
Pass a path to a font on an SDL-enabled build to open its native window.
Deliver the initial rows, focus a cell and press End to request the
bottom of the inbox. Omit the argument for the headless replay.

```sh
cmake --build build --target bridge_data_table_window_example
./build/bridge_data_table_window_example
./build/bridge_data_table_window_example /path/to/font.ttf
```

### Observe each DataTable interaction in C

After binding columns and rows, call
`cui_bridge_data_table_set_interactions_v1(app, table, 1)` between steps.
For a runtime-loaded provider, require that symbol and
`CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1` in
`cui_bridge_notification_value_payloads_v1()`.

After step, include that bit in `cui_bridge_poll_value_notification_v1`.
Handle the `CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION` records in their
queue order. Each record belongs to the DataTable handle and completed frame,
with source and frame-local index when their flags are set. It copies its
values and has an empty text buffer. Allow space for the NUL terminator.

| Record | Copied value |
| --- | --- |
| Selection CHANGE | Previous and current row key and column, and the selection mode. |
| Sort CHANGE | Previous and current column and direction. The owner sorts and rebinds its rows. |
| Cell ACTIVATE | Stable row key and column. Repeated invocation is delivered even when selection already matches. |
| Context REQUEST | Stable target from a secondary press. A column-header request has row key zero. The owner decides whether to open a menu. |

Columns are one-based. Zero means no column or row. The exact capture setting
survives a successful matrix replacement. Setting it to zero stops future
capture. Older polling modes skip exact records while draining the same queue.
Each exact record uses one of the app's `max_events` slots. On exhaustion the
step returns `CUI_BRIDGE_CAPACITY`, the queued prefix survives, and the applied
state is still readable. An opt-in poll may also read the existing aggregate
TABLE records. Handle each side effect through one path.

The [C inbox](../bindings/bridge/examples/data_table_interactions.c) changes
the row order when a column sorts, shows the opened subject on cell or row
header activation, and reports context requests and column geometry changes.
Its default mode verifies a sort, a column move and row header activation headlessly.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_data_table_interactions_example
python scripts/test_local.py --build-dir build -- -R '^bridge_data_table_interactions_example$'
```

With a native SDL build and a TrueType font, run the interactive UI yourself.

```sh
./build/bridge_data_table_interactions_example --native /path/to/Inter-Regular.ttf
```

Python, JavaScript, TypeScript, Go and Rust expose exact cell and column records
through the shared typed poll and after-step callbacks. Use the separate
selection-set API for multi-selection.
[Go inbox](BRIDGE_VALUE_NOTIFICATIONS_GO.md#handle-datatable-interactions) ·
[Rust inbox](BRIDGE_VALUE_NOTIFICATIONS_RUST.md#handle-datatable-interactions)
[Python inbox](BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md#handle-datatable-interactions) ·
[JavaScript and TypeScript inbox](BRIDGE_VALUE_NOTIFICATIONS_JS.md#handle-datatable-interactions)

### Enable retained DataTable row headers in C

After binding the table, enable the numbered leading band. It stays fixed
during horizontal scrolling and identifies each row by the first source cell
in the accessibility tree. The bridge keeps the setting after data replacement.

```c
cui_bridge_status status =
    cui_bridge_data_table_configure_row_headers_v1(app, table, 1, 0);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_data_table_set_row_header_events_v1(app, table, 1);
```

Width zero uses the 40-pixel default. An explicit width accepts 16 to 256
logical pixels. To hide the band, pass zero for both enabled and width.
`cui_bridge_data_table_row_header_bounds_v1` takes a stable row key and reads
mounted geometry from the last completed layout, including mounted overscan.

Header activation and secondary-click context requests use the independent
`CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1` mask in the typed poll. Read
`event.payload.data_table_row_header` for the row key, reason and available
input evidence. In Row mode, a selection change precedes its activation.
In Cell or Column mode, the header can still be focused and invoked while
the current selection stays in that mode. Context requests let the app choose
whether to open a menu. The runnable C inbox handles both records after step.
Python, JavaScript, TypeScript, Go and Rust support the layout and copied
records. Custom retained row header content remains open.
[Python](BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md#enable-datatable-row-headers) ·
[JavaScript and TypeScript](BRIDGE_VALUE_NOTIFICATIONS_JS.md#enable-datatable-row-headers) ·
[Go](BRIDGE_VALUE_NOTIFICATIONS_GO.md#enable-datatable-row-headers) ·
[Rust](BRIDGE_VALUE_NOTIFICATIONS_RUST.md#enable-datatable-row-headers)

### Resize and reorder retained DataTable columns in C

Set one layout per source column after binding the matrix. The bridge copies
these descriptors. In a three-column inbox, the first two columns can trade
places, and the first column can resize between 120 and 360 logical pixels.
The last column stays in place.

```c
const cui_bridge_data_table_column_layout_v1 columns[] = {
    {.width = 220, .minimum = 120, .maximum = 360,
     .flags = CUI_BRIDGE_DATA_TABLE_COLUMN_RESIZABLE_V1 |
              CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1},
    {.width = 140, .flags = CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1},
    {.width = 100},
};
cui_bridge_status status = cui_bridge_data_table_configure_columns_v1(
    app, table, columns, 3, sizeof columns[0]);
```

Drag a grip to resize or drag a movable header to reorder. A focused header
also moves with Ctrl+Left/Right. A focused resize grip supports Left/Right in
8-pixel steps. A nonmovable column is a barrier. A maximum of zero means
65536. Widths are finite and at least 16, or the specified minimum if higher.

Keep input arrays in source order. Existing cell and header bounds lookups
still take source indices. The new `cui_bridge_data_table_get_column_layout_v1`
returns the current width and zero-based visual position for a zero-based
source column. Same-column-count keyed refreshes preserve width, flags and
visual order, including during a resize or reorder. A positional replacement
or a change to the column count restores default widths and order. Passing
`NULL, 0, sizeof columns[0]` to
the configure API also resets the layouts. Configuration and reset are silent.

For after-step observation, call
`cui_bridge_data_table_set_column_events_v1(app, table, 1)` and request
`CUI_BRIDGE_VALUE_DATA_TABLE_GEOMETRY_V1` in the shared typed poll. Handle
`CUI_BRIDGE_DATA_TABLE_COLUMN_WIDTH_V1` and
`CUI_BRIDGE_DATA_TABLE_COLUMN_MOVE_V1` in `payload.data_table_geometry`.
Each CHANGE gives the one-based source key, previous and applied width or
zero-based display index, and available input evidence. Runtime-loaded
clients check the optional exports and capability bit. Python, JavaScript,
TypeScript, Go and Rust expose layouts and exact width and move records.
[Python guide](BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md#resize-and-reorder-datatable-columns) ·
[JavaScript and TypeScript guide](BRIDGE_VALUE_NOTIFICATIONS_JS.md#resize-and-reorder-datatable-columns) ·
[Go guide](BRIDGE_VALUE_NOTIFICATIONS_GO.md#resize-and-reorder-datatable-columns) ·
[Rust guide](BRIDGE_VALUE_NOTIFICATIONS_RUST.md#resize-and-reorder-datatable-columns)

### Set padding on a retained DataTable column

After binding the matrix, pass the zero-based source column and physical
padding. It applies to that column's leaf heading and body cells, including
custom content and embedded Buttons.

```c
const cui_bridge_data_table_column_padding_v1 padding = {
    .left = 12, .right = 8, .top = 2, .bottom = 2,
};
cui_bridge_status status = cui_bridge_data_table_set_column_padding_v1(
    app, table, 1, &padding, sizeof padding);
```

Each edge accepts finite values in 0–4096 logical pixels. An all-zero record
uses flush padding. Pass NULL with the same record size to restore the default
four-pixel inset. The getter returns the authored values before fitting, or
EMPTY when the column inherits its padding. Dynamic providers can probe both
V1 symbols.

Set padding on the owner thread between steps. The copy follows the source
column through visual reordering, column layout reset and keyed replacement
with the same column count. Positional updates and changed column counts clear
it. First use allocates one bounded block from the table budget. Clearing the
last override frees it. Budget, allocation and validation errors preserve the
previous state.

The column width, body row height and cell hit box stay intact. A cell Button
fits within the padded space and leaves focus and accessibility order when
its footprint is fully clipped. Setting padding emits no interaction event.
Language wrappers remain open.

Build and run the composed C inbox to see a padded Status heading and
**Review draft** Button. Add `--native /absolute/path/to/font.ttf` with the SDL
build to open a window.

```sh
cmake --build build --target bridge_data_table_interactions_example
./build/bridge_data_table_interactions_example --content
```

[C inbox](../bindings/bridge/examples/data_table_interactions.c)

### Pin retained DataTable columns in C

After binding the matrix, call `cui_bridge_data_table_set_pinned_column_count_v1`
to freeze the first columns in the current display order. This example pins
one column. Pass zero to unpin all columns.

```c
cui_bridge_status status =
    cui_bridge_data_table_set_pinned_column_count_v1(app, table, 1);
```

Pinned headers and cells remain fixed when the rest of the table scrolls
horizontally. A numbered row header, if enabled, sits to their left. Column
reordering stays within the pinned or scrolling region. Use
`cui_bridge_data_table_get_pinned_column_count_v1` to read the applied count.
For a dynamic provider, probe both exports before enabling pins.

Changing the count resets horizontal scroll and emits no interaction event.
Vertical scrolling, selection and sort keep their state. Same-count keyed
refreshes preserve the prefix. Positional updates and changed column counts
clear it. A width and order reset keeps the count and applies it to restored
source order. Keep the pinned widths within the viewport when the scrolling
columns need space beside them.

The runnable inbox [fits the table to its padded column](TABLE.md#fit-a-retained-datatable-to-a-responsive-pane)
and verifies that Subject stays fixed while Status scrolls. Build the `bridge_data_table_interactions_example`
target and run `./build/bridge_data_table_interactions_example --pin`.
Add `--native /absolute/path/to/font.ttf` to open the example.
[Runnable C inbox](../bindings/bridge/examples/data_table_interactions.c)

### Select multiple retained DataTable rows or cells in C

Bind the matrix before configuring the table. Choose a capacity for the
number of selected items, up to 4096. An unmodified click replaces the
selection. Shift extends a range and Ctrl or Command toggles individual
items. The same reducer handles pointer, keyboard and accessibility input.

```c
/* Between steps, after binding a keyed matrix with row keys 31 and 11. */
cui_bridge_status status =
    cui_bridge_data_table_configure_multi_selection_v1(app, table, 64);
if (status == CUI_BRIDGE_OK) {
    const cui_bridge_data_table_selection_pair_v1 selected[] = {{31, 0}, {11, 0}};
    status = cui_bridge_data_table_replace_selection_set_v1(app, table, selected, 2);
}
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_data_table_set_selection_set_events_v1(app, table, 1);
```

Row selection uses `(row_key, 0)`, column selection uses `(0, source_column)`,
and cell selection uses both keys. Columns are one-based and keep their
identity after reordering. Use `cui_bridge_data_table_get_selection_set_v1`
with a caller-owned buffer for current membership. If it returns
`CUI_BRIDGE_CAPACITY`, allocate for the required count and retry. The existing
state query gives the primary pair, which can be outside the current set after
a toggle.

Replacing the set copies unique, currently bound pairs. The last pair becomes
the primary and range anchor. An empty replacement clears the set. Invalid
input leaves the previous selection intact. The replacement and configuration
setters do not enqueue events. A same-column-count keyed refresh preserves
surviving keys. A positional replacement, selection mode change or change
in the column count clears selection. Configure capacity zero to restore
single selection.

To observe each applied change after step, request
`CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1` from
`cui_bridge_poll_collection_notification_v1`. Each notice contains previous and
applied primary pairs, the selection mode, and available input evidence. The
poll copies the previous and applied sets into caller buffers sorted by
`(row, column)`. If any buffer is too small, use the required sizes to retry
the same queue entry. Runtime-loaded C clients can detect this feature by
resolving the selection-set exports and collection poll.

The poll drains the same queue as ButtonGroup, exact table operations, and
the existing aggregate table changes. Use one event path for each application
side effect. Older polls skip exact set records. Python, JavaScript,
TypeScript, Go and Rust expose selection-set configuration, readback and exact events.
[Python multi-selection](BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md#select-and-archive-several-datatable-rows) ·
[JavaScript and TypeScript multi-selection](BRIDGE_VALUE_NOTIFICATIONS_JS.md#select-and-archive-several-datatable-rows) ·
[Go multi-selection](BRIDGE_VALUE_NOTIFICATIONS_GO.md#select-and-archive-several-datatable-rows) ·
[Rust multi-selection](BRIDGE_VALUE_NOTIFICATIONS_RUST.md#select-and-archive-several-datatable-rows)

Live selection storage, scratch and queued set snapshots share a 4 MiB
per-app budget. A range that exceeds the configured table capacity is rejected
without undoing earlier accepted operations. If snapshot storage or queue
capacity runs out, step reports capacity, already queued records survive, and
the current selection remains available for readback.

Run the inbox, select rows and choose **Archive selected**. The first command
after building runs a headless selection and archive check. The second opens
the optional native demo when the bridge includes SDL.

```sh
cmake --build build --target bridge_data_table_interactions_example
./build/bridge_data_table_interactions_example --multi
./build/bridge_data_table_interactions_example --multi --native /path/to/Inter-Regular.ttf
```

### Replace DataTable rows without losing the viewport

Use `cui_bridge_data_table_set_keyed` for a retained DataTable with changing
rows. Assign each logical row a distinct nonzero `uint32_t` key and reuse that
key wherever the row appears in later updates. Call the setter on the bridge's
UI thread between steps. Headers, cells and keys are copied during the call.

```c
#include <cui/cui_bridge.h>

cui_bridge_status update_inbox(cui_bridge_app *app, cui_bridge_node table,
                               const char *const *cells, const uint32_t *keys,
                               uint32_t row_count) {
    const char *headers[] = {"Subject", "Sender"};
    return cui_bridge_data_table_set_keyed(app, table, headers, 2, cells, keys,
                                          row_count);
}
```

Pass a flat row-major array of two strings per row to the example and one
key per row. For an empty table, pass zero rows with NULL cells and keys.
The ordinary setter accepts up to 32 rows, 16 columns and 128 UTF-8 bytes per
header or cell.
Invalid keys, invalid data or allocation failure preserve the previous table.

A successful replacement keeps the first visible row at its previous offset
where scroll bounds allow. If its key disappears, the former row index is
clamped to the new data. Selection and keyboard navigation follow surviving
keys and column positions. A removed selection clears, and the existing sort
request remains if its column position survives. The setter queues no change
event. Cell text and bounds lookups use zero-based indices in the current
matrix. Step the bridge before reading the new layout bounds.

The legacy `cui_bridge_data_table_set` uses keys 1 through row count and resets
the retained table state. Switching to keyed updates can retain matching old
keys. Keyed updates are available in the
[Python](BINDING_BUILDERS.md#keep-a-python-datatables-scroll-position-during-updates),
[JavaScript/TypeScript](BINDING_BUILDERS.md#keep-a-javascript-or-typescript-datatables-scroll-position-during-updates),
[Go](GO_BUILDERS.md#keep-the-visible-datatable-row-during-a-go-update),
and [Rust](RUST_BUILDERS.md#keep-the-visible-datatable-row-during-a-rust-update)
builders.

### Retain more than 32 DataTable rows in C

Query `cui_bridge_data_table_max_row_capacity_v1()` and choose a nonzero
row capacity at least as large as the submitted row count. Pass the capacity
along with each row-major snapshot to
`cui_bridge_data_table_set_keyed_capacity_v1`. Both V1 symbols must be available
when loading the bridge dynamically. The C provider supports capacities up to
10,000 rows. See the corresponding language APIs for
[Python](BINDING_BUILDERS.md#retain-more-than-32-rows-in-python),
[JavaScript and TypeScript](BINDING_BUILDERS.md#retain-more-than-32-rows-in-javascript-or-typescript),
[Go](GO_BUILDERS.md#retain-more-than-32-rows-in-go), and
[Rust](RUST_BUILDERS.md#retain-more-than-32-rows-in-rust).

The setter copies headers and cells of up to 128 UTF-8 bytes each, with up to
16 columns. Pass zero rows and NULL cells and keys for an empty table. The
bridge allocates for the submitted rows even when capacity is much larger.
Call on the owner thread between steps, just as with the ordinary keyed setter.

The app shares a 32 MiB budget across opted-in matrices. This covers CUI's
allocation requests for owned matrix metadata, row and cell views, copied
UTF-8 with terminators, and Base indexes. Allocator overhead, application input
arrays and ordinary 32-row matrices sit outside that budget. While staging a
replacement the old allocation stays live. The opted-in allocations can
therefore briefly total up to 64 MiB. Replacing a table credits its old charge
when checking the retained budget. Removing a table, switching to an ordinary
setter, or destroying the app releases its charge.

An invalid count, key or string returns `CUI_BRIDGE_INVALID_ARGUMENT`. A
request beyond the provider's maximum or available app budget returns
`CUI_BRIDGE_CAPACITY`. An allocator failure returns `CUI_BRIDGE_OUT_OF_MEMORY`.
Each failure leaves the old matrix, selection, scroll anchor, sort and paging
edge intact. A successful keyed update preserves the surviving selections and
the viewport under the ordinary keyed rules, and clears stale paging demand.

Run `bridge_data_table_paging_example --larger` for an offline inbox that
grows from 8 to 40 rows and keeps its selection and position. The command
below runs that scenario through the private-display test wrapper.

~~~sh
cmake -S . -B build -G Ninja -DCUI_BUILD_NATIVE=OFF -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_data_table_paging_example
python scripts/test_local.py --build-dir build -R '^bridge_data_table_capacity_example$'
~~~

### Show a retained DataTable loading state

After binding column headers, including for an empty initial matrix, use
`cui_bridge_data_table_set_loading_v1(app, table, 1)` on the UI thread between
steps. The headers stay mounted with interaction disabled. The body shows a
busy “Loading rows” status in place of cells and row headers. Zero is the
default. Setting the flag to zero shows the current matrix or “No rows”.

Enabling loading leaves already-applied selection and sort intact. Update the
matrix with the keyed setter during loading, and clear the flag after applying
the result. The flag survives data replacement. Changing it drops any unclaimed
load-more edge. A subsequent successful ready step can raise a new edge when
the table is still near the end. A repeated value leaves pending demand alone.
The application owns the request, cancellation and stale completions. Disable
paging before clearing loading if the source is exhausted or if retry requires
an explicit user action.

```c
/* After the app starts an initial fetch and binds the column headers. */
status = cui_bridge_data_table_set_loading_v1(app, table, 1);

/* On the UI thread after accepting a completion. */
status = cui_bridge_data_table_set_keyed(app, table, headers, column_count,
                                        cells, row_keys, row_count);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_data_table_set_loading_v1(app, table, 0);
```

Providers that export `cui_bridge_data_table_set_loading_v1` support the busy
state independently of paging or typed table events. When you want already
loaded rows to remain visible and interactive during a background fetch, pause
paging and show progress beside the table instead. [Fetch ownership example](../examples/async_fetch/README.md)

### Compose retained DataTable cells and headings in C

Bind the matrix first, then create a content slot on the UI thread between
steps. A body slot follows a nonzero row key in a keyed matrix. Pass zero
for a column heading. The source column is zero-based and stays the same
when the user moves the displayed column.

```c
/* Replace the first cell of the message with row key 309. */
cui_bridge_node subject_slot, badge, label;
status = cui_bridge_data_table_content_create_v1(app, table, 309, 0,
                                                  "design-subject", &subject_slot);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_gap(app, subject_slot, 6);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_node_create(app, subject_slot, CUI_BRIDGE_BADGE, "new", &badge);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_text(app, badge, "New");
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_node_create(app, subject_slot, CUI_BRIDGE_LABEL, "subject", &label);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_text(app, label, "Design feedback");
```

The table owns up to 64 slots, one per address. Each is a Row that can
contain Rows, Columns, Labels, Badges, Avatars, Kbd, Tags, Icons and Images.
Content is clipped to the cell or heading and is passive. Pointer, keyboard
and accessibility actions still belong to the table. The matrix text stays
available to the app and supplies the accessible name. Include important
information from the custom display in that text.

Removing the slot or its children restores the default text. Rows and
source columns that disappear keep their content dormant until the address
returns. Positional data always uses plain body cells. Remove obsolete slots
before reusing a key or source index for unrelated data. Loading hides body
slots and keeps column headings. Ordinary row virtualization still applies.

Shared C providers can be probed for
`cui_bridge_data_table_content_create_v1`. Immediate C applications can use the
[render hooks](TABLE.md) for direct composition.

The [runnable inbox](../bindings/bridge/examples/data_table_interactions.c)
uses a badge and label in the subject and a custom status heading. Its
headless run sorts rows, reorders columns, and checks both slot positions.
Configure and build it from the repository root.

~~~sh
cmake -S . -B build -G Ninja -DCUI_BUILD_NATIVE=OFF -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_data_table_interactions_example
python scripts/test_local.py --build-dir build -- -R '^bridge_data_table_content_example$'
~~~

With a native SDL build, launch
`build/bridge_data_table_interactions_example --content --native /path/to/font.ttf`.
Click Subject to sort. Focus its column heading and press Ctrl+Right to move it.

### Group retained C columns and customize row and status content

Bind the matrix before configuring groups. Each level covers every displayed
column in order. If columns are pinned, each group must sit entirely within
either the pinned or scrolling columns. For a three-column table with one
pinned column, use spans of one and two. You can configure the spans before
pinning. Both setters reject a layout that would split a group.

```c
const cui_bridge_data_table_group_v1 groups[] = {
    {.level = 0, .span = 1, .label_utf8 = "Message"},
    {.level = 0, .span = 2, .label_utf8 = "Delivery"},
};
const cui_bridge_data_table_region_v1 loading = {
    .kind = CUI_BRIDGE_DATA_TABLE_LOADING_CONTENT_V1,
};
cui_bridge_node loading_slot, loading_label;
status = cui_bridge_data_table_configure_groups_v1(app, table, groups, 2,
                                                     sizeof groups[0]);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_data_table_set_pinned_column_count_v1(app, table, 1);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_data_table_region_content_create_v1(
        app, table, &loading, sizeof loading, "inbox-loading", &loading_slot);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_node_create(app, loading_slot, CUI_BRIDGE_LABEL,
                                    "inbox-loading-label", &loading_label);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_text(app, loading_label, "Checking for messages…");
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_data_table_set_loading_v1(app, table, 1);
```

Use `CUI_BRIDGE_DATA_TABLE_ROW_HEADING_V1` with a stable row key for a numbered
row heading, `CUI_BRIDGE_DATA_TABLE_GROUP_HEADING_V1` with zero-based level and
group indices for a group heading, and `CUI_BRIDGE_DATA_TABLE_EMPTY_CONTENT_V1`
for the empty state. Leave unused fields zero. These regions share the 64-slot
limit with cells and column headings. They render passive content and preserve
the table's accessible names, actions and busy state.

Groups follow display spans as columns move. Keyed data refresh with the same
column count keeps the layout. A positional refresh or changed column count
clears it. To clear it explicitly, pass a null groups pointer and zero count.
Slots remain owned by the table when their address is absent. Remove a dormant
slot before reusing its address for unrelated content. The bridge copies
group labels and charges their storage to the retained table's memory budget.

These additional layouts and regions are available through the retained C
bridge. The five language builders expose the cell and column-heading slots
described below.

### Compose retained DataTable content from language builders

The Python, JavaScript, TypeScript and Go builders attach slots before mounting
the tree. Rust creates an owned slot after binding the table. In each case the
row key and zero-based source column are the same as in C. Pass row key zero
for a column heading. The matrix supplies the accessible text and the slots
supply passive visual content. Updating the matrix can move or suspend a slot
without rebuilding it.

| Language | Factory | Provider check |
| --- | --- | --- |
| Python | `data_table_content(key, row_key, source_column)` | `app.supports_data_table_content()` |
| JavaScript and TypeScript | `data_table_content(key, rowKey, sourceColumn)` | `app.supports_data_table_content()` |
| Go | `cui.DataTableContent(key, rowKey, sourceColumn)` | `app.SupportsDataTableContent()` |
| Rust | `app.build_data_table_content(table, row_key, source_column, key)` | `app.supports_data_table_content()` |

```python
from cui_bridge import badge, data_table, data_table_content, label

inbox = data_table("inbox").table_data(
    ["Subject", "Sender"], [["Design feedback", "Alex"]], row_keys=[80]
)
inbox.children(
    data_table_content("review-subject", 80, 0).gap(6).children(
        badge("unread", "New"), label("Design feedback")
    ),
    data_table_content("sender-heading", 0, 1).children(label("From")),
)
```

Each inbox example opens in a native SDL window when passed a font path.
Without one, it runs headlessly and verifies the subject slot after the
sort and column move. Use `--content` with the Python, Node and Rust inboxes
or `-content` with Go. TypeScript uses the same Node runtime and includes the
typed `DataTableContent` node.

[Python inbox](../bindings/bridge/examples/data_table_interactions.py) ·
[Node inbox](../bindings/node/examples/data-table-interactions.cjs) ·
[TypeScript authoring](../bindings/node/test/data-table-interactions.types.ts) ·
[Go inbox](../bindings/go/examples/data_table_interactions/main.go) ·
[Rust inbox](../bindings/rust/examples/data_table_interactions.rs)

### Add a Button to a keyed DataTable cell in C

After binding keyed rows, give an action column a Button. The factory takes a
nonzero row key and a zero-based source column. Keep a label for the original
cell in the matrix and give the Button its own action label.

```c
cui_bridge_node review;
cui_bridge_status status = cui_bridge_data_table_cell_button_create_v1(
    app, inbox, release_notes_key, 1, "review-release-notes", &review);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_text(app, review, "Review draft");
```

Use the ordinary Button setters for size, disabled state and paint. The Button
starts at XS, fills the inner cell width and centers vertically. Larger
sizes are capped at the height of the padded cell. The address shares the
64-slot limit and is exclusive with passive content. Row and column reorder
keep the address stable. Loading, a positional matrix, missing addresses and
fully clipped Button bounds suspend the Button. Removing the Button restores
the matrix text.

Pointer taps, keyboard activation and targeted accessibility actions on the
Button leave Table selection and sorting alone. Tab visits visible enabled
buttons through the normal focus order. Cell activation, grid navigation and
scrolling keep their Table behavior.

Include `CUI_BRIDGE_VALUE_DATA_TABLE_CELL_BUTTON_V1` in your notification poll
after each step. The ACTIVATE record includes the Button in `event.node` and
the Table, stable row key and one-based source column in
`event.payload.data_table_cell_button`. Test the flags before reading source
and event index. Pointer release evidence can distinguish mouse, touch and
pen. Legacy polling reports the ordinary Button Click from the same queue.
Use one drain and dispatch the action once. The typed record copies the
address and handles without borrowed text. Handle validity still follows the
retained app and its generations.

The C inbox opens Release notes on **Review draft** and demonstrates passive
content and column reordering in the same view. Build
`bridge_data_table_interactions_example` with `CUI_BUILD_BRIDGE=ON`, then run
`./build/bridge_data_table_interactions_example --content`. Add
`--native /path/to/font.ttf` with an SDL-enabled build to open the window.
The cell Button factory and typed address are currently C APIs.
[C inbox](../bindings/bridge/examples/data_table_interactions.c)

### Put a Boolean control in a keyed DataTable cell

Build a Checkbox, Switch or Toggle in a body cell after binding keyed rows.
The Switch below watches one inbox item. An initial checked value can come
from the application model via `cui_bridge_set_checked`.

```c
cui_bridge_node watch;
cui_bridge_status status = cui_bridge_data_table_cell_boolean_create_v1(
    app, inbox, incident_review_key, 1, CUI_BRIDGE_SWITCH, "watch-incident", &watch);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_text(app, watch, "Watch changes");
```

Give the control a label for its own accessible name. The matrix text stays
the name of the parent cell and returns as visible content when you remove
the slot. Body factories share one slot per address and the table's 64-slot
limit. The control starts at XS. Its content centers in the padded cell and
clips to that cell. A row scrolled beyond the center of the control, a
horizontally clipped slot, a missing key or column, loading and positional
snapshots can suspend the control. A suspended slot keeps its checked value.

The regular notification poll yields `CUI_BRIDGE_NOTIFY_CHANGE` with
`CUI_BRIDGE_PAYLOAD_BOOLEAN` and the applied value in
`event.payload.boolean_value`. Resolve a live `event.node` to the table,
original row key and zero-based source column with
`cui_bridge_data_table_cell_control_address_v1`. This also works on keyed
cell Buttons and while a slot is suspended. Programmatic writes do not
raise a change. Use one notification drain to apply any side effects.
The Boolean record contains the final value for that submission.
The legacy extended poll reports an ordinary Change and checked value.
The existing Button notification retains its one-based column and copied
activation evidence.

The C inbox demonstrates **Watch changes** next to passive slots,
**Review draft**, and column reordering. Build and run it from the repo root.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_data_table_interactions_example
./build/bridge_data_table_interactions_example --content
```

The default run exercises the C example headlessly. Add
`--native /path/to/font.ttf` to launch the inbox with an SDL-enabled build.
The Boolean factory and live address query are currently retained C APIs.
[C inbox](../bindings/bridge/examples/data_table_interactions.c)

### Edit a keyed DataTable cell in C

After binding keyed rows, attach a single-line Input to a stable row key and
zero-based source column. The key string also names the field for screen
readers. Use the ordinary Input setters to set its draft and placeholder.

```c
cui_bridge_node workflow;
cui_bridge_status status = cui_bridge_data_table_cell_input_create_v1(
    app, inbox, design_feedback_key, 1, "Edit workflow status", &workflow);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_text(app, workflow, "Unread");
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_input_set_submit_notifications_v1(app, workflow, 1);
```

The Input starts at XS. It fills the padded width by default, and a positive
authored width or height is capped at the available cell size. The edit box
must fit in its visible pane. When scrolling clips it or loading hides it, the
field suspends and releases focus, the caret and IME ownership. Its draft
survives suspension and keyed refresh. The matrix value supplies the accessible
name of the enclosing grid cell and the fallback text when the field is clipped.
Each address can hold one child or passive slot within the table's 64-slot
budget.

After a step, poll with `CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1` to get the copied
text from each Enter, with its keyboard source and event index. The ordinary
Change carries the final applied draft for that submission. Either can drive
a model update. To save only on Enter, update your model from Submit and use
Change for draft feedback. Resolve the live node using
`cui_bridge_data_table_cell_control_address_v1` even if the row is currently
offscreen. Programmatic writes emit no notification.

The runnable C inbox on this page adds an editable **Workflow** status in
the **Design feedback** row. Press Enter to save the status and update the
matrix. Run the same `--content` example with `--native /path/to/font.ttf`
to try editing in an SDL window. The factory and live address query are
available to C callers. [C inbox](../bindings/bridge/examples/data_table_interactions.c)

### Edit a number in a keyed DataTable cell

Bind the keyed rows, then place a NumberInput at the row key and zero-based
source column. The key names the editor for assistive technology. Use the
ordinary NumberInput range and value setters.

```c
cui_bridge_node hours;
cui_bridge_status status = cui_bridge_data_table_cell_number_input_create_v1(
    app, inbox, release_notes_key, 2, "Review hours", &hours);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_range(app, hours, 0.5, 8, 0.5);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_value(app, hours, 2);
```

The editor starts at XS. It centers vertically and fits both step buttons
into the padded cell width. Choose a positive width to cap it, or grow the
row if a larger size or line height needs more space. The matrix supplies
the grid cell's accessible name and appears in place of the editor when the
editor is too tall or cannot fit in the visible pane. Movement retires old
input and focus while keeping the editor's draft and applied value.

After step, poll with `CUI_BRIDGE_VALUE_SCALAR_V1` and match
`CUI_BRIDGE_NOTIFY_CHANGE` from the editor handle. Read
`event.payload.scalar_value` and resolve the table, row key and source
column using `cui_bridge_data_table_cell_control_address_v1`. The numeric
field follows the ordinary NumberInput rules. A parseable draft can apply a
value while you type. Enter or an ordinary editing blur normalizes it to the
configured range. A step button adjusts the value independently of table
selection. Rebind the matrix if you want the new value shown in fallback
text. Programmatic value writes emit no Change.

The C inbox includes a **Review hours** editor on the **Release notes** row.
The headless run presses its increment button and verifies the updated
matrix. Add `--native /path/to/font.ttf` with an SDL-enabled build to open
the inbox in a window.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_data_table_interactions_example
./build/bridge_data_table_interactions_example --cell-layout
```

The dedicated factory is available in retained C.
[C inbox](../bindings/bridge/examples/data_table_interactions.c)

### Edit a multiline note in a keyed DataTable cell

Bind keyed rows first, then mount a Textarea at the row key and zero-based
source column. The widget owns the draft while the table owns its matrix.

```c
cui_bridge_node note;
cui_bridge_status status = cui_bridge_data_table_cell_textarea_create_v1(
    app, inbox, design_feedback_key, 2, "Design review note", &note);
const cui_bridge_textarea_layout_v1 layout = {
    .struct_size = sizeof layout,
    .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
    .flags = CUI_BRIDGE_TEXTAREA_NO_INDENT_V1,
};
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_textarea_configure_layout_v1(app, note, &layout);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_text(app, note, "Check the keyboard flow.");
```

The editor uses the padded cell's width and height. Positive extents cap
either dimension. Use a larger table size for taller rows. Textarea row
counts and auto-grow do not change DataTable row height. The field scrolls
overflow internally. Read-only mode keeps selection, and the no-indent
flag lets Tab leave the editor. Enter inserts a newline. Use
`CUI_BRIDGE_VALUE_TEXT_V1` to read the copied Change after step. Resolve the
same handle through `cui_bridge_data_table_cell_control_address_v1` for the
table and source address. Editing keeps the grid's selection independent.

Loading or clipping withdraws focus and text input. When the cell moves
within the table or changes size, input addressed to its old box retires. The draft remains
with the same row key. The matrix text appears when the editor cannot fit.
The dedicated factory is available in retained C.

Run the [C inbox](../bindings/bridge/examples/data_table_interactions.c)
with `--cell-layout` to edit **Design review note** in the Review column.
The example copies the changed note into application state.

### Choose a value in a keyed DataTable cell

Mount a retained Select after binding the table's keyed rows. The factory
takes the stable row key and zero-based source column. Its key names the
field for assistive technology. Add direct Item options and use their handles
to seed and read the selection.

```c
cui_bridge_node workflow, queued;
cui_bridge_status status = cui_bridge_data_table_cell_select_create_v1(
    app, inbox, design_feedback_key, 1, "Workflow status", &workflow);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_node_create(app, workflow, CUI_BRIDGE_ITEM, "queued", &queued);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_text(app, queued, "Queued");
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_selected(app, workflow, queued);
```

Use `cui_bridge_set_detail_text` on the Select to show a placeholder when
selection is empty. Options may be disabled individually. The XS trigger
fills the padded cell. The popup can extend beyond the table, within the
window. When clipping, loading or a missing address hides the trigger,
the popup closes and the selected option stays attached to the row key.
Each address accepts one control or passive slot within the 64-slot budget.
The matrix text remains the accessible name of the cell itself and may be
shown while the trigger is clipped.

After step, poll with `CUI_BRIDGE_VALUE_SELECTION_V1`. A user change yields
`CUI_BRIDGE_NOTIFY_CHANGE` with the Select as `event.node` and the applied
option as `event.payload.selected`. Resolve the live Select to its row and
source column with `cui_bridge_data_table_cell_control_address_v1`.
Save the selected value in your model and rebind the matrix if it changed.
Table selection is independent. Owner writes remain silent.

The [C inbox](../bindings/bridge/examples/data_table_interactions.c)
uses this path to save a checked workflow status. Build and run it headlessly
from the repository root.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_data_table_interactions_example
./build/bridge_data_table_interactions_example --select
```

With the SDL backend enabled, add `--native /path/to/font.ttf` to try the
same inbox in a window. The keyed Select factory is a retained C API.
The example configures a [separate shadow on the Workflow options panel](BRIDGE_PART_SHADOWS.md#choice-controls-and-their-popup-panels).

### Compose controls in a keyed DataTable cell

Bind the keyed rows first. Create a live Row at the stable row key and
zero-based source column. Add controls with the ordinary retained builders.

```c
#include "cui/cui_bridge.h"

cui_bridge_status add_incident_actions(cui_bridge_app *app, cui_bridge_node inbox,
                                       uint32_t incident_key) {
    cui_bridge_node actions, open, choice, ready, approved;
    cui_bridge_status status = cui_bridge_data_table_cell_live_content_create_v1(
        app, inbox, incident_key, 1, "Incident actions", &actions);
    if (status != CUI_BRIDGE_OK)
        return status;
    if ((status = cui_bridge_set_gap(app, actions, 8)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_node_create(app, actions, CUI_BRIDGE_BUTTON, "open", &open)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, open, "Open")) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_design_size(app, open, CUI_BRIDGE_SIZE_XS)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_node_create(app, actions, CUI_BRIDGE_SELECT,
                                         "incident status", &choice)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, choice, "Incident status")) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_design_size(app, choice, CUI_BRIDGE_SIZE_XS)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_node_create(app, choice, CUI_BRIDGE_ITEM, "incident ready",
                                         &ready)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, ready, "Ready")) != CUI_BRIDGE_OK ||
        (status = cui_bridge_node_create(app, choice, CUI_BRIDGE_ITEM, "incident approved",
                                         &approved)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, approved, "Approved")) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_selected(app, choice, ready)) != CUI_BRIDGE_OK)
        cui_bridge_node_remove(app, actions);
    return status;
}
```

The Row shares the 64-slot budget and one-slot-per-address rule with passive
and dedicated content. Add as many leaf Item options as the Select's normal
capacity permits. Its trigger takes its ordinary intrinsic size. The popup
can paint and accept input beyond the table viewport. Use the dedicated Select
factory for a trigger sized to the padded cell. The matrix label stays
available to assistive technology and displays when the Row is empty.

The children retain their handles and values through sorting, column
reordering and temporary omission. The Row is suspended while its address is
hidden or the table is loading. Completed layout removes fully clipped
children from focus and accessibility order. A Select closes when its
trigger is suspended and keeps its choice. Pane movement that clips the
trigger also suppresses stale option input. Other layout changes keep the
usual last-frame input geometry. A child action leaves table selection alone.

After each step, poll ordinary child notifications. Opt in to
`CUI_BRIDGE_VALUE_DATA_TABLE_CELL_BUTTON_V1` to receive the copied row key,
one-based source column and input evidence with the Open activation. Use
`CUI_BRIDGE_VALUE_SELECTION_V1` for the applied Select choice. To resolve
other child events, use `cui_bridge_data_table_cell_control_address_v1` on the live
event handle to get the table, row key and zero-based source column. Drain
events before removing their source if you need to handle them.

Run the included [C inbox](../bindings/bridge/examples/data_table_interactions.c)
with the cell layout enabled. It runs Open, Watch and the workflow Select in
one cell, plus a [team assignment Combobox](CHOICE.md#search-for-a-choice-in-a-keyed-datatable-cell)
and a [split command button](#put-a-command-menu-in-a-keyed-datatable-cell) in
other rows. The automated test exercises those actions, sort and row headings.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_data_table_interactions_example
python scripts/test_local.py --build-dir build -- -R '^bridge_data_table_live_cell_example$'
```

With the SDL backend enabled, run
`./build/bridge_data_table_interactions_example --cell-layout --native /path/to/font.ttf`
to try it in a window.

### Schedule a date in a keyed DataTable cell

Bind keyed rows and create a live cell Row. Mount a DatePicker or
DateTimePicker with the ordinary retained node builder. For example, put an
editable review date in source column 1 of an incident inbox.

```c
#include <cui/cui_bridge.h>

cui_bridge_status add_review_date(cui_bridge_app *app, cui_bridge_node inbox,
                                  uint32_t incident_key) {
    cui_bridge_node cell, picker;
    cui_bridge_status status = cui_bridge_data_table_cell_live_content_create_v1(
        app, inbox, incident_key, 1, "Review controls", &cell);
    if (status != CUI_BRIDGE_OK)
        return status;
    if ((status = cui_bridge_node_create(app, cell, CUI_BRIDGE_DATE_PICKER,
                                         "Review date", &picker)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, picker, "Review date")) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_visual_size(app, picker, 138, 0)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_design_size(app, picker, CUI_BRIDGE_SIZE_XS)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_date_picker_set_popup_events_v1(app, picker, 1)) != CUI_BRIDGE_OK)
        (void)cui_bridge_node_remove(app, cell);
    return status;
}
```

Choose a trigger width and size that fit the cell. Give any optional text
entry or Clear control room inside the cell. The nonmodal calendar can open
beyond the table and keeps the trigger and Clear reachable. Escape returns
focus to the opener. An outside press can activate its own target. Moving the
cell through sorting or scrolling, clipping the trigger, disabling it, or
loading the table retires the popup without changing the saved value.
A containing Dialog also retires the calendar on close and returns focus to
the Dialog opener. Wait for the picker's first visible layout before opening
it programmatically.

After each step, use the same poll as other retained controls. Request
`CUI_BRIDGE_VALUE_DATE_V1`, `CUI_BRIDGE_VALUE_DATE_RANGE_V1`, or
`CUI_BRIDGE_VALUE_DATE_TIME_V1` for the model you mounted. Request
`CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1` for user-driven popup changes.
Resolve the stable row key from the picker handle with
`cui_bridge_data_table_cell_control_address_v1`. The table's own selection
stays independent. This composition is available in retained C.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_date_time_appointment_example
./build/bridge_date_time_appointment_example --datatable
```

Pass a font after `--datatable` to open the [team appointments example](../bindings/bridge/examples/date_time_appointment.c)
with an SDL-enabled bridge.

### Edit a color in a keyed DataTable cell

After binding keyed rows, add a ColorPicker to a live body cell. The picker
starts with a compact XS trigger and theme swatches. This example replaces
the palette for source column 1 of a workspace table and opts into
confirmation notices.

```c
#include <cui/cui_bridge.h>

cui_bridge_status add_workspace_accent(cui_bridge_app *app, cui_bridge_node table,
                                        uint32_t workspace_key) {
    cui_bridge_node cell, picker;
    cui_bridge_status status = cui_bridge_data_table_cell_live_content_create_v1(
        app, table, workspace_key, 1, "Accent controls", &cell);
    if (status != CUI_BRIDGE_OK)
        return status;
    const cui_bridge_color_picker_popup_config_v1 palette = {
        .struct_size = sizeof palette,
        .flags = CUI_BRIDGE_COLOR_PICKER_POPUP_CAPTURE_V1,
        .palette_count = 2,
        .palette_rgba = {UINT32_C(0x228866ff), UINT32_C(0x9e63f680)}};
    if ((status = cui_bridge_node_create(app, cell, CUI_BRIDGE_COLOR_PICKER,
                                         "Workspace accent", &picker)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_color_rgba(app, picker, palette.palette_rgba[0])) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_color_picker_set_popup_v1(app, picker, &palette)) != CUI_BRIDGE_OK)
        (void)cui_bridge_node_remove(app, cell);
    return status;
}
```

The palette can extend beyond the table. An outside press can activate
its own control. Escape returns focus to the picker. Moving, fully clipping
or disabling a cell, loading the table, or closing its containing Dialog
retires the palette. Reopening starts from the applied color. Passing
`NULL` to the palette setter restores the theme swatches for a live cell.
Replacing or resetting an open cell's palette retires the old session silently.

After stepping the app, poll `CUI_BRIDGE_VALUE_COLOR_RGBA_V1` for applied color
and `CUI_BRIDGE_VALUE_COLOR_PICKER_POPUP_V1` for captured lifecycle and
confirmation. Resolve the stable row with
`cui_bridge_data_table_cell_control_address_v1` while the picker handle is live.
The table's selection stays independent. See the [retained popup events](COLOR_PICKER_POPUP.md#add-a-palette-popup-in-retained-c).

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_color_picker_preferences_example
./build/bridge_color_picker_preferences_example --datatable
```

Pass a font after `--datatable` to open the [workspace accents example](../bindings/bridge/examples/color_picker_preferences.c)
with an SDL-enabled bridge.

### Put a command menu in a keyed DataTable cell

Use an existing live cell Row. A Menu dispatches a leaf command.
A DropdownButton also offers an independent primary action.

```c
#include <cui/cui_bridge.h>

cui_bridge_status add_release_actions(cui_bridge_app *app, cui_bridge_node cell) {
    cui_bridge_node preview = {0}, flag;
    cui_bridge_status status = cui_bridge_node_create(
        app, cell, CUI_BRIDGE_DROPDOWN_BUTTON, "preview", &preview);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_text(app, preview, "Preview");
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_detail_text(app, preview, "Release notes actions");
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_design_size(app, preview, CUI_BRIDGE_SIZE_XS);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_visual_size(app, preview, 126, 0);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_node_create(app, preview, CUI_BRIDGE_ITEM, "flag", &flag);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_text(app, flag, "Flag for review");
    if (status != CUI_BRIDGE_OK && preview.slot)
        (void)cui_bridge_node_remove(app, preview);
    return status;
}
```

Include `CUI_BRIDGE_VALUE_MENU_COMMAND_V1` in the poll mask. The command
arrives as ACTIVATE with a copied Item handle and available input evidence.
The primary half queues its own ACTIVATE with no payload. Resolve the table,
row key and zero-based source column from either live handle with
`cui_bridge_data_table_cell_control_address_v1`. Drain the queue before
removing the cell if you need its pending events. The example's handler
flags Release notes by row key and leaves the table selection alone.

The popup matches the trigger's width, including both halves of a split
button, and can extend beyond the table viewport. Sorting, column reordering
or scrolling that moves a visible cell closes its command popup and drops
input for the old hit position. The follow-up layout re-enables its hit
targets. Loading and full clipping also retire the popup. Handles remain
with the keyed cell while it is offscreen.

### Keep a summary visible below retained DataTable rows

Use the [C summary region](TABLE.md#add-a-fixed-datatable-summary) for a
read-only count or total below the scrollbars. It does not participate in
selection or paging. Creating the region also projects grouped and leaf
headings under explicit semantic rows. Use model keys and indices when
handling the usual copied interaction records.

### Load another DataTable page

Bind the initial rows, or an empty matrix with column headers, then call
`cui_bridge_data_table_configure_load_more_v1(app, table, 1, threshold)`.
Use a threshold of 0 through 32 remaining rows. With 0, the table raises
an edge when the visible window reaches the end. Paging defaults to off.

After a successful step, use `cui_bridge_data_table_claim_page_v1` on a
keyed table. Pass the output record and its exact size. On `CUI_BRIDGE_OK`,
copy the request ID and send the fetch to your transport. `CUI_BRIDGE_EMPTY`
means there is no demand to claim. A claim pauses further demand while
keeping existing rows interactive. Drain ordinary events separately.

Bring the completed page back to the UI thread. Pass only its new row-major
cells and keys to `cui_bridge_data_table_append_page_v1`. Column count must
match the bound matrix. CUI copies the response before returning, preserves
existing headers, selection and viewport, and consumes the claim on success.
A rejected payload or allocation failure keeps the old data and the claim,
so the same request can be corrected or cancelled. A final response allows
zero rows. Every non-final response adds at least one row.

```c
#include <cui/cui_bridge.h>

/* Invoke on the UI thread with the worker's response and copied request ID. */
cui_bridge_status apply_inbox_page(cui_bridge_app *app, cui_bridge_node table,
                                  uint64_t id, const char *const *subjects,
                                  const uint32_t *keys, uint32_t count,
                                  uint32_t more) {
    return cui_bridge_data_table_append_page_v1(
        app, table, id, 1, subjects, keys, count, more);
}
```

Use `cui_bridge_data_table_cancel_page_v1(app, table, id, 1)` to retry or pass
zero to turn paging off. Cancellation retires the CUI claim immediately.
The app owns transport cancellation. Changing the paging policy, replacing
the matrix successfully or removing the table also retires the claim. Handle
`CUI_BRIDGE_STALE_HANDLE` as an obsolete response. For a new query or remote
sort, replace the keyed snapshot before accepting pages for the new query.
The app owns service cursors and asynchronous delivery. The bounded C model
rebuilds its owned matrix on append and uses the existing capacity budget.

#### Consume paging demand through the legacy observation

Use one demand consumer per table. The retained C transaction and legacy poll
consume the same edge. The language builders expose the legacy observation
path. After a successful step, call `cui_bridge_data_table_poll_load_more_v1`
with a `cui_bridge_data_table_load_more_v1` output and its exact size.
`CUI_BRIDGE_OK` yields one copied record. `CUI_BRIDGE_EMPTY` means there
is no request to claim. Neither polling nor replacing rows dispatches an
event. Drain the regular event queue separately. The frame number,
row count, visible index range, last row key, and active row capacity describe
the table when it raised the edge.

Keep one in-flight request per data source. Use your own generation and
service cursor to identify its response. Set paging off during a background fetch
to suppress subsequent edges while keeping the existing rows interactive.
On an accepted completion, use keyed replacement to retain the visible row
and selection. Turn paging on again for another page, or leave it off when
the source is exhausted. To retry, cancel the old application request and
enable paging again. This cancellation invalidates the logical response.
How to stop network I/O belongs to the transport.

A successful replacement clears any unclaimed edge and keeps the policy.
Changing the policy or disabling the table also clears the edge. Removing
the table retires its handle. A failed step discards edges first raised in
that step. Demand stops at the active capacity. The application owns page
delivery.
[Python paging example](BINDING_BUILDERS.md#page-a-python-datatable) ·
[JavaScript and TypeScript paging examples](BINDING_BUILDERS.md#page-a-javascript-or-typescript-datatable) ·
[Go paging example](GO_BUILDERS.md#page-a-go-datatable) ·
[Rust paging example](RUST_BUILDERS.md#page-a-rust-datatable)

The [offline C inbox](../bindings/bridge/examples/data_table_paging.c) uses
the page transaction API. It scrolls to the end, selects a row during a
pending request, retries and applies the fresh response at the same viewport
position. Run it from the repository root.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_NATIVE=OFF -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_data_table_paging_example
python scripts/test_local.py --build-dir build -- -R '^bridge_data_table_paging_example$'
```

The visual families above expose their documented default variants. Avatar is
an initials avatar with no image source. Marker is a single text child; Shimmer
is a single line. The bridge has no arbitrary C content callback entrypoint.
Scrollable currently uses a vertical viewport and caller-supplied extents.
All strings are copied and all event payloads are snapshots; none of these
limited variants implies full source component parity.

Use `cui_bridge_set_text_defaults_v2` with a Row or Column to share typography
across descendants. An SDL app can load its headline, body or monospace faces
through `cui_bridge_register_font_face_v1`.
[Retained typography example](TYPOGRAPHY.md#select-faces-and-formatting-in-retained-c)

SDL applications can call `cui_bridge_set_font_fallbacks` with up to 32 explicit
UTF-8 font paths. The native font loader opens an owned replacement chain
transactionally; an invalid path leaves the old chain intact. A render failure
after backend creation returns `CUI_BRIDGE_CORE_ERROR` rather than reporting
the backend unavailable. The optional native regression test uses
`CUI_TEST_FONT_PATH` for a primary font without ✓ and
`CUI_TEST_FALLBACK_FONT_PATH` for a font with ✓; run it under isolated Xvfb.

## Bounded typed root shadows

See [typed root shadow authoring](BRIDGE_SHADOWS.md) for the six-kind implementation, owned values, canonical CSS/preset factories and explicit clear/reset behavior. Focused portable runtime tests cover this subset; integration remains pending. This does not expose compound parts or portals.

For bounded semantic ROOT/MAIN/indicator/track/thumb authoring, read
[typed part shadows](BRIDGE_PART_SHADOWS.md). Slider has no thumb; owner topology,
whole-group naming and separate reset are explicit parts of that contract.
