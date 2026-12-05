# Changelog

## Unreleased

## 0.1.0-alpha.27

- Retained Resizable, Dock and responsive groups fit their panes to the current
  workspace during a resize or edit. Dividers and accessibility bounds follow
  the visible layout while preserving the application's split ratios.
- Retained Scrollable, VirtualList, TextView, DataTable, Tree, MessageScroller,
  Sidebar and Settings update their viewports as neighboring content grows.
  The responsive C guide shows how to combine a scrolling pane with controls
  that change height.
- Retained Command text wraps at its resolved width. Marker and Shimmer account
  for their reserved space before adjacent documents wrap.
- Native starter builds without the full documentation tree reuse the
  source-manifest check.

## 0.1.0-alpha.26

- Retained workspaces reserve current header, form, action and control heights
  before sizing neighboring scrolling panes. This keeps scrolling surfaces
  usable as text wraps or controls change size during a resize. The responsive
  C example demonstrates the same layout rules.
- Label adds single-line ellipsis and bounded multiline previews. Native C can
  select font collection faces and named instances. The Linux text adapter can
  resolve installed families through Fontconfig, and the Theme gallery and
  native typography example demonstrate variable font width.
- Opt-in Scrollable panes accept keyboard scrolling. TextView applies keyboard
  and wheel input in order and keeps scroll positions valid through resize.
  Retained editors accept touch panning, and Linux AT-SPI exposes mounted label
  relationships and can reveal mounted conversation messages.
- The developer homepage is visible while the WASM gallery loads. The website
  publishes content-addressed gallery assets and verifies the served runtime,
  developer docs, and starter download against the deployed revision.

## 0.1.0-alpha.25

- Retained DataTable, TextView, Tree and MessageScroller can fill the space
  available between fixed workspace rows, or the inner height of a side-by-side
  layout. DataTable keeps its headings and summary in view as the body resizes.
- TextView can keep the current line visible when a resize changes wrapping.
  Retained height-fill reading panes and the scrollable gallery demo use this
  behavior. Immediate C can opt in with a caller-owned scroll anchor.
- MessageScroller keeps measured row heights during width changes, which keeps
  the conversation near the same message as the visible rows reflow. The
  retained conversation example shows a growing history below a fixed toolbar.

## 0.1.0-alpha.24

- Retained Scrollable and VirtualList fill the height between fixed toolbar
  and status rows. Their scroll positions survive when the workspace shrinks
  to zero height and grows again.
- Responsive workspaces can derive a pane minimum from its current content.
  GroupBox, Accordion and Collapsible pass current pane widths to their
  children. Multiple TextViews can reflow together as paragraphs wrap.
- Scoped typography reaches nested menu rows. Shortcut hints and spinners
  reserve their current widths beside growing panes. The web typography
  guide includes live line-height and wrapping controls.
- Retained C adds typed Questionnaire notices, multiline notes in keyed
  DataTable cells, and inline filter and limit fields in Dock toolbars.
  Picker triggers and their floating panels support independent styling.
- The docs show the Harbor Workspace with a scrollable page beside its
  account rail. The website uses the same public version as the C header
  and matching language packages.

## 0.1.0-alpha.23

- Responsive retained layouts reserve the current sizes of controls, navigation,
  split panes and data views before multiline content wraps. The native starter
  reveals the focused page control in the same frame when its layout changes.
- TextView adds independent monospace selection, improved positioning around
  inline code and images, and direction-aware selection. More built-in labels,
  calendar headings and window chrome use scoped typography.
- The Clipboard control provides copy feedback and typed results in immediate
  and retained C. Keyboard and assistive clipboard operations reach the focused
  editor on supported browser and Linux hosts.
- Linux and browser accessibility expose more focused text, modal scopes,
  popup and disclosure state, and mounted controls. Supported range controls
  accept typed assistive requests while preserving application value ownership.
- The gallery starts routing after WebAssembly initializes. Pages checks the
  exact served WebAssembly binary alongside the docs and native starter.

- A definite retained Row reserves an auto-width NumberInput's current size
  before laying out growing siblings. A neighboring document reflows as
  the window or the field's named size changes.
- Copied Base paint on a standalone retained Radio participates in the same
  Row sizing, including changes to label typography and indicator dimensions.
- Retained Rows reserve ordinary Slider widths and fixed SliderModel geometry
  before growing siblings wrap, including when the controls are nested.
- Horizontal parent-fill SliderModel shares width with growing siblings in
  definite retained Rows. Zero-width allocation follows the ordinary gesture
  omission and receipt expiry rules.
- Fixed Chart, Table, DataTable, Tree, Form and DescriptionList widths now
  contribute to same-frame Row layout, including Table grid overflow and
  transitions from placeholder text to loaded data.
- Calendar and DatePicker calendar panels honor scoped typography. Long labels
  fit their cells and headings. The gallery shows the options and C usage.
- Retained Calendar and fixed date triggers reserve room before growing Row
  siblings wrap during resize. DatePicker with numeric entry uses the same
  layout path.

## 0.1.0-alpha.22

- Retained responsive workspaces reflow their reading, editing, data and action
  panes during resize. Growing documents wrap at the current width after
  measuring supported siblings with their scoped typography.
- Shared typography covers more C controls, reading panes and data views.
  TextView can switch its existing source between Markdown, HTML and plain
  text. DropdownButton applies the surrounding style to its action label.
- The developer website adds a redesigned home, searchable documentation,
  copyable C examples, and a live Northstar workspace. The interactive
  WebAssembly gallery retains all 78 component families.

- Retained C Table cells accept DatePicker, DateTimePicker and palette
  ColorPicker. Scrolling or resizing the cell retires a popup and keeps the
  committed value. Run the appointment example with `--table`.

- Retained C Table cells accept Select, Combobox, Menu and DropdownButton.
  The review queue example exercises the split button's primary Click and
  typed Item command. Scrolling or resizing a cell retires its open choice.

- Pressing a nested Popover control drawn beyond its parent's panel no longer
  closes the parent or queues a false dismissal request in C. Escape still
  closes the child first and returns focus to its trigger.

- Expanded retained Sidebar headers and footers accept DropdownButton.
  The Harbor Workspace separates its Account shortcut from menu commands
  while preserving the compact rail's one-button Menu.

- Sparse DataTables in C can seek to unloaded rows with the keyboard.
  Focus transfers to the keyed row when it arrives, preserving selection.
  The WASM gallery's **Indexed inbox** demonstrates delayed loading,
  keyboard focus and far jumps in a 100,000-row result.

- Retained C DataTable can request and copy bounded row windows for a known
  logical count of up to 100,000. The offline inbox demonstrates far jumps,
  delayed delivery, stale response rejection and retry.

- Base and Styled C DataTable can bind a bounded borrowed row window at any
  position in a known result set. Scrolling and semantic indices use the full
  count. Unloaded positions keep their height and expose no selectable cells.

- Retained C DataTable cells can mount a compact palette ColorPicker. Its
  preview and confirmation use the ordinary typed records. Row movement,
  clipping and palette replacement retire the session. Run the Appearance
  example with `--datatable`.

- Retained C DataTable cells can mount DatePicker and DateTimePicker. The
  nonmodal calendar preserves outside focus and retires when its cell moves
  or is hidden. The appointment example adds a `--datatable` mode.

- Command can style the frame, Search bar and action rows in immediate and
  retained C. Each part accepts a solid fill, physical border widths and
  individual corners. Draw V2 adds Search brushes for normal, focused and
  disabled states. Retained action Items can override shared row styles.

- Command exposes its current submitted highlight as the selected result in
  the WASM accessibility mirror and the optional Linux AccessKit adapter.
  Both hosts report the active option while CUI keyboard focus stays in the
  palette. The searchable WASM demo applies the relation to its focused input.

- Command supports independently styled frame and result fills in immediate
  and retained C. Retained Command and its action Items accept shared shadow
  targets. The WASM gallery previews the gradient frame and selection.

- Command reads its containing box's text size and foreground in immediate and
  retained C. Search, caret and result geometry resize together. The WASM
  gallery includes a Large text preview.

- Immediate C Command can guard confirmation with a caller-owned session or
  generation. A hosted action can retire the owner before confirmation.
  The WASM Dialog palette shows how to apply the close after submission.

- Immediate C can submit fixed and flexible responsive panes with their final
  widths in the same frame. The Command gallery uses the helper to measure
  custom results beside a details pane or above it on narrow screens.

- Retained C Command can highlight and reveal an app-suggested result and
  request focus on a newly opened palette. Existing query and activation
  events keep their order and input evidence.

- Retained C Command can insert or remove passive separators between direct
  actions and groups. Filtering omits redundant lines and preserves action
  positions.

- Retained C Command can show quick actions without a search field, keep the
  field with app-supplied results, or remove the frame. It reuses the existing
  query, activation and cancellation queue.

- Retained C Notifications can mount an inline or palette ColorPicker in
  Body or Actions. Outside clicks keep their input and focus, and the card's
  Close stays available while the palette is open.

- Retained Notifications can mount a DateTimePicker in Body or Actions. Clear
  stays reachable, and card exit discards pending time digits while keeping the
  last applied value. Segmented time editing accepts bridge text input.

- Retained Notifications can mount a DatePicker in Body or Actions. The
  localized trigger fits the slot. The nonmodal Calendar keeps the Close
  target available and preserves outside focus.

- Styled Root can replace a mounted Sheet, complete the outgoing close and
  preserve focus return to the original opener.

- A scrolling Sheet brings newly focused body controls into view using
  the measured layout. The heading and footer stay fixed, and a user
  can scroll manually while the control keeps focus.

- Immediate and retained C Sheets and Styled Root can trap keyboard focus
  while allowing workspace pointer actions. Escape and animated close keep
  the usual completion result and return focus to an eligible opener. The
  WASM gallery demonstrates all three Sheet input modes.

- Closing a retained surface retires nested Dialog, AlertDialog and Sheet
  panels, including at the start of an animated Sheet exit. Reopening retains
  child values and waits for a new child open request.

- Retained C Plot can group or stack keyed Bar series. The arranged bodies
  support hover and picking while preserving source values and keys.

- Retained C Plot combines keyed dots, bars, lines and areas on one viewport.
  Series visibility supports an ordinary Checkbox legend. Pointer, keyboard
  and accessibility activation report copied series and point keys, and
  the inspection cursor follows surviving points across refreshes.

- Retained C Plot can connect its samples with a Linear, Natural or Step
  After line and optionally fill to a numeric baseline. Natural Area uses
  even-odd fill across folds. Pan and zoom update the path, and hover and
  activation use original source points.

- Retained C Plot can draw vertical or horizontal bars on its existing
  viewport and point list. Band widths follow resize and zoom. Picking and
  hovering use the bar body and still report the original source coordinates.

- Line, Area and Radar charts can compose checkbox legends in immediate and
  retained C. Hiding a series updates the scale and tooltip rows while
  retaining original datum identity. The WASM Chart gallery demonstrates it.

- Retained C Plot can build custom pointer tooltip titles and rows with the
  same copying builder as Chart. The callback receives the source point,
  projected position and mouse or pen type. Tooltips stay within the plot.

- Closing a retained Dialog, AlertDialog, Sheet or Popover dismisses its
  nested Select, Combobox, Menu, DropdownButton, DatePicker, DateTimePicker
  and palette ColorPicker popups. Animated Sheets dismiss them when exit
  begins. Child values and the parent's focus restoration are preserved.

- Composed Dialog and AlertDialog support tinted or clear backdrops in immediate
  and retained C. Both gallery examples expose the setting and copyable C usage.

- Composed Dialog and AlertDialog reveal controls when keyboard focus moves
  to them in a scrolling Body. The Footer stays fixed, and ordinary wheel
  scrolling still works while a child keeps focus.

- Retained C DataTable body cells accept Menu and DropdownButton. Menu
  commands keep the cell's stable row key and the split primary stays
  independent. Moving a row or column closes its popup and discards stale input.

- Retained C Notification slots accept a DropdownButton with a fitted
  primary action and menu trigger. Both keep their usual events, and the
  card's Close control stays independent.

- Retained C Notification cards can add a Menu to Body or Actions. The
  fitted popup keeps Close independent and reports standard typed commands.

- A Command palette in a composed Dialog stays valid when resizing leaves
  zero width for its result rows. Widening the palette restores its rows
  without emitting selection or confirmation callbacks.

- A Sidebar can sit inside a composed Dialog and keep its own scroll
  viewport and pinned controls. Immediate C supports pixel, percentage
  and grow widths, and can fill the height of a fixed-height Row. Retained C
  supports pixel extents.

- Expanded retained C Sidebar slots accept Input, Select and searchable
  Combobox. The Harbor example switches workspaces from the pinned header
  and keeps its account menu in the footer.

- SDL_Renderer and retained C apps can defer a window close or quit request
  until their own confirmation completes. The Dock workspace keeps its
  window open until the user discards changes. Existing apps close directly.

- Retained C Dock toolbars accept DatePicker and DateTimePicker. Their
  nonmodal popup keeps ordinary typed changes and silently retires when its
  anchor moves or is withdrawn. The Reports workspace edits a review date.
- Retained C Dock toolbars accept Menu and DropdownButton with typed Item
  commands and an independent split-button primary action. The Reports
  workspace uses Refresh and Reset in the same control. Toolbars retire
  popups and stale input when panels change.

- Retained C Dock toolbars accept Input, Select and Combobox. The workspace
  example renames a tab on Enter and filters Activity. Moving or hiding a
  toolbar retires its popup and preserves committed values.

- Retained C Dock Items can place Maximize in the toolbar, in Panel actions,
  in both or in neither. The actions menu can offer Close in place of the
  tab button. It queues a typed request for the app's existing confirmation.

- Retained C Dock can fill either axis with `cui_bridge_set_visual_size`.
  The workspace example fits its Dock alongside the Sidebar from the first
  frame. Headless tests cover expanded and compact layouts and split resizing.

- Retained C Dock panels can mount a live toolbar above their body. The
  workspace example refreshes a report summary through the ordinary Button
  notification. The toolbar follows its panel through tab moves and splits.

- Retained typed C Slider can copy a named or app-defined palette for the
  bar, thumb and ring. Draw V2 backgrounds preserve a gradient thumb while
  ordinary frames use its first stop. Palette edits keep pending requests valid.

- Retained C Plot can copy app-provided tick positions and labels on either
  axis. Labels and grid lines follow the data scale through zoom and pan.
  The request activity example labels its minute offsets with clock times.

- Retained C Plot can show a coordinate badge for the nearest point under
  the mouse or pen. Hover follows the current plot geometry through resize,
  pan and zoom and leaves selection unchanged.

- Retained C Plot can opt into one Tab stop, an arrow-key cursor and a point
  readout. Enter, Space and targeted Core accessibility activation send
  copied coordinates through the same typed queue as pointer picking.

- Retained C Plot can draw numeric axes and a grid with configurable sides,
  gutters, tick density and colors. Points, picking and navigation share
  the inset data rectangle.

- Retained C Plot can queue typed pointer point activations with copied
  coordinates from the last presentation. The request activity example
  shows details without changing the Plot's navigation state.

- Retained C Plot can project copied dots through a numeric viewport, with
  Shift-drag, Ctrl-wheel and touch pinch on SDL_Renderer. The request activity
  example adds ordinary pan, zoom and reset Buttons.

- SDL_Renderer forwards ordered pointer modifiers to the C Plot reducer.
  Shift-drag pans and Ctrl-wheel zooms around the pointer in native windows.

- Retained C Chart accepts a typed pointer tooltip builder and copied
  appearance. The C dashboard shows sales and the difference from target.

- Retained C Chart can opt into keyboard datum browsing. The focused chart
  shows the current datum. Enter, Space and targeted accessibility activation
  share the existing typed queue with mouse, pen and touch.

- Retained Notification Body and Actions slots accept Select and Combobox.
  Their lists fit the trigger and let the card Close and surrounding controls
  receive input. The C Reports example assigns a reviewer from the card.

- Retained C Chart can emit copied typed datum activations for mouse, pen
  and touch. The dashboard shows a summary for the chosen day or flow stage.

- Retained C Chart can copy models for all seven chart variants, including
  additional series for Line, Area and Radar, Candlestick prices, and Sankey
  links. The C dashboard example combines sales trends with a delivery flow.

- Retained Sidebar headers and footers can contain Menus. The C workspace
  example pins account settings and demo sign-in actions in both rail modes.

- Growing Command palettes stop requesting redraws when sibling panes collapse
  them. Custom row measurements receive zero available width when squeezed
  beyond the list insets, and reflow when the space returns.

- Retained C Command Items can copy an app action ID and shortcut hint.
  The optional wide notification includes the action ID captured at
  confirmation while preserving the existing Item event for older polls.

- Immediate C Command can share stable action IDs with an app keymap. Default
  rows show the first palette-scoped shortcut or its global fallback. A typed
  dispatcher can copy work for the app to run after the frame.

- Bounded Tabs in Styled C, retained C and the WASM gallery scroll when a
  dragged tab is held near an edge. The insertion marker tracks the drop
  destination, and the move preserves the selected panel.

- Retained C Settings descriptions can mount a Combobox with independent
  query and selection events. The preferences example searches and loads
  named samples into the editor.

- Retained C Settings descriptions can mount a single-line Input and Select
  with their ordinary events. The preferences example submits editable
  preview text and resizes the sample field from a popup choice.

- MessageScroller's jump-to-latest Button supports a custom label and icon,
  focus and state paint, and Draw V2 fills in immediate and retained C. Its
  scroll events and behavior stay the same. The gallery shows a touchable
  Latest button when the reader scrolls into history.

- Retained C MessageScroller can insert a page, replace a range or trim
  history in one operation. Surviving rows keep their identity and the
  viewport anchor remains stable. The conversation example loads a page of
  earlier messages.

- Immediate and retained C MessageScroller can move an existing row without
  recreating it. Row IDs and child handles survive, and the viewport keeps its
  anchor or follows the live end. The retained conversation publishes an
  approved draft by moving it to the end.

- Retained C Settings descriptions can mount Buttons, Checkboxes, Switches and
  Toggles with ordinary child events. The preferences example uses a Button to
  show a word-wrap preview.

- A focused TextView inside a surface clears its selection on Escape. After
  that frame, another Escape reaches the surface. Escape also reaches the
  surface when focus is on an embedded link or action.

- Horizontal ButtonGroups can wrap into joined rows in immediate C, retained C
  and the WASM gallery. A retained group can style its own background, border,
  padding, corners and shadows independently of its Buttons.

- A retained C DataTable cell can combine a searchable Combobox with sibling
  controls. The query field has optional visual dimensions. The inbox
  demonstrates assigning a team from suggestions and saving the selected Item.

- Retained choice shadow targets now follow controls into dialogs, scrolling
  regions, tab panels and other composed C layouts. Settings Select supports
  separate trigger and popup shadows through the same field handle.

- Retained C Plot can use Band and Point axes for indexed dot coordinates.
  Copied labels, grids and hover share the same projection through pan and zoom.

- Chart can fit category and value captions independently using measured text.
  Immediate C and the retained bridge expose opt-ins. The gallery demonstrates
  long category labels and dense value axes.

- Retained C Chart models accept copied category label density, grid guides
  and inside or outside value labels. Queued pointer picks keep using the
  previously painted axes.

- Closing a retained surface withdraws nested Popover, HoverCard and Tooltip
  panels without emitting child dismissal or change events. Animated Sheets
  withdraw them when exit begins.

- Retained C can shadow the control and popup independently for Select,
  Combobox, Menu and DropdownButton. The keyed Workflow Select in the
  inbox uses the same popup style API.

- Retained C DataTable can compose several live controls in one keyed body
  cell. The inbox puts Open, Watch and a workflow Select in one cell.
  Its popup can extend beyond the table and closes when the trigger is
  suspended. Child actions preserve table selection and stable row identity.

- Retained C DataTable can mount live controls in its pinned summary footer.
  The inbox example keeps Archive selected visible while the body scrolls.

- Immediate and retained C ColorPicker popups support arrow and Home/End
  navigation, scroll focused swatches into view and confirm with Enter or Space.

- Escape now closes an open nonmodal Select or flat Menu while its trigger
  remains focused inside a dialog. Hierarchical Menu and DropdownButton
  ignore repeated Escape, and their root respects its dismissal setting.

- An interactive HoverCard can opt into routed Escape in immediate and
  retained C. The WASM gallery shows dismissal before the parent dialog
  and focus return to the card trigger.

- DatePicker restores the month or year control when Escape returns to days.
  Consumed and repeated Escape leave the chooser open, and an ignored Escape
  preserves queued preset or date-time edits.

- Combobox suggestions now own Escape inside a modal while the query keeps
  focus. Single and multiple selection preserve the query and committed
  choices, and the gallery includes both modes inside a dialog.

- Immediate C Switch supports separate solid or gradient state fills for the
  track and thumb in Draw V2, including with typed synchronous change requests.
- Retained C can copy the same fills on standalone, Settings and keyed
  DataTable Switches.
- Immediate and retained C can set Draw V2 state fills on the Checkbox
  indicator. The WASM gallery shows gradients on checked and mixed values.
- Radio and RadioGroup support Draw V2 indicator fills in immediate and retained
  C. A retained group can share a palette with per-option overrides. The WASM
  gallery demonstrates grouped and controlled standalone Radio.
- Typed Slider supports Draw V2 state fills on the track, fill and both thumb
  surfaces in immediate and retained C. The WASM gallery demonstrates both axes.

- Immediate and retained C can style the track and fill of linear Progress
  independently in Draw V2. The gallery demonstrates gradient fills.
  Retained C can animate value updates or show an indeterminate loading bar.

- Toggle supports Draw V2 surface fills, including shared palettes for immediate
  C groups and copied fills for retained Toggles in keyed DataTable cells.
  Retained C exposes Ghost and Outline and a focus paint policy.

- Retained C DataTable can claim one near-end page request and copy appended
  rows by request ID. Cancellation and snapshot replacement retire stale
  responses while live rows keep their keyed selection and scroll position.

- DataTable can opt into semantic header rows and spans and a fixed summary
  footer in immediate and retained C. The WASM gallery shows the summary
  below the scrollable rows.

- A Popover inside a Dialog or Sheet gets Escape while focus remains on its
  trigger. Custom C layout scopes can pass Escape to an enclosing owner.
  The Popover gallery demonstrates closing the two surfaces separately.

## 0.1.0-alpha.21

- Immediate C Settings can mount a variable-height window of matching groups.
  Long pages support jumps before a group is measured, scroll anchoring during
  reflow, and reset across every matching setting.
- Retained C Settings can opt into the same group viewport and jump by group
  handle. The gallery adds a 48-workspace example with a scrollable sidebar.
- Immediate C Buttons and joined ButtonGroup segments can set per-state solid
  or two-stop gradient fills in Draw V2 frames. V1 frames keep the ordinary
  Button fill. The gallery can preview these gradients alongside shadows.
- Retained C apps can opt into Draw V2 on SDL_Renderer or compose Draw V2
  frames for a caller-owned software target.
- Retained C supports copied per-state gradient and solid fills on Buttons,
  joined ButtonGroup segments and named Dialog and Notification actions.

## 0.1.0-alpha.20

- Base, Styled and retained C Tree support explicit per-Item row heights.
  Mixed heights work with virtualization and keyed reveal. The WASM File
  details preview adds multiline rows, and the retained file picker carries
  their heights across moves.

- Tree supports typed pointer drop proposals, including opt-in touch, with
  edge scrolling and stable source capture. Retained C can move subtrees in
  batches and propose drops between Trees in the same group. The file picker
  also offers a keyboard-accessible Move selected to Archive action.

- Retained C Tree rows and Command results accept passive content with stable
  Item identity. Command also supports custom palette content, loading states
  and typed Escape cancellation. Retained Settings can compose passive field
  descriptions alongside the ordinary searchable text.

## 0.1.0-alpha.19

- Immediate and retained C Tree support lazy branches, filtering, keyed
  multi-selection and reveal by key. Context requests carry the row identity
  and available input evidence. The WASM workspace demonstrates these APIs.

- Retained C Message and MessageScroller support rich message rows and
  ordinary child actions. Viewport anchoring preserves the reading position
  when history changes, and typed notifications report scroll and follow state.

- Retained C HoverCard supports fitted interactive cards, tap toggling and
  configurable outside dismissal. Keyboard focus can leave the card and
  returns to its eligible trigger when the card closes with focus inside.

- Tree and choice typeahead use Unicode matching. SDL routes printable
  navigation input to the focused control, and the nested Menu scrollbar
  reaches the last row. Settings search matches localized item text and
  keywords. Settings panes resolve their available width during resize.

- Focused editable carets wake the gallery and opt-in SDL event loops at
  their blink deadlines. The multiline no-wrap Textarea also reuses line
  measurements across widths during live resize.

- Standalone Plot can share categorical scales and axes, label bar values
  and project stacked series. The gallery includes copyable weekly and
  stacked deployment charts with accessible data summaries.

- Immediate C Settings can compose a TextView description beside a standard
  field. The gallery demonstrates Markdown while plain descriptions still
  supply search text.

- Retained C Dock can show Close icons and queue typed close requests. The
  workspace example guards panel removal with a confirmation dialog.

- Retained C Dock saves and restores split ratios, tab order and selections
  across app instances. Restore matches the app's recreated Item keys.

- Retained C Dock can opt into opening, renaming and closing panels between
  steps. A runnable workspace example demonstrates live tabs in a split pane.

- Retained C DataTable can host a Select in a keyed body cell. The inbox
  example saves a checked workflow status through the ordinary selection
  queue and keeps table selection independent.

- Retained C Command can mix flat actions and named groups and fill its parent.
  The Reports workspace example filters grouped actions and reports which
  action was confirmed through the existing typed notifications.

- Tabs can request reordering with Alt+Shift+Arrow in Base, Styled and retained
  C. The workspace example and WASM gallery exercise the shortcut and preserve
  the focused tab and selected panel.

- Retained C Settings supports checked dropdowns with typed selection changes
  and reset to the original preference. The preferences example runs headlessly
  or in a native window.

- Retained C Sheet can keep an unsaved draft open while built-in dismissal
  queues typed requests. The drawer example demonstrates Apply, Discard,
  and a separate completed Close after exit motion.

- Retained C Input and InputGroup can opt into password masking. Change
  and Submit omit the value, and apps can deliberately copy the live value.
  The C password entry example shows setup and clearing after submission.

- Retained C Notification can report built-in Card and Close-control
  activation and distinguish explicit dismissal from auto-hide after exit.
  The Reports example reads the typed records from the existing queue.

- Retained C Dialog and AlertDialog can hold an editable draft open while
  built-in and named dismissals queue typed proposals. Apps can schedule
  an explicit close result between steps. The settings example shows
  how Escape, Save and Discard interact with an unsaved draft.

- Retained C ButtonGroup supports shared segment sizes, variants and copied
  paint phases. Individual Buttons can refine the shared paint. The C
  schedule example uses the existing copied selection Change.

- Retained C DataTable can place a single-line Input in a keyed body cell.
  It keeps the draft during keyed refresh and emits ordinary Change and
  opt-in per-Enter Submit. The C inbox saves workflow status from Submit.

- Retained C Popover can queue typed dismissal requests with input evidence.
  An owner can keep a draft open or apply the ordinary explicit Close after
  polling. The account panel demonstrates both outcomes.
- Retained C ColorPicker can open a palette, hex editor and optional live
  HSLA controls. Swatch and hex confirmation preserve exact RGBA bytes and
  can emit typed popup lifecycle and commit notifications.
- Retained C can set a cursor on Buttons, Checkbox, Switch, Toggle and Radio
  controls, including RadioGroup items and Buttons inside compound views.
  The matching WASM previews demonstrate cursor overrides.

- Retained C DataTable can mount a Checkbox, Switch or Toggle at a keyed
  body cell. Each control has its own focus, checked value and Boolean
  notification. The C inbox demonstrates a watch switch and an address
  query that follows the row key and source column through reordering.

- Retained C Sheets can slide in from any window edge, set a thickness and
  configure dismissal, resizing and reduced motion. Their queued Close event
  reports exit completion. A runnable C workspace drawer demonstrates the API.
- Immediate and retained C Sheets support panel and backdrop styling, with
  optional layers from the shared shadow API. The WASM gallery demonstrates
  tinted and clear backdrops.
- Retained C Sheets can keep actions in a fixed Footer Row while form fields
  scroll. The workspace drawer example and the WASM gallery show Apply actions.
- C Sheets can fit inside per-edge viewport insets for window chrome. Resize
  limits use the inset panel area, and the modal backdrop covers the viewport.
- Immediate and retained C Sheets can act as nonmodal inspectors. The
  workspace stays interactive while the panel is open and throughout exit.
- Immediate and retained C Sheets can replace the visual title with a fixed
  header that supports controls. The gallery and workspace drawer demonstrate
  Reset while preserving the accessible name and built-in Close.
- Styled C Root can mount a composed Sheet with fixed Header and Footer
  callbacks. Notifications stay outside its visible panel during resize and motion.

- Immediate C DatePicker can pair its Calendar trigger with localized numeric
  single-date or range entry. Enter commits both range endpoints together,
  preserves rejected drafts and reports a typed change. The WASM gallery
  includes copyable C examples for both modes.
- Immediate Base and Styled DatePicker can observe popup open and close
  independently of selection changes. The standard gallery preview shows
  dismissal reasons and provides copyable C. Preset/clear and DateTime use
  the same popup event type with their own typed value handlers. Retained C
  can opt into popup lifecycle events on the existing notification queue.
- Retained C DatePicker supports inclusive date ranges with empty, partial and
  complete selections. The queue copies both endpoints. The appointment example
  offers a range mode alongside single-date selection.
- Retained C Calendar and DatePicker support built-in locales. DatePicker
  displays actual range values and has copied trigger patterns, shared sizes,
  minimal paint and a focus-ring setting.
- Retained C Tabs can queue pointer reorder requests. Applying a move
  preserves existing tabs and the selected panel. The WASM gallery demonstrates
  pointer reorder in all three strip layouts with copyable immediate C usage.
- Retained C Calendar, DatePicker and DateTime accept inclusive bounds and
  copied blackout spans. The rule applies to selection, typed dates, presets
  and programmatic writes.
- Retained C DatePicker can copy single-date and range presets and opt into
  Clear and scoped Delete. Clearing keeps the mode, and date changes precede
  optional PRESET or CLEAR popup notifications.
- Retained C DatePicker can pair its trigger with a localized text field.
  Enter commits a date or both endpoints of a range through the same typed
  change queue as Calendar selection.
- Retained C can mount a DateTime picker with minute or second precision,
  presets, Clear and localized trigger formatting. The appointment example
  consumes civil date/time changes and popup lifecycle from the same queue.
- Responsive DatePicker single, range and preset popups keep the full Calendar
  and presets reachable in short windows. Retained C and the WASM gallery use
  the shared popup behavior and support keyboard focus reveal.
- Responsive Styled and retained C DateTime keep the calendar, time segments
  and presets reachable in short windows, with shared scrollbar styling and
  focus reveal. The WASM gallery uses the responsive route.

- Retained C Dialog and AlertDialog support copied panel and slot styling and
  conditional POPUP shadow layers. The workspace settings example builds and
  exercises an authored modal with Save and Cancel actions.

- Immediate C TextView observes link activation by pointer, keyboard and
  accessibility. Secondary release also has typed evidence. The gallery
  displays the activation source. Cancelled or withdrawn links drop pending
  secondary input.

- C Notification reports built-in card, action and Close activations with
  available input evidence. Base can report recognized system responses.
  Base, Styled and Root distinguish explicit dismissal and timeout on
  completed close.

- Immediate C Carousel can observe applied selection transitions with copied
  IDs and available input evidence. The gallery shows the input source.

- Immediate C Resizable reports copied changes and commits for each divider.
  The gallery demonstrates mouse, touch and keyboard observations in nested
  splits. The legacy completion callback keeps its timing.

- Immediate C ColorPicker can open a palette and edit its hex value in
  a scoped popup. The WASM gallery shows optional selection, preview,
  named sizes and copied commit results. The optional HSLA tab applies live
  channel edits with continuous color ramps and typed batch notifications.

- Immediate C DatePicker, date-only actions and DateTime support named trigger
  sizes, a minimal appearance, custom focus indicators and bounded localized
  date patterns. The WASM gallery demonstrates these options and provides
  matching C examples.
- Immediate C DatePicker reports typed applied changes from Calendar
  selection, presets and clear. The date-only variant includes the previous
  and final single or range shape. DateTime reports the final civil date and
  time after edits, presets and clear. The gallery shows when the callbacks
  run, including how DateTime handles same-day confirmation.

- Retained C DataTable supports Buttons at keyed body cells. Their focus and
  typed activation follow the cell through sorting, scrolling and virtualization.
  Immediate and retained C also support padding by source column. Fully clipped
  Buttons leave the interaction tree.
- Retained C Sidebar supports pinned regions, nested navigation and SVG icons
  in expanded and compact layouts. Branch expansion and targeted accessibility
  activation keep their own semantics and events.
- Retained C Tabs can bound either strip axis and show an overflow menu. List
  can bound visible rows. Supported retained viewports accept per-instance
  scrollbar styles, including hidden and auto-hide modes.
- Retained C applies the fourteen named design sizes to more choice controls,
  badges, form fields, Form, Settings, Toolbar, Tag, DescriptionList and linear
  Progress. The C examples demonstrate layouts and resizing.
- Static Table supports named row sizes, independent section and cell paint,
  text alignment, merged cells and fixed, flexible or proportional columns
  in C. Retained Table supports Header, Body and Footer groups, a caption,
  passive heading content and interactive controls in body cells. The C
  review queue and WASM gallery demonstrate grouped rows and a merged summary
  cell. The gallery exposes column spans to the browser accessibility tree.
- Retained Scrollable supports horizontal and two-axis viewports. Wide
  static Tables can preserve column minima inside a scrolling viewport.
- Retained C can style a Popover panel and apply drop or inset shadows.
  Immediate C supports model-owned open state and typed synchronous dismissal
  requests. The gallery demonstrates acceptance, veto and programmatic close.
- Immediate C HoverCard supports themed, bare and refined panels with scoped
  text color, fit-aware padding, shadows and eight viewport-clamped anchors.
  The panel updates its placement when the trigger moves. Interactive cards
  can opt into non-modal focus ownership with ordinary Tab order and focus
  return on close. The WASM gallery demonstrates it with a profile action.
- Immediate C Tooltip supports fitted text, a shortcut hint and passive custom
  content. Adjacent controls can share one managed Tooltip with scheduled
  reveal, immediate handoff, reduced-motion support and optional lifecycle
  callbacks. The gallery has copyable C examples for each option.
- The WebAssembly gallery keeps large NumberInput and grouped OtpInput controls
  reachable with horizontal touch scrolling on narrow screens.

## 0.1.0-alpha.18

- Retained C DataTable can group displayed columns and customize the passive
  content of row headings, group headings, empty and loading states. Existing
  selection, heading actions and accessibility labels stay with the table.

- Retained DataTable can mount passive content in keyed cells and column
  headings from C, Python, JavaScript, TypeScript, Go and Rust. The content
  follows sorting and display reordering while the matrix supplies accessible
  names.

- Retained C, Python, JavaScript, TypeScript, Go and Rust can show a DataTable busy
  status during an initial fetch or reload. It pauses interaction and paging,
  while keyed data refreshes still preserve applied selection.

- Retained C and the five language bindings can pin a leading DataTable column
  prefix. The C inbox offers a narrow pinned mode that exercises horizontal
  scrolling and keeps the first column visible. In the gallery's composed
  DataTable, group headings stay visible when the Name column is pinned.

- Retained C DataTable can display sticky numbered row headers. Row headers
  expose their stable keys and accessible labels, and can opt into separate
  activation and context records. Row mode supports selection through the band.
  Python, JavaScript, TypeScript, Go and Rust offer the same layout, typed polling
  and after-step handlers. Their inbox examples use the numbered band.

- Retained C DataTable supports bounded row, column and cell multi-selection.
  Keyed refreshes keep surviving selections. Opt-in events copy the previous
  and applied selection sets into the shared notification queue. The C inbox
  demonstrates selecting and archiving several messages. Python, JavaScript,
  TypeScript, Go and Rust expose the same set management, copied snapshots and
  after-step callbacks. Their runnable inboxes also support archiving a selection.

- Retained C DataTable supports per-column resize and reorder policies.
  Keyed row refreshes preserve column widths and order when the source
  columns stay the same. An independent opt-in queue payload reports each
  applied width or display position with its input evidence.
  Python, JavaScript, TypeScript, Go and Rust expose the layout and exact
  changes through retained builders and the shared notification queue.

- Retained C DataTable can opt into ordered selection, sort, cell activation
  and context requests. The records carry available pointer, keyboard or
  accessibility evidence. Python, JavaScript, TypeScript, Go and Rust expose
  the same records through typed polling and an after-step handler. Existing
  aggregate polls continue to work.

- DataTable accessibility actions target the requested column header, row
  header or cell. Focus reveals the target without changing sort or selection.
  The gallery and the optional Linux SDL provider route actions by ID. The
  Linux provider exposes the sorted heading's direction and sends polite
  AT-SPI announcements when sorting changes.

- Tree accepts targeted accessibility focus and activation. The gallery
  mirror routes row and branch actions by ID. The optional Linux SDL provider
  forwards row Click to the retained typed selection and invocation queue.

- The opt-in Linux SDL shared provider exposes retained windows to AT-SPI.
  Private X11 tests cover typed Checkbox changes, controlled Slider Value
  requests and acceptance, hide/show, and waking an idle app.

- Enabled Tabs accept accessibility activation by ID in both modes. Focus
  leaves selection unchanged. The gallery can select and reveal an offscreen
  tab through its accessibility mirror. The vertical preview has room for
  the selected panel below the strip.

- Accessibility actions target the requested Menu row. Focus moves the active
  row without invoking a command. DropdownButton supports activation on both
  halves of the Link variant. The WASM gallery forwards these actions to CUI.

- List, Select and styled Combobox accept accessibility activation on the
  requested option. Accessibility focus moves their option cursor without
  committing a selection. The WASM gallery forwards these actions to CUI.

- The WASM gallery supports keyboard copy, cut and paste in Input, Input Group,
  Form fields, Textarea, Editor, Toolbar Find and Command query. Editor can
  distribute pasted lines among multiple selections. Read-only Input allows
  copying and masked Input protects its content from copy and cut.
- The Go and Rust controlled Slider examples can open native SDL windows and
  show proposed and confirmed values. The clean-install package smoke tests
  run acceptance, vertical rejection and single-thumb modes headlessly.
- Retained C can read typed expansion changes for Accordion Items and
  Collapsible with `CUI_BRIDGE_VALUE_DISCLOSURE_V1`. The existing queue
  keeps its Change count and ordering. Typed events add the owner, previous
  and final expanded values, and available input evidence.
- Python, JavaScript, TypeScript, Go and Rust Accordion and Collapsible builders can
  dispatch those snapshots with `on_disclosure_change` (Go uses
  `OnDisclosureChange`) or read them from the typed interaction poll.
  Existing Change callbacks continue to work.

- Python, JavaScript, TypeScript, Go and Rust Attachments can handle enabled Open,
  Remove and Retry actions with `on_attachment_action` or Go's
  `OnAttachmentAction`. The handler uses the existing typed snapshot during
  post-step dispatch. JavaScript and TypeScript probe callback support
  separately from manual polling.

- Retained C and all five language builders' Notification slots accept
  Alert, GroupBox, Collapsible and Rating.
  `cui_bridge_notification_slot_supports_kind_v1` reports which kinds a shared
  C bridge can mount in either slot. Python, JavaScript and TypeScript use
  `app.supports_notification_slot_kind(widget.kind)`. Go uses
  `app.SupportsNotificationSlotChild(widget)`. Rust uses
  `app.supports_notification_slot_kind(kind)` with an ordinary `Kind`.
  The builders preserve the original supported set on an older bridge.

- Retained C Buttons accept copied per-phase paint via
  `cui_bridge_button_set_paint_v1`. This covers standalone Buttons, joined
  group members and named Dialog and Notification actions.
  Python, JavaScript and TypeScript expose the same phases via `button_paint`.
  Go uses `ButtonPaint` or `SetButtonPaint`. Rust uses `button_paint` on
  the App and Builder.

- Immediate C ButtonGroup can apply Button paint callbacks to individual joined
  children, preserving square joins and controlled selection. The Button gallery
  demonstrates state-dependent shadows on horizontal and vertical groups.

- RadioGroup, Tabs, Select, List and Stepper can observe applied Item selection
  after step through `on_selection_change` in Python, JavaScript, TypeScript
  and Rust or `OnSelectionChange` in Go.

- Input, Textarea, Editor and InputGroup can handle copied plain-text changes
  after step with `on_text_change` in Python, JavaScript, TypeScript and Rust or
  `OnTextChange` in Go.
  Ordinary Change and opted-in Enter Submit keep their existing behavior.

- Slider, NumberInput, Rating and Pagination expose typed applied numeric
  changes after step in Python, JavaScript, TypeScript, Go and Rust. Ordinary
  Change remains available.

- Checkbox, Switch and Toggle offer typed applied boolean callbacks after
  step in Python, JavaScript, TypeScript, Go and Rust. Ordinary Change remains available.

- Calendar, DatePicker, default TimeField and ColorPicker can handle typed
  applied values after step in Python, JavaScript, TypeScript, Go and Rust.
  Ordinary Change remains available.

- Python, JavaScript, TypeScript, Go and Rust ComboBox can handle copied
  aggregate query and selection changes through post-step dispatch. Ordinary
  Change remains available.

- Python, JavaScript, TypeScript, Go and Rust Trees can handle typed net
  selection, branch expansion and each opted-in Item invocation through the
  usual post-step dispatch. Ordinary Change and Item Click remain available.

- Python, JavaScript, TypeScript, Go and Rust Command palettes can opt into
  typed query and selection changes and Item confirmations through the
  existing post-step queue. Ordinary Change and Item Click remain available.

- Command palettes with nearby element IDs can render and receive pointer
  input together in the same view.

- Python, JavaScript, TypeScript, Go and Rust Button, Dialog and AlertDialog
  can opt into typed Footer action and completed-close callbacks. They use the existing
  queue, with ordinary Click and Close callbacks available as fallback.

- Retained C, Python, JavaScript, TypeScript, Go and Rust can opt into
  Input and InputGroup Submit notifications with the text at each eligible
  Enter. Existing Change callbacks keep delivering the final applied text.

- Input, Textarea, Editor, Input Group and NumberInput support exact per-field
  shortcut overrides in retained C, Python, JavaScript, TypeScript, Go and Rust.
  Their headless hosts can queue Home/End, Page Up/Down, Backspace/Delete and
  editing letters.

- NumberInput uses the shared word movement and deletion shortcuts. Multicursor
  Editor processes Select All, Undo and Redo in order with typing and navigation.

- Command+Left/Right moves to value or visual row boundaries in text fields.
  Command+Up/Down goes to value or document boundaries, including in Command
  and ComboBox queries. Shift extends the selection with either chord.
  In an open ComboBox, modified Home/End edit the query and plain Home/End
  navigate suggestions.

- Retained C, Python, JavaScript, TypeScript, Go and Rust Trees can opt into
  one Item Click per accepted row invocation, including repeat invocation.
  The shared queue offers typed owner and input evidence when requested.

- Retained C, Python, JavaScript, TypeScript, Go and Rust can opt into typed net
  selection and expansion changes for Tree. Records carry historical Item
  handles and available input evidence.
  Tree typeahead now accepts the copied text events used by application hosts.

- Retained C, Python, JavaScript, TypeScript, Go and Rust can opt into
  Command query, selection and Item activation notifications with available
  input evidence on the existing queue.

- Retained C, Python, JavaScript, TypeScript, Go and Rust can opt into Gregorian
  dates, 24-hour times and packed RGBA on Calendar, DatePicker, default TimeField and ColorPicker
  changes. Legacy callbacks and configured TimeField delivery keep their
  current behavior.

- Python, JavaScript, TypeScript, Go and Rust can read all supported typed
  interaction snapshots from one poll, including ButtonGroup selection and
  its child Click. Existing family-specific polls and callbacks stay available.
- Retained C, Python, JavaScript, TypeScript, Go and Rust can opt into typed
  Menu and DropdownButton Item activations with the captured command handle
  and available input evidence. All five language builders can dispatch
  typed commands with an ordinary Change fallback. The separate
  DropdownButton primary action still dispatches Click.
- Retained C, Python, JavaScript, TypeScript, Go and Rust can opt into
  distinct ComboBox query and selection reasons on existing queued Change
  records. Callback behavior stays the same.
- Retained Input adds opt-in width, height, design size, read-only mode,
  alignment and a copied placeholder in C, Python, JavaScript, TypeScript,
  Go and Rust. Existing edit queues keep the same behavior.
- Fixed Textarea teardown after removing a field with a configured layout.
- Retained Textarea adds opt-in width, height, row counts, auto-grow,
  wrapping, read-only mode, normal Tab traversal and a copied placeholder
  in C, Python, JavaScript, TypeScript, Go and Rust. Layout changes preserve the
  document and the existing edit event queue.

- C apps can declare fixed and flexible columns with `cui_responsive_columns`.
  The dashboard, native starter, and Textarea gallery use it to size panes
  before submission and switch layouts at narrow widths.
- Native C apps with bidi text can opt into missing-glyph placeholders after
  registered fallback attempts. Measurement and paint preserve the rest of
  the run. Retained C, Python, JavaScript, TypeScript, Go and Rust expose the
  policy on SDL. Strict coverage remains the default.
- Textarea's growing viewport stays inside the field during resize, including
  with horizontal scrolling. In an unclipped column with a fixed or
  resolvable percentage width, it updates wrapping, auto-grow height,
  selection, caret and IME position in the same frame. Custom Command rows
  also remeasure at these widths. Returning to the default Textarea width
  rewraps immediately. Reflow keeps a visible focused caret in view and
  honors explicit scrolling.
- Textarea resolves pointer selection against the displayed rows when a resize
  and pointer input arrive in the same frame. The selection and IME anchor
  update with the new layout.
- Retained C, Python, JavaScript, TypeScript, Go and Rust can style a Notification's
  Close Button fills, focus, corners, cursor and embedded icon without
  changing dismissal timing. Notification card and Close styles also work
  under Root View.
- Retained Notification cards support per-card fill, border color and width,
  and four corner radii in C, Python, JavaScript, TypeScript, Go and Rust.
  Omitted fields use theme defaults. The override fades with the card and
  shapes its default shadows.
- Retained Notification cards can replace or suppress their default shadow
  with copied DROP and INSET layers that follow the card's transition.
  C, Python, JavaScript, TypeScript, Go and Rust expose the typed card target.
- Retained C Notification cards can mount Body and Actions columns with
  ordinary child controls. The action controls keep their existing events
  and the card retains its independent Close and timer.
- Python, JavaScript and TypeScript can mount those columns with
  `notification_slot`, probe older providers and reuse the existing Button
  and value-change callbacks.
- Go and Rust add typed `NotificationSlot` roles and the same optional
  capability with bundled and shared bridges.

- Retained C can opt into a typed Dialog or AlertDialog CLOSE payload with the
  built-in dismissal cause and any available input evidence. Existing polls
  retain their surface result and queue behavior. Python, JavaScript,
  TypeScript, Go and Rust combine typed close causes and named Footer
  activations in an opt-in manual poll.

- The retained C bridge offers an opt-in typed view of named Dialog and
  AlertDialog Footer Button activations, including the action role, owner
  handle and available input evidence. Existing Click and Close delivery
  preserves its ordering. Python, JavaScript, TypeScript, Go and Rust can opt
  into copied action records with a capability probe and a manual poll.

- Retained C Button groups support horizontal or vertical layouts, shared
  focus paint, and single or multiple selection. A selection change queues a
  copied snapshot after the ordinary child Click.
- Python, JavaScript, TypeScript, Go and Rust expose retained Button groups
  and typed committed selection callbacks.
- Input, Textarea and Editor share a blinking insertion caret while focused
  and editable. Editing or moving restarts the visible phase. Reduced motion
  and active IME composition keep the caret steady. On SDL3 the caret pauses
  while the window is inactive and reappears when it regains input focus.
  OtpInput keeps its editable cell caret steady under reduced motion and
  preedit, and the retained SDL3 run loop schedules its blink updates.

## 0.1.0-alpha.17

- Box-scoped text defaults set a fallback size and solid color for Labels
  and Icons and a fallback color for Spinners. Use them from immediate C or
  retained C, Python, JavaScript, TypeScript, Go and Rust.
- Immediate C Kbd can resolve key labels through a host callback. The gallery
  previews resolved labels and the portable fallback.
- Buttons can use Variant focus or a translucent Outer Ring. Immediate C
  supports both with joined groups and style callbacks. Retained builders
  support both on Buttons, including Dialog and Notification actions.
  In the gallery, the focus selector also applies with Surface shadows enabled.

## 0.1.0-alpha.16

- Styled C Root can mount composed Dialog and AlertDialog owners. Retained C,
  Python, JavaScript, TypeScript, Go and Rust can use six named slots, a
  scrollable Body and a fixed Footer. Typed Footer actions queue the ordinary
  Button click followed by one accepted, cancelled or closed result.
- Retained Popover supports anchored placement, arrows, focus entry and return,
  and an opt-in right-click trigger. Normal primary, keyboard and touch
  activation remain available to application callbacks.
- Retained Notifications support one action Button per card and optional
  auto-hide. Hover or focus pauses the five-second timer.
- Stepper's optional Centered Fill layout aligns labels around each marker
  and draws connectors through the marker row. The gallery previews the layout.
- Removing configured Attachment and disclosure nodes safely releases their
  owned options.

## 0.1.0-alpha.15

- Immediate C Root and retained C can opt into responsive notification cards.
  Longer messages wrap, and the Close button has a dedicated area. Python,
  JavaScript, TypeScript, Go and Rust expose the retained option. Immediate
  Root also reports when a notification next needs to render.
- Retained VirtualList supports horizontal rows with live projections, stable
  keys and scrolling in C and all five language bindings.
- Retained Kbd keycaps support responsive sizing, box and text styling, and
  solid or gradient text in C and all five bindings.
- Stepper can wrap titles and descriptions in equal horizontal lanes or
  beside vertical indicators. The gallery offers **Wrap labels** as an
  opt-in layout, and all five bindings can probe and use it.

## 0.1.0-alpha.14

- Retained C, Python, JavaScript, TypeScript, Go and Rust can render a rotating
  Spinner with a catalog icon or a shared SVG resource. Applications can set
  size, color, built-in easing and reduced motion, and read the latest motion
  sample. Existing Spinner builders still render their original indicator.
- The Spinner gallery previews custom SVG artwork and provides the C code.
- The Skeleton gallery demonstrates loading-to-content transitions for a
  profile, article list and table. C ThemeSet registry V2 can import an owned
  solid Skeleton color with secondary fallback.
- The Badge gallery opens to a responsive support inbox with photo avatars,
  notification icons, and nested unread and verification markers. The copied
  C example is the same implementation that runs in the browser.

## 0.1.0-alpha.13

- Command searches UTF-8 labels and keywords using Unicode 17 lowercase and
  whitespace rules. Custom matching and raw query callbacks keep their contracts.
- Custom Command rows measure against the current width when a Dialog opens
  or resizes. Growing palettes in fixed-width columns use the same behavior.
  Short lists keep that width when their scrollbar track narrows.
- Retained C, Python, JavaScript, TypeScript, Go and Rust can compose typed Kbd
  hints with platform labels, plain or outline styles, and accessible names.
  Providers without typed Kbd continue to accept literal shortcuts.
- Style Kbd pills with a shared box, typography token and solid or gradient
  text. Bounded pills can wrap as the parent narrows.
- Typed Kbd hints apply Unicode 17 uppercase to the first scalar. They handle
  expansions such as `ß` to `SS` and preserve the rest of the label.
- A growing Command palette keeps a fully visible selection in view when
  custom row heights change. Scrolling away from the selection remains
  effective across a resize.

## 0.1.0-alpha.12

- Carousel can size slides to their content on either axis. Immediate C, the
  interactive gallery, and retained C, Python, JavaScript, TypeScript, Go and
  Rust support the new sizing mode.
- Retained Carousel supports vertical layout, looping, inline arrows and
  pagination, custom arrow and marker content, and independent control sizes.
  Apps can place their own buttons and use the same snap navigation and
  selection events.
- Retained Carousel dragging preserves a gesture across frames. Copyable
  gallery examples and the Carousel guide cover sizing and navigation.

## 0.1.0-alpha.11

- Accordion and Collapsible built-in titles can use separate hover,
  keyboard-focus and press typography and color in immediate C, retained C,
  Python, JavaScript, TypeScript, Go and Rust. The gallery demonstrates all
  three states with copyable examples.
- Retained Attachment supports fitted metadata, shared sizes, vertical
  previews and copied RGBA images in C, Python, JavaScript, TypeScript, Go and
  Rust. A progress fraction of 0.4 displays 40%.
  Media-only cards respect the preview aspect at explicit widths.
- Retained Attachment offers opt-in Open, Remove and Retry in C, Python,
  JavaScript, TypeScript, Go and Rust. A manual typed poll reads actions and
  ordinary events from the existing queue.
- Retained Attachment cards can host custom preview fallbacks, overlays,
  metadata and action rows in C, Python, JavaScript, TypeScript, Go and Rust.
  Child controls keep their own events and lifetimes.
- Carousel supports viewport-relative slide sizes. The WASM gallery shows
  one, two or three slides on either axis. Retained C and all five bindings
  support horizontal fractional slides with fixed or growing viewports.
- The installed-binding workflow tests the Rust crate once and exercises both
  Go package variants.

## 0.1.0-alpha.10

- Accordion and Collapsible offer responsive widths, shared size presets and
  customizable SVG indicators. Accordion can join items into one group, with
  configurable dividers. Per-trigger appearance includes paint, focus and cursor.
- Headings support shared and per-item typography and sizing, with distinct
  expanded and disabled styles. Long titles reflow as the panel narrows.
  Accessibility activation goes to the targeted trigger.
- Retained C, Python, JavaScript, TypeScript, Go and Rust expose the disclosure
  options and preserve queued change events. The runnable workspace preferences
  examples exercise the styling and update a status label from a change handler.

## 0.1.0-alpha.9

- Standalone Radio shares RadioGroup's configurable indicator layers across
  immediate C, the retained C bridge and the five language bindings. The
  opt-in controlled C presenter issues typed selection requests and leaves
  selection with the caller. Retained builders keep their change notifications.
- Rating supports whole and half values, custom SVG marks and hover previews
  that leave the committed value unchanged. The gallery and retained
  builders show the same options.
- Stepper Fill expands the connectors along the available width or height.
  The gallery switches axis as space changes, and retained builders can select
  either axis.
- Retained VirtualList accepts up to 64 live rows and can preserve the
  visible row across inserts and removals using stable keys. The existing
  fixed-row interface remains available.

## 0.1.0-alpha.8

- C RadioGroup can crossfade selection marks with the theme spring while
  updating selection and accessibility in the same frame. The WASM example
  shows the animation with reduced-motion support.
- Standalone C Radio has an opt-in animated mark and keeps the existing
  shared-integer selection contract.
- The retained C bridge can animate either Radio variant while preserving its
  queued selection notifications.
- Python, JavaScript, TypeScript, Go and Rust expose the optional Radio and RadioGroup
  animation. Their delivery forms update an arrival estimate in the existing
  selection callback.

- RadioGroup options can show accessible descriptions and decorative content.
  Retained builders use the existing Item detail setter for descriptions.
  C bridge, Python, JavaScript, TypeScript, Go and Rust callers can opt direct
  Items into a bounded set of decorative children while keeping one focus and
  selection target for the row.
- Standalone Radio and RadioGroup options can show delayed hover and focus
  tooltips in immediate C, the retained C bridge, Python, JavaScript and
  TypeScript, Go and Rust. The WASM gallery and delivery forms show a hint on
  Priority.
- Immediate C Radio and RadioGroup accept signed keyboard tab ordering.
  RadioGroup remains one Tab stop. The WASM gallery demonstrates the option.
- Retained C, Python, JavaScript, TypeScript, Go and Rust expose the optional
  ordering and keep existing selection events. The delivery forms put the group
  before Reset in Tab order.

## 0.1.0-alpha.7

- Pagination wraps its controls at the available width and keeps the page
  counter on one centered line. It supports shared size presets, fractional
  custom heights, configurable page budgets, localized arrow hints, and
  ellipsis jump menus. Retained C, Python, JS/TS, Go and Rust expose the
  extended configuration through the existing page-change event.
- Responsive Notification cards wrap titles and messages and reserve a
  separate Close target. Persistent notices support Tab and touch dismissal,
  and a long notice can place its action on a separate row. The new presenter
  is available in C and the gallery.
- C Attachment cards have an opt-in presenter for independently styled
  filenames and descriptions. Long text ellipsizes at grapheme boundaries
  while accessibility retains the full name. The gallery shows the same
  behavior with images and independent actions.
- Sidebar reveals newly focused rows within its scrollable body. The header
  and footer stay pinned, and the body reserves the configured scrollbar
  width only when a visible bar can overflow.
- Release qualification runs on branch pushes. Library and Go version tags
  reference the already-qualified commit without scheduling duplicate builds.

All 78 catalog families have tested subsets. Full-family verification,
physical device checks and registry publication remain open.

## 0.1.0-alpha.6

- The localized TimeField offers an opt-in single Tab stop with internal
  segment navigation, IME composition and size and appearance options in C.
  Chromium and the Linux accessibility adapter expose the committed value and
  the active segment. The language packages retain their localized builder
  APIs and include reproducible examples. Ordered IME stays a direct C API.
- Growing Input and InputGroup controls place the caret, selection and IME
  anchor using the current frame's width during live resize. Textarea keeps
  carets at wrapped line edges visible and supports Alt+Arrow word navigation.
- Line charts render continuous strokes across display scales and can show
  circular points at a logical size. Plot retains the full initial touch
  displacement and can hand a declined vertical drag to the browser page.
- Carousel arrows and pagination inherit the viewport's disabled state.
  Calendar and DatePicker keep queued keyboard navigation across year pages
  and require a fresh activation to choose the month.

All 78 catalog families have tested subsets. Full-family verification, physical
platform checks and publication to PyPI, npm and crates.io remain open.

## 0.1.0-alpha.5 — 2026-11-25

- DataTable keeps the visible row and selection across keyed updates. C, Python,
  JavaScript, TypeScript, Go and Rust support opt-in near-end paging and copied
  snapshots of up to 10,000 rows within a 32 MiB native app budget. Ordinary
  setters accept 32 rows. Applications own page transport and request lifetime.
- Retained Icon and Badge builders share owned SVG artwork across all five
  language bindings. Configured Badges preserve the actions of their children.
  Responsive Skeleton builders include runnable loading-to-content examples.
- The native starter switches between pinned Sidebar and compact Sheet
  navigation as the window resizes. Projects combines resizable panes and
  bounded tabs. Short Settings pages stay accessible through scrolling and
  keyboard focus.
- VideoPlayer adds mute and volume controls with host confirmation. Its browser
  example uses decoded audio and player-only fullscreen. The optional native
  example uses FFV1/PCM with SDL audio gain.
- Scroll input follows the same wheel step in DataTable and Scrollable.
  Bounded horizontal tabs accept Shift-wheel on SDL. The gallery includes
  anchored updates in DataTable and variable-height VirtualList.
- Popover adds explicit trigger linking and optional right-click toggling.
  HoverCard follows intrinsic content changes. Composed Dialog discards held
  input across reopen and Command fills its panel on the first frame.
- Core indexes box IDs and semantic ancestry and reuses clipped hit results
  during hover queries. The Linux C adapter adds opt-in AT-SPI numeric Slider
  actions. Broader assistive-technology and hardware acceptance remains open.

All 78 baseline families remain in the gallery. Remote data adapters, full
component parity, native platform acceptance and registry delivery remain open.

## 0.1.0-alpha.4 — 2026-11-01

Published GitHub prerelease with matching website and native starter assets. Alpha.3
artifacts remain immutable. Evidence and remaining platform/registry gates are tracked in
[the release checklist](docs/RELEASING.md) and [beta roadmap](BETA_VERSION_ROADMAP.md).

- Adds controlled typed Slider APIs and authoring support in Python, JS/TS, Go
  and Rust, with compatibility, lifetime, malformed-record and copied-value checks.
  Native numeric accessibility delivery remains incomplete.
- Adds a separate locale-aware TimeField widget with typed configuration,
  parsing/formatting, bounds and C/Python/JS/TS/Go/Rust authoring. Legacy scalar
  fields remain available. Focused current/old/partial-provider, dynamic/static
  and browser checks pass; broader native IME/platform acceptance remains open.
- Adds six-slot Dialog composition, intrinsic initial sizing, fixed-footer body
  scrolling and idle quiescence, with desktop/touch gallery coverage. Broader
  lifecycle policies and foreign composition facades remain open.
- Adds configured C Badge artwork using ordinary Icon state, style constraints
  and explicit ownership; the gallery includes real artwork and child activation.
  Configured Badge language authoring remains pending.
- Adds opt-in public C software V2 rendering, bounded preparation and owned-frame
  lifetimes for backgrounds, shadows and styled text; SDL_Renderer V2 consumes
  the same checked representation. SDL_GPU, Sokol and equivalent foreign paint
  authoring are not established by this change.
- Adds owned Skeleton theme palettes and explicit preset/custom colors, a fixed
  painter, and own-root full/fraction/flex presentation with source-ordered style
  refinement. Legacy phase/easing behavior is preserved; modern binding options
  and gallery exposure remain separate gaps.
- Adds app-owned C bridge Icon resources with copied SVG/maps/bitmap utilities,
  bounded ownership and source quotas. These utilities do not yet provide
  configured Icon/Badge node rendering or foreign resource facades.
- Fixes movable Table header touch-drop admission without changing the legacy
  mouse path. Representative nested scrolling and touch regressions are covered.
- Preserves timestamps for unchanged generated SDK/distribution/skill outputs and
  bounds compiler concurrency. Rebuild/hosted-CI speedups remain unmeasured.
- Adds a maintained beta roadmap and updated API, human and agent guidance.

All 78 baseline families remain present. This release does not establish full
component parity, physical GPU/OS/assistive-technology acceptance or publication
to PyPI/npm/crates.io. Use matching headers/libraries and consult binding omissions.

## 0.1.0-alpha.3 — 2026-10-31

- Adds opt-in Stepper indicators/connectors, bitmap icons and shared xs–9xl
  sizing, with controlled navigation and copied gallery examples. Centered and
  responsive composition, exact source styling and language builders remain gaps.
- Adds a nested Resizable explorer/editor/console example with independent
  handles and copied C usage; repeated desktop/touch drag regressions are covered.

- Constrains populated grow-width Input viewports during parent resizing,
  including InputGroup prefix/suffix composition, while preserving clipping.
  Caret/selection scroll and IME projection can still lag one resize frame.

- Adds a separate civil DateTime picker with minute/second precision, 12/24-hour
  display, explicit assignment, presets and clear actions; includes compiled C
  examples and real desktop/touch gallery controls. Timezones and date ranges are
  outside this API; existing date-only entry points remain available.
- Adds Questionnaire progress and named title/description/error presentation,
  token sizes and copied usage examples. Legacy presentation defaults remain
  available. Adds checked container/card metrics, masked box refinements and
  borrowed custom-child views; Input and general styling parity remain incomplete.
- Adds opt-in Popover anchor positioning, signed offsets and arrows, with
  desktop/touch gallery controls, software/WASI and private-Xvfb validation.
  SDL3 and Canvas consume bounded analytic meshes with pixel and recovery tests;
  exact reference rasterization, untested native drivers and positioning builders
  remain outside the verified scope.
- Adds independent DropdownButton paint refinements and explicit custom-shadow
  gates, with desktop/touch gallery controls and compilable usage. Null/zero
  descriptors retain the legacy path. New options are C-only. Adds separate semantic names, signed
  tab ordering and skip-tab controls for each half; optional pressed-button
  accessibility mapping and source theme-token parity remain incomplete.
- Adds opt-in date-only DatePicker presets, clear/Delete actions and an interactive
  desktop/touch gallery mode. Legacy date-only APIs remain available.
- Adds bounded Questionnaire copy-out snapshots, keyboard shortcut policies and
  persistent typed observation with explicit payload, nesting and lifetime rules.
- Adds Avatar metrics, identity palettes, SVG placeholders and typed activation
  observers, including ordered stack-child observation.
- Adds reusable VideoPlayer defaults, seek icons, player-only browser fullscreen
  and an audible browser sample.
- Adds an optional macOS Speech transport with injected Apple SDK tests; physical
  microphone/permission acceptance and Linux/Windows recognizers remain unverified.
- Adds an optional native FFmpeg/SDL video-audio example with a local bounded
  fixture; this does not imply general codec, device or platform acceptance.
- Fixes source-package configuration when documentation examples are absent,
  keeps C++ header checks optional for C-only builds, and checks DatePicker
  semantic values independently of C struct padding.
- Rebuild C consumers and bindings with matching headers and libraries:
  `cui_questionnaire_state` gained an observer pointer. Language builders do not
  expose the new C observer/payload arenas, Questionnaire presentation/geometry options,
  DateTime/DatePicker action options, explicit Popover positioning or split-button
  paint refinements.
- [GitHub release artifacts](https://github.com/mattmezza/cui/releases/tag/v0.1.0-alpha.3)
  and the public Go module tag/proxy are available. PyPI, npm and crates.io
  publication remain separate work. All 78 catalog families remain present; full
  feature parity is unfinished.

## 0.1.0-alpha.2 — 2026-10-20

- Adds implemented component event facades while retaining explicit typed and
  host-service exceptions; this does not imply uniform APIs or full binding parity.
- Fixes secure Styled InputGroup masking and owned IME composition lifetime, and
  same-frame IME caret ownership during Find-to-Editor focus transfer.
- Adds focused callback-contract and distribution compiler regressions.
- Adds call-local VirtualList final-offset and MessageScroller double-offset/tail
  observers, preserving legacy reduction and deferred-window semantics.
- Adds bounded Questionnaire box-slot styles and six translated labels; rebuild
  consumers for the extended by-value options structure.
- Makes human skill discovery concise, preserves full/JSON output and adds explicit
  partial Markdown section reads without clipping canonical limitations.
- Adds a real browser-decoded Video gallery extension with bounded WebM/MP4
  assets, CUI controls and explicit decoder/audio limitations; baseline remains 78.
- Published as GitHub release artifacts with validation receipts. PyPI, npm,
  crates.io publication and a public Go module tag remain separate work.
- Alpha.1 versions, tags and published assets remain immutable.

## 0.1.0-dev

Initial experimental C11/Clay foundation. No stable ABI or production-readiness commitment.

### Application-building and debugging

- Bounded first/latest diagnostics report operation, ID, frame, message, subsystem,
  capacity counters and open-box paths. Optional callbacks leave logging to the host.
- Opt-in text/JSON layout exports include box ancestry, requested sizing and resolved
  bounds/clips. Native bundle hosts expose `--debug-layout text|json`.
- Identity-bearing avatar/tag calls and relevant Core operations reject zero IDs
  explicitly; anonymous layout boxes remain supported. See `docs/IDS_AND_LIFETIMES.md`.
- `cui_text_ellipsis` resolves constrained single-line text in the current frame,
  preserves grapheme boundaries and keeps the full semantic label.
- `cui_icon_query` distinguishes unknown, nonembedded and embedded icons; an
  opt-in missing-icon outline preserves the original failure result.
- Native bundles support multiple application sources, custom targets, a two-file
  starter and a mail acceptance fixture. Guides cover layout, identity and debugging.
- Website documentation adds symptom search, matching public-header declarations,
  versioned agent exports and checksummed native source downloads.
