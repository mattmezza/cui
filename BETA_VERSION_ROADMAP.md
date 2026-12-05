# CUI beta roadmap

Updated: **2026-12-05** · Status: **working alpha; beta scope unfinished**.

**Goal:** complete and verify all **78 frozen component families**, plus the
requested native, language-binding, documentation and website capabilities.
The first beta targets C on Linux and the WASM gallery. Complete known C
component API gaps, layout and typography, accessibility and input, and Linux
native reliability in that order. Run focused regression checks for each
change. Defer the full end-to-end comparison with the frozen baseline until
later under the overall parity goal. Broader language binding coverage follows
Linux reliability. Full macOS and Windows acceptance and registry publication
can follow the first beta. Keep shipped subsets compatible.
Start with the next milestones and use the acceptance checklists to
track release readiness.

## Next milestones, in order

1. **Close known C component API gaps.** Resolve reported API regressions
   and document consistent component events, state and composition in runnable
   C examples. Verify the changed paths, then move to layout and typography.
   Keep the full 78-family end-to-end comparison as a separate follow-up.
2. **Finish layout and typography.** Start with same-frame multiline reflow
   when siblings determine the available width. Verify responsive layout and
   text styling in composed C applications and the WASM gallery.
3. **Verify accessibility and input.** Finish semantic and input acceptance
   before taking on Linux platform reliability. Cover keyboard, IME, touch and
   assistive technology on the supported Linux and browser paths.
4. **Finish Linux native reliability.** Verify window lifecycle, live resize,
   rendering and media on Linux.
5. **Qualify and deliver the first beta.** Publish matching C library, Linux
   native starter and WASM gallery artifacts with human and agent references.

**Follow-up work.** After accessibility, input and Linux reliability pass,
resume Python, JavaScript, TypeScript, Go and Rust authoring against the
verified C APIs. Continue compatibility checks for shipped bindings and
platforms. Full macOS and Windows acceptance and registry publication remain
separate follow-ups.

## At a glance

| Track | Current status |
| --- | --- |
| Public release | **v0.1.0-alpha.27**, with the native starter, static Linux C libraries and language assets. [Release](https://github.com/mattmezza/cui/releases/tag/v0.1.0-alpha.27) |
| Component coverage | **All 78 families have tested subsets. Zero families are fully verified.** |
| Public website | GitHub Pages serves the redesigned home, release notes, native starter and 78 interactive WASM demos. The Pages workflow verifies that the runtime, docs and API index match the deployed source revision. [Deployment history](https://github.com/mattmezza/cui/actions/workflows/pages.yml) · [Live build receipt](https://matteo.merola.co/cui/build-info.json) |
| Control styling | Immediate and retained C share Draw V2 indicator fills for Checkbox and Radio. Switch styles the track and thumb independently. Typed Slider styles the track, fill and both thumb surfaces. Linear Progress styles the track and fill, with smooth updates and loading in retained C. The Radio gallery includes grouped keyboard selection and a standalone controlled option. [Radio guide](docs/RADIO_GROUP.md#style-the-indicators-by-state) |
| Released C component work | Immediate C and the WASM gallery add localized DatePicker trigger styles, typed date and time changes, and atomic numeric date-range entry. Interactive HoverCards support Tab exit and trigger focus return. Retained C adds grouped DataTable headings and custom content for headings and status rows. Shared sizing covers retained choices, form controls, Form, Settings and both Badge kinds. The gallery fits large NumberInput and OtpInput previews with horizontal touch scrolling. Composed retained C dialogs can guard an unsaved draft and queue typed dismissal proposals. [Guide](docs/DIALOG_COMPOSITION.md#guard-dismissal-in-retained-c) |
| Packages | Alpha.25 GitHub assets and the public Go module match the tested release. PyPI, npm and crates.io publication remain open. |
| Clipboard | Immediate C and the gallery support dynamic text and synchronous or deferred completion. Retained C copies through the native host and reports typed results. The workspace share example updates its status from those results. Dedicated language builders remain open. [Clipboard guide](docs/CLIPBOARD.md) |

The [C event audit](docs/design/COMPONENT_EVENTS_REMAINING.md#exhaustive-disposition-7878)
has a disposition for all 78 families: 53 additive typed facades, two existing
typed APIs with distinct timing, and 23 presentational or host/resource
exceptions.

### C component APIs still open

Alpha.23 ships the verified workspace composition, nested overlay fixes,
Chart axis fitting and Plot category axes. See the remaining C work below.

- **Compound controls and overlays.** Finish child-slot support and dismissal
  and focus handoff in nested Dialog, Sheet, Popover and Notification content.
  Parent dismissal retires nested retained modals and Sheets, including
  confirmations in Command's Header, Footer and Empty slots. Closing a
  Sheet also retires choice popups in live Settings descriptions and Dock
  toolbars. Removing an open surface restores its eligible opener, including
  when removing a Popover with a trapped-focus Sheet. A scrolling Sheet reveals newly
  focused Body controls. Retained Header and Footer rows can be disabled
  independently while their layout and values stay in place. The Sheet
  retires their nested popups silently. [Disable a fixed row](docs/SURFACES.md#disable-a-fixed-sheet-row)
  Styled Root can replace a mounted Sheet and retain its original opener.
  [Focus after removal](docs/DIALOG_COMPOSITION.md#restore-focus-after-removing-a-retained-surface)
  Nested Popover controls can extend outside their parent's rectangle in
  immediate and retained C. Pressing one leaves the parent open, and Escape
  returns focus to the child opener. [Popover guide](docs/POPOVER_ANCHORS.md#dismiss-a-nested-popover-before-its-parent)
  Retained Dialog and AlertDialog Footers can join named Save and Discard
  actions in a ButtonGroup. Typed actions keep the segment identity and the
  owner's dismissal policy. [Grouped Footer actions](docs/DIALOG_COMPOSITION.md#join-named-footer-actions-in-a-buttongroup)
  Wrapped ButtonGroups in Notification Body and Actions adapt to the card's
  width through padded containers and keep the focused and selected segment.
  [Schedule example](docs/BUTTON_GROUP.md#style-the-retained-group-shell)
  Retained Notification supports date, date/time and color pickers,
  standalone Radio and named RadioGroup in Body and Actions. RadioGroup
  options can contain passive decorations and send the same typed selection
  as a group elsewhere in the app. An InputGroup fits either slot and
  keeps its typed Submit and separate addon Click. The Reports workspace
  applies a report title without opening a second surface.
  [Inline title editor](docs/NOTIFICATION_COMPOSITION.md#edit-a-title-in-retained-c)
  Input and Textarea also shrink to the current card width. Textarea
  reflows while editing and preserves its draft when the card closes or
  the edit surface is too narrow to submit.
  [Inline review comment](docs/NOTIFICATION_COMPOSITION.md#edit-a-comment-inside-the-card)
  NumberInput fits both slots through padded containers and preserves the
  draft and applied value across dismissal. The Reports example updates
  its export quantity through one typed Change per step.
  [Export quantity](docs/NOTIFICATION_COMPOSITION.md#set-an-export-quantity-in-retained-c)
  Both slots can also mount the controlled SliderModel. Horizontal
  tracks fit the card, and accepted Single or Range updates keep it open.
  [Trim preview](docs/NOTIFICATION_COMPOSITION.md#edit-an-interval-in-retained-c)
  Both slots can also mount a selectable Markdown TextView. It fits the
  card and preserves selection and scroll on dismissal. The runnable
  Reports workspace opens a review checklist inside the card.
  Touch pans over text preserve selection. Headless Linux covers both card
  slots and shared selection across TextViews. Headless Chromium verifies
  finger pan and tap in the WASM TextView. A completed tap can clear the
  selection without closing the card.
  [Checklist](docs/NOTIFICATION_COMPOSITION.md#show-a-markdown-checklist-in-retained-c)
  Broader child-slot coverage and cross-family focus cases remain open.
  [Root guide](docs/ROOT.md#replace-a-mounted-sheet) ·
  [Notification guide](docs/NOTIFICATION_COMPOSITION.md#choose-report-visibility-in-retained-c)
- **Data-heavy and workspace components.** Retained C can claim and copy
  bounded DataTable row windows, preserving selection through eviction.
  Immediate Base and Styled C can bind borrowed windows with real keys and
  logical positions. Both APIs seek across unloaded rows by keyboard
  and transfer focus on delivery. The Indexed inbox gallery demonstrates
  the immediate API with 100,000 rows and a 16-row window.
  [Retained row windows](docs/BRIDGE_COMPONENTS.md#load-a-retained-datatable-row-window)
  Immediate C DataTable V2 observes final visible ranges and dense paging.
  Private Xvfb checks cover batched input order, passive passes and copied
  payloads. Headless Chromium verifies that the Paged inbox uses the typed
  request when scrolling by mouse or touch. Retained C and language builders
  keep their existing copied paging snapshots.
  [DataTable callbacks](docs/TABLE_EVENTS.md#observe-visible-ranges-and-paging-requests)
  Retained C also fits a NumberInput and both step buttons in a keyed body
  cell. A scalar Change identifies the editor independently of grid selection.
  Headless C covers pointer and targeted accessibility activation, stale input,
  and draft preservation through row moves. The C inbox updates a review
  estimate and its fallback text. [Numeric cells](docs/BRIDGE_COMPONENTS.md#edit-a-number-in-a-keyed-datatable-cell)
  Retained C also mounts a multiline Textarea at a keyed body cell. The note
  editor scrolls within its row and preserves its draft across loading,
  clipping and row moves, with ordinary copied text changes.
  [Notes in cells](docs/BRIDGE_COMPONENTS.md#edit-a-multiline-note-in-a-keyed-datatable-cell)
  Dock toolbars mount DatePicker, DateTimePicker and palette ColorPicker
  with ordinary typed notices and safe retirement when moving or hiding a
  panel. [Dock toolbar dates](docs/DOCK.md#pick-a-date-from-a-retained-panel-toolbar) ·
  [Dock toolbar colors](docs/DOCK.md#pick-a-color-from-a-retained-panel-toolbar)
  Retained Dock toolbars also mount a compact InputGroup with an inline
  Apply button and a NumberInput result limit. The Reports example consumes
  each control's ordinary notifications. Headless checks cover clipping,
  preserved drafts and retiring stale input when the panel moves.
  [Dock toolbar editors](docs/DOCK.md#add-a-filter-and-numeric-limit-to-a-retained-panel-toolbar)
  Retained Settings descriptions can mount Menu or DropdownButton with typed
  commands. The preferences example gives the split button a preview action
  and a separate sample-clearing command. Pane movement or omission retires
  open menus. [Settings commands](docs/SETTINGS.md#add-commands-to-a-live-description)
  Settings also mounts DatePicker, DateTimePicker and palette ColorPicker.
  Their panels keep typed values and retire during pane movement or
  ancestor dismissal. [Publishing defaults](docs/SETTINGS.md#choose-publishing-defaults-in-a-live-description)
  NumberInput and Textarea can edit a template inside a retained Settings
  field. The example consumes scalar and copied text changes to resize the
  draft and update a live preview. Filtering or scrolling a control away
  retires old input while preserving the draft and value.
  [Template editors](docs/SETTINGS.md#edit-a-template-in-a-live-description)
  Expanded Sidebar headers and footers mount DropdownButton. The Harbor
  Workspace opens Account from the primary half and dispatches typed menu
  commands from the caret. Compact mode keeps its single Menu button.
  [Sidebar account actions](docs/SIDEBAR.md#pair-a-primary-account-action-with-a-menu)
  Finish known workspace composition gaps. Command Header, Footer and Empty
  reflow on a follow-up redraw when an intrinsic sibling determines the width.
  A definite width reflows on the same frame. General intrinsic layout remains
  in the layout milestone. Immediate and retained C independently style the
  built-in search, result, group heading and empty text. Headless tests check
  reflow, focus and event delivery, and the WASM preview shows the four roles.
  [Command slot reflow](docs/COMMAND.md#fit-a-document-inside-a-slot) ·
  [Command typography](docs/COMMAND.md#style-the-palettes-text-roles-separately)
  Keyed DataTable cells now mount DatePicker,
  DateTimePicker and palette ColorPicker with ordinary value and lifecycle
  notices. [Calendar cell guide](docs/BRIDGE_COMPONENTS.md#schedule-a-date-in-a-keyed-datatable-cell)
  · [ColorPicker cell guide](docs/BRIDGE_COMPONENTS.md#edit-a-color-in-a-keyed-datatable-cell)
  Static retained Table cells also mount Select, Combobox, Menu,
  DropdownButton, DatePicker, DateTimePicker and palette ColorPicker. Scroll
  and resize retire open popups before stale input can change a value.
  [Review queue](docs/TABLE.md#put-a-choice-menu-in-a-retained-table-cell)
  · [Appointment example](docs/TABLE.md#put-a-date-time-or-color-picker-in-a-retained-table-cell)

  Retained Command now supports quick actions, app-filtered results and a
  borderless frame. App-filtered row refreshes use stable Item
  identity. Retained Command can insert passive result separators. The app
  can highlight and reveal a result and focus the next visible palette after
  layout. Declared responsive panes now measure custom results at their
  current width during submission. Immediate C can suppress confirmation when
  a dispatched action retires its owner. Immediate and retained C inherit
  Command font style, size, line height and ordinary foreground. Intrinsic sibling widths settle
  on a follow-up frame. Draw V2 adds Command frame and result fills. Retained
  C also exposes independent frame, Search bar and Item row shadow targets.
  Both C APIs style frame, search and action-row borders and corners.
  Draw V2 adds Search brushes for normal, focused and disabled states.
  In a definite Row, retained Command shares current width with its siblings.
  Growing content in Header, Footer and Empty reflows on the same step.
  [Slot layout](docs/COMMAND.md#fit-a-document-inside-a-slot)
  Immediate and retained C support gradient result titles by state. The title
  and its ellipsis share an axis while geometry and semantic names stay intact.
  [Title paint](docs/COMMAND.md#set-the-result-title-paint-by-state)
  Broader typography and intrinsic layout remain open. Command
  publishes both selection and the active option to the browser and Linux
  AT-SPI while preserving palette keyboard focus. Physical screen-reader and
  hosted acceptance remain open.
  [Command guide](docs/COMMAND.md#choose-a-quick-action-or-app-filtered-palette-in-retained-c)
  · [Result separators](docs/COMMAND.md#divide-retained-command-results)
  · [Highlight and focus](docs/COMMAND.md#set-the-highlight-and-focus-in-retained-c)
  · [Responsive panes](docs/COMMAND.md#put-a-palette-beside-a-flexible-panel)
  · [Action owner lifetime](docs/COMMAND.md#retire-an-action-owner)
  · [Command text defaults](docs/COMMAND.md#inherit-size-and-foreground-from-the-containing-box)
  · [Command surface guide](docs/COMMAND.md#style-the-frame-and-results)
  · [Selected result semantics](docs/COMMAND.md#expose-the-highlighted-result)
  Retained C Plot draws and picks vertical and horizontal bars. It also draws
  clipped Linear, Natural and Step After lines and areas. Keyed retained
  Plot series share a viewport and support Checkbox legends, grouped bars
  and signed stacks. Broader legend behavior remains open. Immediate C Chart
  now picks the nearest Line, Area or Radar point, including projected visible
  series. Retained C can opt into the original series slot and raw point
  value for pointer, keyboard and accessibility activation. Category
  activation remains the default. The C Chart series legend for Line, Area
  and Radar passes local Linux and Chromium checks.
  [Chart point picking](docs/CHART.md#pick-a-series-point-in-immediate-c) ·
  [Retained Chart drill-down](docs/CHART.md#activate-a-retained-series-point)
- **Styling and sizes.** Finish shared sizes, pointer and focus states, cursor
  options, icon overrides, rounding and shadows on applicable nested parts.
  Retained DataTable accepts the shared size scale for rows, headings and
  default text. Keyed selection and the top visible row survive size changes,
  including in the sparse indexed inbox. [DataTable sizes](docs/TABLE.md#set-the-retained-datatable-row-size)
  Retained Alert and Bubble now share one severity setter and use the same
  theme colors as their immediate C equivalents. The Reports workspace
  uses a success Alert for release checks.
  [Severity guide](docs/ALERT_BUBBLE_GUIDE.md#choose-severity-in-retained-c)
  The shared design size setter covers retained Icon and Spinner, including
  configured resources. A Spinner can change size while it continues
  rotating. [Shared size guide](docs/DESIGN_SIZES.md#retained-c-controls)
  Accordion and Collapsible use the same retained size setter. Collapsible
  and individual Accordion triggers accept the shared cursor setter.
  Both updates preserve expansion and its typed events.
  [Disclosure guide](docs/BRIDGE_COMPONENTS.md#resize-retained-disclosures)
  Retained C shares cursor overrides across Select, Combobox, Menu and
  DropdownButton triggers and individual Items. Slider and SliderModel use
  the same retained setting across their hit areas and captured drags.
  SliderModel supports independent copied shadows for the root, track, fill
  and each painted thumb face, including alongside Draw V2 gradient fills.
  [Slider shadows](docs/BRIDGE_PART_SHADOWS.md#slidermodel-track-fill-and-thumb-faces)
  Ordinary Slider supports the shared size scale and fits a definite width
  in immediate and retained C. Retained Notification fits the Slider into
  its slot. The controlled retained SliderModel and WASM preview scale
  the track and thumbs on both axes. Retained C can restore the model's
  custom size without replacing its values or configuration.
  [Slider sizing](docs/DESIGN_SIZES.md#size-an-ordinary-slider)
  Retained Input and Textarea use the shared cursor setter. An InputGroup
  sets the field and each Item action independently. Headless C verifies
  built-in cursor restoration, capture, disabled groups and responsive omission.
  Styled InputGroup addon Buttons share the theme's hover and press fills.
  Headless C exercises pointer and Space presses, disabled and loading
  actions, and unchanged activation on release. The WASM gallery check
  samples all three fills from the rendered canvas.
  [Editing cursors](docs/FORMS.md#set-cursors-for-the-field-and-actions)
  NumberInput applies the shared cursor setter to its field and both step
  buttons. DatePicker and DateTimePicker apply it to the trigger and Clear.
  The WASM previews expose the same options for both families.
  [Cursor guide](docs/INTERACTION.md#customize-a-control-cursor-in-c)
  DatePicker, DateTimePicker and popup ColorPicker share independent retained
  trigger and panel shadows. The ColorPicker preserves both styles across
  inline and popup modes. [Picker shadows](docs/BRIDGE_PART_SHADOWS.md#calendar-and-color-picker-shadows)
  Textarea, ordinary NumberInput, InputGroup and its Item actions share
  conditional ROOT shadows. Headless checks cover the full NumberInput
  frame, independent resetting and live omission inside Notifications.
  [Editing frame shadows](docs/BRIDGE_PART_SHADOWS.md#editing-frames-and-inline-actions)
  Rating and ButtonGroup accept the shared size and cursor setters.
  Rating sizes Clear with its marks. A grouped Button can override the
  group cursor. The WASM choice previews expose the Core cursor hook.
  [Shared sizes](docs/DESIGN_SIZES.md#retained-c-controls) ·
  [Grouped Buttons](docs/BUTTON_GROUP.md#share-segment-styles-in-retained-c) ·
  [Rating](docs/BRIDGE_COMPONENTS.md#configure-a-retained-rating-from-c)
  [Choice cursor guide](docs/CHOICE.md#set-cursors-on-triggers-and-items) ·
  [Slider cursor guide](docs/BRIDGE_SLIDER_MODEL.md#set-the-pointer-cursor)
- **Known regressions.** Test each changed immediate and retained C path and
  verify the reported regressions that fall within the API work. See
  [component gaps](#component-gaps-to-close).

**Implemented ≠ tested ≠ merged ≠ released ≠ deployed.** A gallery entry or green
feature test does not establish complete component parity.

## How to read this roadmap

- **Integrated:** accepted on the working integration branch; may be unreleased.
- **Test-only / drafted:** exploratory or worker changes, not supported production APIs.
- **Open checkbox:** acceptance or delivery is still required, even if a subset works.
- **Released / deployed:** verified published artifacts, tracked separately from source.

## Release wrap-up

Alpha.27 ships responsive retained workspaces and docless native starter builds.
Private Xvfb verified the native starter, relocated C libraries and installed
language packages. The gallery and GitHub serve the same starter archive.
The public Go proxy matched all 883 tested source files.
[Changelog](CHANGELOG.md#010-alpha27) · [Release evidence](docs/validation/alpha27-release.json)

Alpha.26 ships retained workspace resize, font selection and input fixes.
Private Xvfb verified the native starter, installed static C libraries and
language packages. The gallery and GitHub serve the same starter archive.
The public Go proxy matched all 878 tested source files.
[Changelog](CHANGELOG.md#010-alpha26) · [Release evidence](docs/validation/alpha26-release.json)

Alpha.25 ships responsive height for DataTable, TextView, Tree and
MessageScroller, plus reading-position fixes for TextView and MessageScroller.
The native starter, relocated C libraries, installed language packages and
live gallery passed. The public Go proxy matches all 868 source files.
[Changelog](CHANGELOG.md#010-alpha25) · [Release evidence](docs/validation/alpha25-release.json)

Alpha.24 ships responsive viewport heights, current-width disclosure and card
content, typography controls, and additional retained C composition and typed
events. All 11 release downloads match the staged assets. The public Go proxy
matches all 868 source files. [Release evidence](docs/validation/alpha24-release.json)

Alpha.23 improves retained layout during resize, TextView typography and
selection, Clipboard feedback, and browser and Linux accessibility. The release
and gallery downloads serve the same tested Linux native starter source archive. [Release evidence](docs/validation/alpha23-release.json)

Alpha.22 ships the redesigned developer website, responsive workspace reflow,
scoped typography, and retained C controls inside tables and dialogs. The
release and gallery downloads serve the same tested Linux native starter. [Release evidence](docs/validation/alpha22-release.json)

Alpha.21 ships virtualized Settings groups and per-state gradient fills for
Buttons in immediate C, retained C and the WASM gallery. Retained C can opt
into Draw V2 on SDL_Renderer or compose for a caller-owned software renderer.
The verified Linux native starter matches the gallery download.
[Release evidence](docs/validation/alpha21-release.json)

Alpha.20 ships variable Tree row heights, drop proposals and atomic retained C
subtree moves. It adds passive retained Tree rows, Command results and Settings
descriptions. The tested Linux native starter and published gallery use matching
source archives. [Release evidence](docs/validation/alpha20-release.json)

Alpha.19 ships retained C DataTable editing, Dock persistence and lazy Tree.
It expands typed picker and dismissal events and adds localized DatePicker,
Plot and Settings examples to the gallery. The Linux native starter and
five language consumers passed installed checks. The public gallery and
GitHub release serve the same starter.
[Release evidence](docs/validation/alpha19-release.json)

Alpha.18 ships focused blinking carets, common edit shortcuts and WASM
clipboard keyboard actions. Retained DataTable adds grouped headings and
passive region content in C. The gallery and optional Linux AT-SPI adapter
also expose targeted actions for DataTable, Tree and choice controls.
[Release evidence](docs/validation/alpha18-release.json)

Alpha.17 ships box-scoped text defaults in immediate and retained builders,
host-resolved Kbd labels, and Button focus treatments for immediate C,
joined Button groups and retained builders.
[Release evidence](docs/validation/alpha17-release.json)

Alpha.16 ships six-slot Dialog and AlertDialog in Styled Root, retained C and the
five language builders. It adds Popover placement, focus and right-click,
Notification actions and auto-hide, and Centered Fill Stepper.
[Release evidence](docs/validation/alpha16-release.json)

Alpha.15 ships responsive notification cards and Kbd styling, horizontal
VirtualList layouts, and Stepper label wrapping in retained C and five
language bindings. Immediate C Root reports scheduled notification repaints.
[Release evidence](docs/validation/alpha15-release.json)

Alpha.14 ships rotating Spinner with shared SVG artwork across retained C and
five language bindings, responsive Skeleton loading recipes, a solid Skeleton
color import in ThemeSet registry V2 and a photo Badge inbox in the gallery.
[Release evidence](docs/validation/alpha14-release.json)

Alpha.13 ships typed Kbd in retained C and five language bindings. Command
searches Unicode labels and keywords and preserves visible selection during
responsive row reflow. The gallery and release serve the same native starter.
[Release evidence](docs/validation/alpha13-release.json)

Alpha.12 ships content-sized Carousel slides on both axes, retained arrows
and markers, looping and application-owned navigation. Installed
bindings exercise navigation events. The release and gallery serve
the same native starter.
[Release evidence](docs/validation/alpha12-release.json)

Alpha.11 ships Accordion and Collapsible title states, retained Attachment
actions and slots, and viewport-relative Carousel slides. Installed examples
exercise the retained APIs in all five language builders. The release and
gallery serve the same native starter.
[Release evidence](docs/validation/alpha11-release.json)

Alpha.10 ships responsive Accordion and Collapsible sizing and paint,
the joined Accordion layout and styled headings and dividers. The installed
workspace preferences examples and starter match the qualified source.
[Release evidence](docs/validation/alpha10-release.json)

Alpha.9 ships configurable Radio indicators and controlled C selection, new
Rating marks, responsive Stepper Fill and retained VirtualList live rows. The
starter and installed examples passed against the same source revision.
[Release evidence](docs/validation/alpha9-release.json)

Alpha.8 ships Radio and RadioGroup motion, rich option content, tooltips and
signed Tab order. Installed language examples exercise all five bindings.
The public gallery and GitHub serve the same native starter. [Release evidence](docs/validation/alpha8-release.json)

Alpha.7 ships the Pagination, Notification, Attachment and Sidebar slices.
The native starter, installed language examples and public Go module were
verified against the release revision. [Release evidence](docs/validation/alpha7-release.json)

Alpha.6 shipped the ordered C TimeField with IME and accessible segment focus,
live-resize Input geometry, Textarea word navigation, Chart and Plot refinements,
and Carousel and Calendar fixes. The responsive native starter and language
packages match the validated source. [Release evidence](docs/validation/alpha6-release.json)

## Active work and acceptance gaps

Current implementation focuses on C layout and typography alongside remaining
component API gaps. A retained TitleBar and wrapped StatusBar reserve their
heights around a filling TextView on the resize frame. Headless C also covers
a nested header with a wrapping subtitle, inherited typography and preserved
document focus. [Window layout](docs/CHROME.md#place-a-titlebar-above-a-filling-document)
A retained Empty can fill its Column or share a Row with Retry. Its title
and description reserve their current wrapped height beside a document.
Headless C checks fixed, fitting and growing widths, footer alignment,
scoped type, card omission and preserved document focus.
[Empty layout](docs/EMPTY.md#fit-a-retained-empty-state-beside-workspace-content)

A Row of fixed-height previews reserves its tallest visible viewport before
sizing a filling document. Headless C covers preview Rows above and below the
document, mixed viewport types and collapse during resize.
[Preview row](docs/RESPONSIVE_LAYOUT.md#fit-a-preview-row-beside-a-filling-document)

Resizable respects consumed pointer input. A consumed
release ends the gesture at the last applied pane size. Every divider reports
its position and reachable limits
after panes redistribute. Immediate C dividers support direct assistive
value adjustment on the optional Linux AT-SPI path. The browser supports
keyboard resizing. Physical screen-reader acceptance remains open.
[Resizable guide](docs/RESIZABLE.md)
Resizable in a definite Column sizes the split and its nested pane content in
the current frame. Retained C Resizable fills the width and height allocated by
a Column or Row. Headless checks cover same-frame pane and divider geometry,
fixed and default heights, and drag cancellation while a split collapses.
A TextView inside a pane fills the space left after the title wraps. The
document, pinned footer and divider reflow together while dragging. Headless
C checks direct and grouped pane content, wheel input and preserved selection
and scroll through temporary omission.
[Same-frame split sizing](docs/RESIZABLE.md#fill-a-retained-workspace)
A single filling Resizable before a growing editor updates the split,
divider, direct or grouped document and status rows on the edit frame.
Headless C covers collapse and reopen, divider drag cancellation and
dismissal of an open child choice.
[Split above an editor](docs/RESIZABLE.md#resize-a-split-above-a-growing-editor)
A filling ordinary Row above a growing editor gives its supported child
viewports the final height on the edit frame. Headless C checks fixed and
shared widths, a nested document above pinned actions, state preservation
and stale input during collapse. A default-width DataTable or Tree can share
that frame's height with a growing TextView. Headless C checks scrollbar
appearance during resize and the Tree's focused reveal and selection.
Responsive pane groups with definite width
also resize in the edit frame in both orientations. Headless C exercises a
breakpoint crossing during an edit, pinned actions, preserved document and
choice state, and popup retirement when the group or a pane loses its height.
[Side-by-side panes](docs/RESPONSIVE_LAYOUT.md#fit-side-by-side-panes-above-a-growing-editor) ·
[Stacking workspace](docs/RESPONSIVE_LAYOUT.md#stack-a-filling-workspace-above-a-growing-editor)
Ordinary retained Columns now share the edit frame's height across supported
stacked viewports. Headless C checks a TextView and virtual inbox directly in
the page and inside a filling Column, including selection, mounted rows,
scrollbar bounds, the pinned footer and immediate collapse and reopening.
[Stacked viewports](docs/RESPONSIVE_LAYOUT.md#fit-stacked-panes-above-a-growing-editor)
Horizontal and two-axis Scrollable panes also fit the edit frame. Headless C
checks simultaneous scroll and edit input, both track bounds, keyboard focus,
ordered vertical Change notifications and a short viewport.
[Scrollable above an editor](docs/SCROLL.md#resize-a-reading-pane-when-an-editor-grows)
A horizontal VirtualList now fits timeline cards and the bottom scrollbar
on the edit frame, alone or stacked with a TextView. Headless C checks the
mounted item window, wheel and edit event order, hidden scrollbars, collapse
and reopening, and accessibility reveal.
[Timeline sizing](docs/VIRTUAL_LIST.md#fit-the-viewport-to-a-retained-pane)
Fixed- and default-width Scrollable panes use the same final-height pass,
including beside a growing document. An already collapsed Scrollable,
TextView or VirtualList can reopen on the same edit frame. Headless C checks
the restored clip and scrollbars, preserved offsets and editor focus.
[Reading panes above an editor](docs/SCROLL.md#resize-a-reading-pane-when-an-editor-grows)
A parent-sized vertical SliderModel now fits the edit frame alone or stacked
with a TextView. Headless C checks the track and thumb geometry, pinned footer,
omitted requests on collapse, cancellation on reopen and preservation of a
neighboring fader's accessibility proposals.
[Vertical fader](docs/BRIDGE_SLIDER_MODEL.md#fit-a-fader-above-a-growing-editor)
Retained Dock uses the edit frame's height for tabs and nested splits in
both directions. Headless C checks binary and n-ary pane placement, minimums,
drag and accessibility resize, toolbar popup dismissal, hidden input and
unchanged saved layouts through collapse and reopening.
[Dock above an editor](docs/DOCK.md#keep-a-dock-above-a-growing-editor)
Retained Scrollable and VirtualList can fill the workspace between fixed
toolbars and status bars. Headless C checks both Row and Column allocation,
same-frame nested text width, scrollbar geometry, a wheel Change during
resize, and preserved offsets when a collapsed pane returns.
[Scrolling workspace](docs/SCROLL.md#fill-the-height-of-a-retained-workspace)
Retained DataTable can fill the same workspace height. The body uses the space
left below grouped headings and above a summary footer. Headless checks cover
Row and Column allocation, fixed-body compatibility, preserved selection
and scroll, and revised indexed row requests after resize or collapse.
[Responsive inbox](docs/TABLE.md#fit-a-retained-datatable-to-a-responsive-pane)
Retained TextView can fill a reading pane alongside another document or
below a fixed heading. The Harbor example uses it beside a Sidebar. Headless
C checks wrapped text, scrollbars and selection through resize and omission.
[Responsive reading pane](docs/TEXT_VIEW.md#fill-the-viewport-below-a-page-header)
An opt-in Styled TextView keeps a visible line through consecutive width
and typography changes. The scrollable gallery uses it. Retained C offers the same policy
at a fixed height and can also preserve the pixel offset at any height.
The default anchors filling viewports. Tests cover the restored reading
position as root and allocated Columns collapse and reopen at a different
width, same-frame wheel input and explicit reveal precedence.
[Reading position](docs/TEXT_VIEW.md#keep-the-current-line-visible-as-text-reflows)
Retained Tree and MessageScroller also fill workspace height. A collapsed
Tree keeps its pending reveal and selection. The conversation keeps its
history and follows the latest message only when it was already following.
Mounted conversation rows reflow in the same frame at fixed and filling
heights after width or typography changes. Headless C checks the tail and
reading anchor, scrollbar geometry, focus and child event order.
[Tree guide](docs/TREE.md#fit-the-file-tree-to-its-pane) ·
[Conversation guide](docs/MESSAGE.md#fit-a-conversation-beside-a-reading-pane)
Retained Settings now sizes to the available workspace height in the same
frame. Its controls and popups leave a collapsed pane while values, page and
scroll survive. The runnable preferences example keeps its status row below
the scrolling pane. Immediate and retained Settings also fit their page viewport
and scrollbar below the current wrapped heading. Virtual pages keep their end
position as measurements arrive.
[Settings guide](docs/SETTINGS.md#fit-settings-to-a-parent-layout)
Styled C Form can fill a definite Column using its current width. Headless C
checks label and validation reflow in a padded nested Column and preserves the
edited draft when the Column collapses.
[Responsive Form guide](docs/FORMS.md#reflow-a-form-and-share-its-typography)
Fitted Attachment titles, descriptions and status text use scoped typography.
Headless C checks styled percentage and Retry widths and line heights.
[Fitted file metadata](docs/MEDIA.md#fit-file-names-and-descriptions)
Marker and Shimmer measure and paint with scoped typography. Their highlights
follow the current text box and keep its ancestor clips through resize.
A definite retained Row reserves either caption's width before wrapping a
filling document. A definite Column also accounts for the caption above or
below the document. Headless C checks both arrangements at consecutive widths
and after changing the caption's typography.
[Status captions beside a document](docs/STATUS_COMPONENTS.md#keep-a-status-caption-beside-a-growing-document)
Sidebar fits its body scrollbar between the current pinned header and footer.
Headless C checks overflow appearing and disappearing during a pinned height
change, with one submission per section and current scroll clamping.
[Sidebar guide](docs/SIDEBAR.md)
Bounded Tabs position a visible scrollbar against the current viewport on the
first frame and during resize in either orientation. Input uses the preceding
frame's hit map. [Bounded Tabs](docs/CHOICE.md#bounded-tab-scrolling)
StatusBar and TitleBar labels inherit box typography in immediate C, retained
C and the gallery. The status row follows the current bar allocation and wraps
at narrower widths. Scoped window titles clip to the title lane and keep the
native control slots in place. [Chrome typography](docs/CHROME.md#share-typography-with-window-and-status-chrome)
A retained StatusBar in a definite Column reserves its current wrapped height
when a viewport fills the remaining space. A content-sized footer can compose
the bar with a caption and padding while keeping the viewport anchored.
Headless C covers root and nested Columns, plain and scoped labels, empty and
multiline text, and preserved viewport focus during resize.
[StatusBar footer](docs/CHROME.md#use-a-statusbar-below-a-growing-viewport)
A retained Alert reserves its current wrapped height on either side of a
filling viewport, directly or inside a padded, content-sized Column. C checks
cover scoped type, narrow-to-wide resize, empty titles, unbreakable words and
viewport focus. The font integration compares tracked text measurements to
the drawn Alert.
[Alert layout](docs/ALERT_BUBBLE_GUIDE.md#keep-a-document-filling-the-space-beside-an-alert)
Dock shares the font scope across grouped tabs, built-in labels beside custom
titles and single-pane headers in immediate C. Retained C uses the scope in
its tab strip. A single-pane title shortens during resize and keeps its full
accessible name and Close control.
[Dock typography](docs/DOCK.md#share-typography-with-panel-titles)
DateTimePicker measures its caption, time row and preset height with the
inherited typography. Its popup fits those measurements and keeps time edits
and focus across a font change in immediate and retained C.
[DateTimePicker typography](docs/DATE_TIME_PICKER.md#share-typography-across-the-calendar-and-time-controls)
Fitted single-line text centers the face in its scoped line height.
Command result text keeps its baseline and its full-height gradient during
truncation. A Dock title stays vertically aligned when it shortens.
[Fitted Command labels](docs/COMMAND.md#fit-long-result-labels-and-headings)
Sheet ends a resize gesture when the current limits collapse. The saved
thickness returns when space and constraints allow it. Base and Styled C
cover mouse, touch and keyboard. Styled Sheet also supports direct value
adjustment through the optional Linux AT-SPI path. The WASM gallery projects
an HTML range for the same action. Headless Chromium verifies its accessible
value and DOM input. Physical screen-reader acceptance remains open.
[Sheet guide](docs/SURFACES.md#resize-a-sheet-with-assistive-technology)
The WASM gallery accepts direct numeric input for Slider semantics whose C
reducers opt into Set Value. Headless Chromium checks typed thumb proposals,
owner rejection, range crossing, and whole and half-step Rating behavior.
[Browser numeric input](docs/CORE_NUMERIC_ACCESSIBILITY.md#browser-gallery-transport)
Ordered C TimeField accepts direct segment values. Private Linux AT-SPI
edits the localized Styled field without moving focus and respects read-only
state. The same setter works on focused and passive segments in headless
Chromium through Linux AT-SPI. Gallery tests verify DOM routing, retired
controls and input ordering with IME. Other browser engines and physical
assistive testing remain open.
[Ordered TimeField values](docs/TIME_FIELD_LOCALIZED.md#set-an-ordered-segments-value)
Focused NumberInput now exposes its exact draft and selection. Private Linux
AT-SPI selects and replaces text in retained C and verifies a full-precision
scalar Change. Headless Chromium checks the NumberInput demo's DOM replacement,
selection and validation. Native SpinButton range editing and physical
screen-reader acceptance remain open.
[Accessible numeric drafts](docs/NUMERIC.md#read-and-edit-the-focused-draft-with-assistive-technology)
Focused C API, layout and typography regressions have dedicated coverage. The
complete comparison against the frozen component baseline stays deferred.

The website redesign introduces a C-first homepage, browsable guides,
self-hosted Geist fonts, updated share cards and a direct native starter download.
The homepage shows the Northstar C/WASM app with theme-aware desktop and mobile
captures and links to the live app and build guide. Headless Chromium verifies
all 78 gallery routes, navigation, search, clipboard, themes and the starter
download. The redesign is on `main`. The Pages checks led to a Rating fixture
that waits for the selected artwork, a Carousel fix for the last fractional
slide stop, and an Attachment fix that keeps stacked card actions in place
between frames. Public verification on revision `fe57f68dc` checked versioned
assets, 78 catalog entries, matching API headers and the native starter
archive. All five Chromium shards passed. A separate public browser test
opened all 78 gallery routes and checked the redesign's fonts, media, clipboard,
search, themes and responsive widths. The prior deployment's stylesheet and
WASM still match their published checksums at their original URLs.
The live Pages workflow now runs the same browser checks across five shards.
The gallery puts its shell, WASM, fonts, modules and JSON dependencies under one
content-keyed path because the Pages cache can ignore query strings. The Pages
verifier checks the published runtime against the build receipt. Deployments
carry the previous bundle for cached pages. Stable JSON export paths remain
available for direct access.
[Website verification](docs/validation/website-redesign-2026-12-02.md) ·
[Pages deployment](https://github.com/mattmezza/cui/actions/runs/47336016974) ·
[Live build metadata](https://matteo.merola.co/cui/build-info.json)

Retained C can allocate a sidebar and content pane from their minimum widths
and stack them without rebuilding the tree. The runnable workspace uses an
auto-growing Textarea in the content pane and keeps the same draft through
reflow. Ordinary Rows and Columns accept per-side padding and physical
alignment. Headless checks cover exact padded breakpoints, first-frame
TextView width and Dock fill inside a padded root.
[Responsive layout guide](docs/RESPONSIVE_LAYOUT.md#set-padding-and-alignment-in-retained-c)
Retained Dock shares the current width of a nested Row with a growing TextView.
A definite Column reserves space for fixed-height siblings and shares the
remaining height among growing panes. Nested workspace Rows pass that height
to their Dock in the resize frame. Headless C verifies split geometry, pointer
capture, collapse and reopen, unchanged saved layout, and per-axis settling
for an intrinsic header.
[Retained height allocation](docs/RESPONSIVE_LAYOUT.md#fill-the-height-between-a-toolbar-and-a-status-bar)
Retained Sidebar can fill the same workspace height as its Dock or page.
The Harbor example keeps account controls pinned while its navigation list
resizes and scrolls. Headless C checks the same-frame scrollbar range,
pinned clicks, selected route, and collapse and reopen.
[Sidebar workspace](docs/SIDEBAR.md#lay-out-an-account-rail-beside-the-main-pane)

Percentage-sized boxes now stop at zero when their parent's padding and
gaps use the available space. Headless C covers both axes, nested percentage
boxes and sibling positions during shrink and reopen. A growing TextView in
a padded row collapses in the resize frame, drops stale interaction and
keeps its selection for reopening. [Percentage sizing](docs/LAYOUT_GUIDE.md)

Styled Buttons, ButtonGroup segments and dialog actions use the enclosing
font family, weight, tracking and line height to measure and center their
labels. Explicit Button sizes keep precedence. Text changes preserve the
existing Click and Change sequence. [Button guide](docs/BUTTON.md#share-typography-with-the-surrounding-ui)
Ordinary retained ButtonGroups reserve their current caption widths and
shell padding beside a growing pane. Headless C covers direct placement, a
fitting tools Column, compact sizing under a scoped line height, and a
single Click while the group switches to a vertical stack.
[Joined actions beside a document](docs/BUTTON_GROUP.md#fit-joined-actions-beside-a-document)

Styled List, Select, Combobox and flat Menu use scoped typography for built-in
rows. The viewport and row height determine the popup row budget each frame.
Custom row bodies and explicit row heights keep their geometry.
Select and Menu triggers and multi-selection chips share the style. A retained
Select with explicit dimensions keeps its box and ellipsizes to the current width.
[Choice typography guide](docs/CHOICE.md#share-typography-with-built-in-option-labels)
Hierarchical menus use the scope for labels, headings and shortcuts.
Headless C checks submenu focus and one action while typography changes.
Retained Pagination fits the numeric labels of an open jump menu to its
current face, and the WASM DropdownButton verifies styled rows after opening.
[Nested menu typography](docs/CHOICE.md#share-typography-across-a-nested-menu)

Standalone Badge and Tag labels use the surrounding typography in immediate
and retained C. Named sizes keep control of text size and padding. The Badge
gallery shows both a scoped size and a named size with copyable usage.
[Badge label typography](docs/BADGE.md#share-the-surrounding-typography)

Layout and typography have started with the
[sibling-dependent Textarea reflow checkpoint](docs/design/TEXTAREA_SIBLING_REFLOW.md).
Styled C has an opt-in Textarea path for same-frame wrapping and height
when a later sibling determines the width. The gallery's wrapping side-by-side
Details preview exercises it. Native fixtures cover grow and shrink, paint,
scrolling, click-then-type ordering, preedit and copied display text.
Headless Chromium checks wrapping, auto-grow height and IME placement on
the first frame at each width, including when the Details pane stacks.
Retained C now applies the same reflow automatically to eligible growing
Textareas. Headless C covers a sibling changing width in both directions,
newly painted rows, caret projection and a single queued edit. Visible and
auto-hide overlays now resolve the track, thumb, hit bounds and accessible
range in the same frame. Headless C covers dragging during resize, keyboard
scrolling, overflow disappearing, and auto-hide idle and hover. The WASM
Details preview honors the scrollbar controls. Tall viewports now reflow
at the resolved width within the shared frame command budget. Headless C
covers a selected 50-row viewport with 128 commands and verifies the
following sibling, scroll position and IME anchor. With wrapping disabled,
plain rows reuse their measurements. The current frame updates horizontal
scrolling, the caret, and both overlays, including in retained C and the
WASM Details preview. Immediate C now resolves folded lines and atomic inline
tokens in that frame. The headless fixture verifies that the submitted
annotations survive a resize, and one edit detaches stale annotations and
notifies once.
[Textarea guide](docs/TEXTAREA.md#wrap-at-the-width-allocated-by-a-sibling)

Reusable typography tokens reject nonfinite cluster tracking. Native
headless checks exercise a tracked heading through wide, narrow and wide
layouts. The same token carries font family, weight and line height.
[Typography tokens](docs/TYPOGRAPHY_TOKENS.md#add-tracking-to-a-typography-role)
Core reuses each intact tracked line's measured width. When a line wraps,
one layout pass resolves its rows. The native test counts the contextual
queries and verifies clipped alignment and per-line gradient coordinates.
[Tracked line layout](docs/LETTER_SPACING.md#shaping-and-negative-values)

The Canvas gallery uses the enclosing paragraph's base direction for solid
and gradient text across soft wraps and U+2028. The Theme preview and
headless framebuffer checks cover Arabic, English and neutral punctuation.
Full contextual shaping and cluster tracking remain open in the browser.
[Theme typography](docs/TYPOGRAPHY.md#share-typography-with-a-box)

The Theme preview offers the site's bundled Geist and Geist Mono faces.
The gallery waits until each face is loaded before using it for measurement
or paint. Copyable C reflects the selected family, weight, size, italic and
paint mode. [Browser font preview](docs/TYPOGRAPHY.md#try-font-families-in-the-browser)
Noto Sans and its condensed instance compare the same variable face at widths
100 and 75. The preview loads the font on demand and uses the selected width
for both wrapping and solid or gradient paint. The C guide reproduces the
setup with two family IDs. The retained SDL workspace demonstrates switching
between the two widths while preserving an editable note. An isolated native
check exercises reflow and both Button activations.
[Condensed preview](docs/TYPOGRAPHY.md#use-a-regular-and-condensed-family-in-c)
[Native workspace](docs/TYPOGRAPHY.md#select-faces-and-formatting-in-retained-c)
Canvas paragraph reflow measures the full line before choosing to wrap, then
uses each emitted row's measured advance for placement and gradients. Headless
Chromium verifies centered Geist runs that measure narrower or wider than the
isolated graphemes. Core rechecks apparent soft-wrap overflows with a shaped
range. Geist keeps `AVAVAV` intact through a narrow-wide-narrow resize when
kerning makes it fit. Words that still exceed the width after moving to a new
row split at cluster boundaries. Native font and Chromium regressions verify
the additional break and right or center alignment as the pane resizes.
Break positions on measurement-only hosts remain
approximate.
[Wrapping and host measurement](docs/UNICODE_WRAP.md)
Explicit paragraphs now reuse their validated source and row byte ranges during
draw-list conversion. In the 768-row WASM workload, median `cui_end_frame` time
fell from 12.20 ms to 0.40 ms. The measurement excludes submission and paint.
[Wrapped paragraph measurements](docs/PERFORMANCE.md#wrapped-paragraph-draw-lists)
Separate labels also carry their frame-owned metadata through layout and paint.
Median `cui_end_frame` time for 768 labels fell from 1.00 ms to 0.30 ms in the
same headless WASM fixture. Native tests cover opacity, deferred paint order
and hidden text that still contributes to layout.
[Label measurements](docs/PERFORMANCE.md#many-separate-labels)

Box-scoped C typography now lets child boxes override individual style
fields. Ordinary and rich Labels and plain typed Kbd hints inherit family,
weight and line height. Native tests exercise nested resets, explicit text,
rich label colors and tracked glyph advances. Styled Textarea uses these
defaults for row layout, hit testing, selection, drawing and IME geometry,
including the sibling-dependent reflow facade. Headless C checks a click and
edit during a family and line-height change. Integrated single-line Input
uses the scope for measured and shaped hit testing, alignment, selection,
horizontal scroll, IME geometry and masked bullets. Command applies the same
scope to search, headings, result rows and its empty message. Single-line
Input Group shares the font across editor geometry and addons, with inferred
widths that fit a narrower row. NumberInput shares the scope across its value
and units. Headless checks verify centered text, tracking with a real font,
named sizes and one retained Change per increment.
NumberInput now fits a definite Column or an allocated retained Row share
while preserving the active draft. Step buttons resize with the text field.
Headless checks cover shrink, collapse, restored interaction, and one typed
Change per step. The Preferences example shows a quantity in a form that
switches to stacked labels.
[Responsive NumberInput](docs/NUMERIC.md#fit-numberinput-to-a-form-or-row)
[NumberInput typography](docs/NUMERIC.md#share-typography-with-a-quantity-field)
Extended styled Pagination uses scoped typography for navigation captions,
numbers and the counter. Headless checks exercise same-frame wrapping after
resize, centering, named and custom size precedence, and one typed page change
against the last visible geometry. Retained C uses the same styled path.
[Pagination typography](docs/NUMERIC.md#share-the-surrounding-typography)
Retained Pagination can wrap at the current width of a definite Column or
its share of a definite Row. Headless C covers first-frame layout, an input
batch during resize, clipping oversized captions and retiring a jump menu
when the pager's allocation reaches zero.
[Retained pager widths](docs/BRIDGE_COMPONENTS.md#fit-the-pager-to-the-current-pane)
Localized TimeField measures its cells and places its IME candidate anchor
using the surrounding typography. Headless C verifies scope changes during
ordinary and ordered composition, and retained C verifies that editing still
delivers one typed notification.
[TimeField typography](docs/TIME_FIELD_LOCALIZED.md#share-typography-with-a-schedule)

Retained C Rows and Columns can set these defaults field by field. SDL apps can register and replace owned font faces.
Private Xvfb verifies a face replacement and fresh measurements. Headless C
checks nested defaults and activation-driven reflow in the workspace example.
Retained C Labels can opt into per-line alignment, current-width wrapping and
clipping. Headless tests verify wrapping and sibling height changes in the
first frame after a resize, plus fixed-width clipping of unwrapped text.
Wrapped paragraphs keep their full row height in content-sized parents when
space is tight. Headless C verifies resize and clipping, and private SDL checks
verify reflow when a variable-font Label switches between regular and condensed.
Definite retained Columns reserve the wrapped height of ordinary and
paragraph Labels before sizing a filling workspace. Headless C verifies the
footer stays anchored on width and height changes, that fitting Labels keep
their geometry, and that the viewport collapses and returns. General
intrinsic sizing remains open.
[Retained Label layout](docs/LABEL.md#align-a-retained-label-at-its-allocated-width)
Retained single-line Input also reserves its current height above a filling
workspace. Headless C verifies font and size changes, explicit height, the
anchored footer and one ordinary Change while the field stays focused.
[Retained Input layout](docs/INPUT.md#configure-retained-input-in-c)
In definite retained Columns, auto-growing Textarea reserves its current
edited and wrapped height above a filling viewport. Headless C covers a
captioned group next to navigation, an editing Row with a fixed-width Input,
a fixed reference below the viewport and an anchored footer. A responsive
editor header reserves the taller pane side by side and both panes when
stacked. The test switches across the breakpoint during an edit, keeps the
footer anchored and delivers one Change while preserving focus.
[Retained Textarea reflow](docs/TEXTAREA.md#reflow-a-retained-textarea)
A retained Settings pane before the editor fits its page and navigation
when the edit takes more space. Headless C covers both stacked and splitter
layouts with ordinary and virtual groups, scrollbar geometry, pane collapse,
choice dismissal and selection recovery.
[Settings and a growing editor](docs/SETTINGS.md#keep-preferences-aligned-with-a-growing-notes-field)
Immediate C paragraphs and retained Labels offer word wrapping, explicit
line breaks only, or wrapping anywhere at grapheme or shaped-cluster
boundaries. The gallery compares word and cluster wrapping at the same
width. Focused fixtures cover line alignment, colored spans, glyph gradients,
blank rows and a following control moving on the first resized frame.
[Paragraph wrapping](docs/TEXT.md#choose-how-a-paragraph-wraps)
Immediate C paragraphs, typography tokens and retained C Labels now support
reading-edge alignment. Start and End stay on the correct edge across soft
wraps and change direction at hard paragraph boundaries. Headless Linux checks
Arabic, Hebrew and Latin text, including isolated spans. Chromium verifies
both logical edges in the mixed Arabic and English Theme preview.
[Text alignment](docs/TEXT_ALIGNMENT.md#align-to-the-reading-edge)
The retained workspace heading uses a copied linear glyph gradient.
Headless C verifies block and per-line anchoring at the resolved width,
including clipped text. The software Draw V2 fixture checks both colors within
one glyph and a return to solid ink. SDL exercises both draw-list versions.
[Retained Label gradient](docs/LABEL.md#paint-a-retained-heading-with-a-gradient)
Vertical line gradients use the full row height, including extra leading. Native
C checks automatic, integer and fractional heights across resize. The Theme
gallery previews and copies this setup with default and bundled faces.
[Gradient coordinates](docs/TEXT_GRADIENT.md#coordinates-and-interpolation)
Immediate C can paint an ellipsized heading with a gradient in the same frame
that a sibling constrains its width. The prefix and ellipsis share one color
field and keep the full semantic heading. The Theme gallery demonstrates both
the wrapping paragraph and the constrained heading. Sokol GLCORE supports
glyph gradients at uniform density, with Linux software OpenGL readback
covering 1×, 1.5× and 2×, clipping, blending, and rejection and recovery.
Solid, span-colored and gradient text use the same physical raster positions
and honor cluster letter spacing with native Bidi enabled. Software OpenGL
checks alpha coverage against the native raster at all three densities,
including positive and negative spacing and cache reuse. SDL_GPU uses native
cluster spacing with Bidi enabled. Its windowless test checks solid and
span-colored glyph placement and atlas coverage at 1×, 1.5× and 2×, including
rebuilds on density changes. SDL_GPU paints linear glyph gradients through the
same coverage atlas. Linux offscreen Vulkan readback checks both positive
tracking and the gradient against the native raster at those three densities.
The offscreen lifecycle fixture checks late-density-change recovery. Physical
window presentation and Canvas tracking remain open.
[Gradient heading](docs/TEXT_GRADIENT.md#fit-a-gradient-heading-beside-a-status-label)
Static retained Table cells and the built-in caption use the surrounding
typography. A named Table size still selects the cell font size. Headless
C verifies row growth, scoped faces and reset without changing column
widths or accessible row and column identity. Native apps can use a
condensed face registered under a separate family ID.
[Table typography](docs/TABLE.md#use-a-condensed-face-in-a-retained-table)
Static Tables can fit a definite-width retained Column on the first resize
frame, including a padded pane when the navigation stacks. Headless tests
cover shared tracks, spanning cell identity, overflow policy, and collapse.
[Responsive Table](docs/TABLE.md#fit-a-retained-table-to-a-responsive-pane)
Retained DataTable can also follow the pane width. Headless resize checks
cover pinned columns, scroll and keyed selection through stacking, row
anchor restoration on refresh, and grip retirement when the pane collapses.
[Responsive DataTable](docs/TABLE.md#fit-a-retained-datatable-to-a-responsive-pane)
Built-in DataTable labels now inherit typography in immediate and retained C.
Retained rows grow with the scoped line height and cell padding. Headless
tests cover preserved visible rows through type changes and keyed refresh,
along with caller-owned immediate geometry.
[DataTable typography](docs/TABLE.md#share-typography-with-a-datatable)
Built-in Tabs use scoped fonts and line height for measurement, truncation,
paint and scroll extents. Headless C checks named sizes, capped geometry and
positive and negative tracking with a real font. The WASM demo exposes this
scope and the copyable C example alongside its bounded strip.
[Tab strip typography](docs/CHOICE.md#share-typography-with-a-tab-strip)
DescriptionList wraps built-in labels and values with the pane's typography.
Default horizontal labels take half their allocated cell width, up to 120
logical pixels. Headless C verifies first-frame sizing beside a fixed sibling,
authored label widths, stable label identity, and intrinsic height on resize.
The responsive workspace includes retained project details.
[DescriptionList guide](docs/DESCRIPTION_LIST.md#fit-project-details-to-a-pane)
Retained DescriptionList also reserves its wrapped height beside a filling
viewport, including a definite Row with a sibling action. Headless C checks
both orders, scoped text, fixed and growing widths, and content changes.
[DescriptionList height](docs/DESCRIPTION_LIST.md#reserve-details-height-beside-a-filling-viewport)
Stepper titles, descriptions and status labels share box typography in
immediate and retained C. Centered and Wrapped Fill measure captions with that
scope at the current lane width. The WASM preview has a scoped serif example
with copyable C.
[Stepper typography](docs/STEPPER_NAVIGATION.md#share-typography-with-step-captions)
Settings wraps built-in content headings and plain descriptions with the
preferences pane's typography. Virtualized groups take their current layout
height and remeasure when the scope or font metrics change. Headless checks
cover the scroll anchor, named sizes and retained selection through resize.
[Settings typography](docs/SETTINGS.md#set-typography-for-the-preferences-pane)
Retained Settings uses the root Column's current inner width when set to fill,
and its positive width contributes to a definite Row. Headless C covers the
navigation breakpoint, same-frame TextView wrapping and stale option input
when a fill pane closes at zero width.
[Settings panel layout](docs/SETTINGS.md#fit-settings-to-a-parent-layout)
Tree can fit a definite column on the current frame. Built-in file names
use scoped typography and clip within their row while preserving the full
accessible name. Headless C covers shrink, collapse, restored selection
and explicit row heights. [Responsive file tree](docs/TREE.md#fit-the-file-tree-to-its-pane)
Sidebar applies scoped typography to navigation headings and expanded
items. Headless C verifies taller nested rows during resize, safe clipping
beside action controls and unchanged activation. Retained navigation updates
offscreen height estimates when the typography changes. The WASM Sidebar
includes a larger serif navigation preview.
[Sidebar typography](docs/SIDEBAR.md#set-typography-for-navigation-labels)
Toolbar commands and retained passive Items use scoped typography. The
default bar fits larger labels and hosted controls on the same frame.
Headless C checks named sizes, nested groups, centered controls and
activation during a typography change. The WASM preview verifies serif
command labels and functional Find inside the taller bar.
[Toolbar typography](docs/TOOLBAR.md#share-typography-with-an-editing-toolbar)
Styled and retained Plot axes use box typography for tick labels. Explicit
sizes and colors still take precedence. Headless C verifies measured
alignment, retained collision handling and stable data bounds across resize.
The WASM Plot offers larger monospace labels for its interactive shapes.
[Plot axis typography](docs/PLOT.md#set-typography-for-axis-labels)
Chart Cartesian captions and Bar value-end labels use scoped typography.
Automatic side gutters convert logical widths to raster pixels and keep
room for data at narrow widths. Headless C verifies scaled captions,
Horizontal Bar fitting, and retained activation against the previous gutter.
Chromium verifies the larger labels through resize and at 2× density.
Line, Area, vertical Bar and Candlestick reserve height for scoped category
captions. Native C checks top and bottom lanes on signed Bars, unscoped
raster equivalence for hidden or oversized captions, and touch activation
using the last painted geometry. Headless Chromium checks the scaled Bar
and Candlestick raster, captions and hover. Scoped Radar dimensions and
Line/Area legends fit the current chart bounds. Headless C covers ellipsis,
limited space and unchanged Radar raster data. The WASM Radar exposes the
larger labels and uses the same style for its interactive legend. Pie uses
the same measured placement for scoped captions and raster leader lines in
C and the WASM gallery. Headless checks verify ellipsis, crowded rows,
alignment at 1× and 2× and matching reveal. Vertical Bars reserve scoped
clearance for both signs without overlapping the category lane. Headless C
covers top and bottom alignment, the short-plot fallback, touch activation
against the last rendered frame, and the opt-in retained C flag. The WASM
gallery checks the value lane at desktop and mobile widths.
[Chart caption typography](docs/CHART.md#share-typography-with-chart-captions)
Retained Chart follows the current pane width up to 512 pixels, with optional
axis fitting and a reused raster allocation. Headless C covers first-frame
resize, the last presented hit geometry, collapse, touch and narrow Sankey
fallback. The C dashboard uses fill width for both charts.
[Responsive charts](docs/CHART.md#fit-a-retained-chart-to-its-pane)
Sankey inherits typography for built-in labels and values. Automatic margins
scale with the raster and leave room for intermediate labels above the graph.
Headless C verifies ellipsis, raw raster equivalence and touch activation across
a change in margins. Default labels also fit at 2× density. The gallery
offers larger Sankey labels during resize.
[Sankey label typography](docs/CHART.md#size-sankey-labels-and-their-margins-together)
Other compound fields and broader language authoring remain open.
[Retained typography](docs/TYPOGRAPHY.md#select-faces-and-formatting-in-retained-c)
[Scoped typography](docs/TYPOGRAPHY.md#share-typography-with-a-box) ·
[Textarea](docs/TEXTAREA.md#share-a-writing-style-with-the-containing-box) ·
[Input](docs/INPUT.md#use-the-boxs-typography) ·
[Input Group](docs/FORMS.md#share-typography-across-the-field-and-addons)

Styled and retained C TextView use the reading pane's typography for both
measurement and paint. Immediate and retained C can set a separate
monospace family for code. The gallery pairs a serif reading pane with Geist
Mono. Ordinary retained child Rows and Columns now accept fixed,
fit and grow dimensions. The retained workspace demonstrates a fill-width
TextView nested in a growing typography column. It wraps in the same
frame at a definite width and keeps selection and focus across the
stacking breakpoint. An immediate growing TextView omits paint, input and
semantics at a definite zero allocation, keeps its document and local
selection, and rewraps on the reopening frame.
Retained panes can use their current preferred width as a layout minimum.
Headless C checks exact-fit breakpoints after caption and typography changes,
one Button activation with focus retained during the transition, and safe
stacking for an unresolved pane. The workspace uses the policy on navigation.
[Content-based pane minimums](docs/RESPONSIVE_LAYOUT.md#fit-retained-panes-to-their-content)
Base, immediate and retained TextView also lay out Unicode line separators
as hard breaks. Headless C checks glyphs, hit testing, logical line selection
and copy. Chromium verifies the separated task rows in the plain-text gallery.
[TextView layout](docs/TEXT_VIEW.md#document-format-and-interaction)
An ordinary definite Row distributes its remaining width equally among growing
panes, Labels, TextViews, Settings, Charts, Commands, Forms, InputGroups,
Trees, DescriptionLists, Tables and DataTables beside fixed layout siblings and
fitting Labels, standard Buttons, standalone Badge and Tag labels, Checkbox,
Switch, Toggle and standalone Radio. Their current text, typography and sizes
determine their widths during submission.
Retained Toolbar now reserves its current label, Button, Clipboard and
fixed-width Input sizes before the neighboring TextView or Command wraps.
The runnable workspace toolbar copies the current guide. Headless checks
cover changed captions and styles, nested padding and one Click during resize.
[Toolbar layout](docs/TOOLBAR.md#fit-a-toolbar-beside-a-growing-pane)
Headless C checks resize and label changes, including fitting status columns
and fractional insets. It also verifies that a
wrapping summary beside a document reflows on the resize frame and moves
the controls below it.
Tests cover the space left by aligned and gradient fitting Labels when their
multiline text and font size change. A font-backed test checks natural width
and clipped no-wrap for tracked text. Selection survives collapse and restore. The runnable workspace uses an intrinsic Quick tips
column with a status Tag and a Checkbox that shows or hides review notes in the
document pane. Headless C also verifies reflow beside labeled controls and one
Toggle change during resize. Standalone Radio accounts for copied Base paint
dimensions and label metrics in the same step, including inside a fitting
Column. Headless C covers a Radio activation during that resize. Other
intrinsic controls and oversubscribed rows use the existing measurement
fallback.
Content-sized Kbd and Spinner contribute current widths in a definite
retained Row, including within a fitting Column. Headless checks cover
literal, styled and plain typed shortcuts, preset and named indicators,
and a reading pane reflowing in the resize frame. The workspace uses a
Tab hint in its Quick tips column. Growing keycaps still need a definite
parent width. [Responsive layout](docs/RESPONSIVE_LAYOUT.md)
Retained GroupBox fills a definite Column or Row share. Its growing
document reflows within theme padding on the resize frame. Headless C covers
nested insets, one activation during resize and omission at zero width. The
workspace uses a growing GroupBox around its guide.
[GroupBox layout](docs/CONTENT.md#give-a-groupbox-the-remaining-width)
In a definite Column, a GroupBox above or below a filling viewport reserves
its wrapped heading, children and theme spacing. The C fixture covers sized
and fitting cards, unbreakable text, scoped type, a growing Textarea, and
focus and event delivery during resize.
[GroupBox height](docs/CONTENT.md#reserve-groupbox-height-above-or-below-a-growing-pane)
Retained Form reserves its field heights beside a filling viewport in a
definite Column. The C fixture checks both orders, scoped wrapping, the
inline-to-stacked breakpoint, live editing and accessible label associations.
[Form height](docs/FORMS.md#reserve-form-height-beside-a-growing-viewport)
Checkbox, Switch, Toggle and standalone Radio also reserve their height in
that layout, directly in a Column, or grouped in a measured Row. Headless C
checks wrapped labels and a Switch change during resize, and compares
measured and submitted heights with a shaped font and letter spacing.
[Choice control height](docs/RESPONSIVE_LAYOUT.md#fit-choice-controls-above-or-below-a-viewport)
Standalone Badge, Tag, Kbd and Spinner contribute their current heights
to the same layout. The notification preferences sample sizes a live
delivery preview above its save-status Tag and Progress row. Its wide
and narrow checks exercise editing, size changes and footer placement.
[Status items and a filling viewport](docs/RESPONSIVE_LAYOUT.md#keep-status-items-beside-a-filling-viewport)
Retained Avatar, Icon and Image contribute their current heights beside a
filling viewport. Headless C checks a wrapping media header and footer on
the resize frame, a decoded image replacing its placeholder and custom SVG
constraints. The notification preferences example uses the Avatar and
wrapping Label in its header.
[Media header](docs/RESPONSIVE_LAYOUT.md#fit-a-media-header-beside-a-filling-viewport)
Retained Select, Combobox, Menu and DropdownButton reserve their trigger
heights beside a filling viewport. Headless C covers open and close during
resize, a single Select change, and typography and explicit Combobox sizing.
The preferences example applies a selected digest format to the live preview.
[Popup controls](docs/RESPONSIVE_LAYOUT.md#fit-popup-controls-beside-a-filling-viewport)
Combobox queries use the scoped Input font for text, caret and pointer
placement in immediate and retained C. Named sizes retain their font size,
and natural queries reserve the larger line before a retained viewport
gets its height. Headless C and the WASM gallery cover query editing with
these metrics. [Choice typography](docs/CHOICE.md#share-typography-with-built-in-option-labels)
Standalone retained Button, Clipboard and linear Progress reserve their
current height in a definite Column with a filling viewport. Headless C
checks both child orders, size changes, and activation during resize. The
workspace share example uses this layout for its copy action.
[Standalone actions](docs/RESPONSIVE_LAYOUT.md#use-standalone-actions-beside-a-filling-viewport)
Retained Accordion and Collapsible apply configured fill widths inside a
definite Row or Column, including joined and clipped cards. Headless C
checks open-panel reflow, a Button activation during resize, zero-width
omission with expansion preserved and fixed widths beside a growing sibling.
[Disclosure layout](docs/BRIDGE_COMPONENTS.md#fit-open-disclosure-panels-to-the-current-width)
The same fixture reproduces a duplicate TextView box ID during resize with
two documents. TextView derives rendered parts from the mount and mixed
source keys. Link activation and selection regressions still pass.
[Side-by-side TextViews](docs/TEXT_VIEW.md#compare-a-draft-with-a-fixed-reference)
Ordinary Select, Menu, DropdownButton and Combobox triggers now reserve their
widths before a growing document wraps. The workspace uses a Select to update
the project Table status. Headless C checks exact text layout widths
after resize and selection, including a fitting tools column and trigger focus
return. [Choice layout](docs/CHOICE.md#place-a-choice-beside-a-growing-document)
DropdownButton uses scoped typography for its action label and built-in
adornments. Headless C checks centered labels, named sizes and current-frame
width beside a document. The WASM gallery shows serif labels and verifies the
independent click targets with pointer and touch.
[Split-button typography](docs/CHOICE.md#share-typography-across-the-split-action)
Linear Progress fills a definite Column or Row share and accepts explicit
width and height. Headless C verifies same-frame resize, zero allocations and
animated fill geometry. The Preferences app uses it beside a fixed status lane.
[Progress sizing](docs/PROGRESS.md#fit-a-retained-progress-bar-to-its-pane)
Definite retained Rows measure the fixed and default widths of Input,
Textarea and InputGroup before dividing space among growing children.
The workspace puts a draft title with inline Reset beside a growing
Textarea. Headless C checks a Textarea and TextView reflowing on the same
frame when a later Input gets wider. It also checks following controls,
focus, draft preservation and one Change for an edit during resize.
[Editing row guide](docs/RESPONSIVE_LAYOUT.md#reflow-an-editing-row)
Auto-width retained NumberInput also reserves its current width beside
growing siblings. Headless C verifies a reading pane reflowing on the same
step during resize and a named-size change, with the focused draft preserved.
[Quantity layout](docs/NUMERIC.md#fit-numberinput-to-a-form-or-row)
OtpInput also reserves its cell and group widths before a neighboring
document wraps. Headless C checks size and code length changes and one
edit during resize. The gallery uses the same measurement to fit grouped
fields with compact spacing.
[Verification code layout](docs/OTP.md#place-a-verification-code-beside-a-document)
Rating reserves its mark strip and optional Clear button. Headless C verifies
document reflow and one keyboard Clear during resize, with focus returning to
the strip. [Rating layout](docs/NUMERIC.md#rating)
Stepper Fill can share the rest of a definite Row or reserve a fixed width.
Headless C verifies centered lane and document wrapping, one typed selection
during resize and silent omission at zero width.
[Stepper layout](docs/STEPPER_NAVIGATION.md#share-a-retained-row-with-a-stepper)
VirtualList can share a definite Row in either orientation. Headless C covers
same-step document reflow, anchor preservation during simultaneous resize and
row edits, keyboard scrolling and scrollbar drag retirement on collapse.
[VirtualList layout](docs/VIRTUAL_LIST.md#fit-the-viewport-to-a-retained-pane)
Retained Scrollable reserves its fixed width or shares the current width with
other growers in a definite Row. Headless C verifies immediate document and
viewport reflow on resize, inner scrollbar gutters, two-axis scroll and drag
retirement on collapse. [Scrollable layout](docs/SCROLL.md#fit-a-retained-viewport-to-the-current-width)
Immediate C Scrollable can resolve its definite Column width before mounting
content. Headless C covers precise scroll and typed event delivery during
resize, and the WASM gallery checks viewport and scrollbar geometry.
[Immediate Scrollable](docs/SCROLL.md#fit-an-immediate-c-viewport-to-its-column)
Fixed and default TextView widths are reserved before a growing document
wraps in the same retained Row. Headless C verifies changes to the reference
width and its padded Column, resize during a selection drag, and preservation
of the selection after the collapsed pane reopens.
[Document comparison](docs/TEXT_VIEW.md#compare-a-draft-with-a-fixed-reference)
The retained Clipboard trigger also reserves its current design size beside a
growing document. Headless C covers a padded tools column and pointer
activation during a simultaneous size change.
[Clipboard layout](docs/CLIPBOARD.md#copy-a-workspace-link-in-retained-c)
Rows also reserve the default and explicit widths of ordinary Slider, the
fixed horizontal SliderModel length, and the vertical SliderModel's width.
Headless C covers direct and nested layouts and one keyboard Change during
resize while a neighboring document wraps at its current width.
A horizontal parent-fill SliderModel can also share the remaining width with
a growing document. Headless C checks same-frame wrapping and expiry of a
drag receipt when the slider collapses. [Slider layout](docs/BRIDGE_SLIDER_MODEL.md#share-width-with-another-pane)
Definite Columns reserve caption, track and padding for Slider, marks and
padding for Rating, and the height of fixed SliderModel controls. A vertical
parent-fill SliderModel shares height with a filling document. Headless C
checks size and typography changes, resize during keyboard input, and
receipt expiry and cancellation when the fader collapses.
[Vertical numeric controls](docs/RESPONSIVE_LAYOUT.md#fit-sliders-and-ratings-beside-a-filling-viewport)
Fixed Chart, Table, DataTable, Tree, Form and DescriptionList widths also
participate in definite Rows. Headless C checks the width used to wrap the
document on the first frame and during resize, including Table grid overflow
and Chart and DataTable placeholders when their data arrives.
[Data view widths](docs/RESPONSIVE_LAYOUT.md#fill-the-remaining-width-beside-a-fixed-pane)
Retained Rows also reserve Avatar, Icon and Image widths. Headless C checks
same-frame document reflow on resize, including a fitting Column, a named
Avatar size, new image pixels and scoped or constrained SVG sizing.
[Retained row layout](docs/RESPONSIVE_LAYOUT.md#fill-the-remaining-width-beside-a-fixed-pane)
Floating surfaces leave retained pane widths, gaps and stacking breakpoints
unchanged. Headless C checks Textarea reflow while a Tooltip opens, responsive
pane capacity and Dialog footer wrapping.
[Responsive overlays](docs/RESPONSIVE_LAYOUT.md#stack-retained-panes-when-they-no-longer-fit)
Retained Attachment cards reserve their actual width beside a growing document,
including a padded fitting Column, custom action-slot width and Remove overhang.
Headless C checks the first narrow frame and one typed Open during resize.
[Attachment layout](docs/MEDIA.md#place-a-file-card-beside-a-growing-document)
Inline and palette ColorPicker widths also participate in Rows and fitting
Columns. Both modes reserve height above or below a filling document in a
definite Column. Headless C checks wrapping, a single color change during
resize, and a steady trigger footprint during popup open and dismissal.
[ColorPicker layout](docs/COLOR_PICKER_POPUP.md#place-a-colorpicker-beside-a-document)
A retained Sidebar reserves its current expanded or collapsed width in an
ordinary Row and inside a fitting Column. Headless C verifies same-frame
document wrapping and retained route focus and selection during resize.
[Sidebar rail layout](docs/SIDEBAR.md#lay-out-an-account-rail-beside-the-main-pane)
The retained Calendar grid, DatePicker and DateTimePicker reserve their
widths before adjacent text wraps. Cleanable pickers hold room for the
conditional Clear button in ordinary Rows and fitting Columns. Headless C
covers long Clear labels, inherited font changes, and one typed clear action
during resize. It also covers numeric date entry and Calendar selection.
Calendar, DatePicker and DateTimePicker also reserve their in-flow height
beside a filling viewport. Headless C covers Calendar day, month and year
transitions above and below the viewport during resize, with one typed date
change. Picker checks cover localized and civil triggers, Clear, wrapped
numeric validation, and a stable trigger footprint when the popup opens.
[Vertical Calendar and picker layout](docs/CALENDAR_PRESENTATION.md#place-date-controls-beside-a-filling-viewport)
[Schedule layout](docs/CALENDAR_PRESENTATION.md#reserve-room-beside-a-reading-pane)
Definite retained Rows and Columns fit default and localized TimeField
beside a growing document. Headless C checks default and localized segments
with scoped fonts and line height, a padded tools Column, locale and
precision changes, and a keyboard edit that changes the localized label
height while preserving focus and emitting one Change through its queue.
[TimeField layout](docs/TIME_FIELD_LOCALIZED.md#place-a-timefield-beside-a-growing-document)
Definite retained Columns reserve the current height of Wrapped Fill and
Centered Fill Stepper captions and OtpInput cells, including controls in
auto-height Rows. Headless C covers each orientation, an Error caption,
omitted empty steppers, a fixed Fill height, one selection and one input
Change during resize.
[Verification layout](docs/RESPONSIVE_LAYOUT.md#fit-verification-steps-and-a-code-field-beside-a-viewport)
The workspace puts a Table beside wrapping project details. Headless C
covers InputGroup resize and collapse with independent submission and addon
activation.
[InputGroup sizing](docs/FORMS.md#fit-a-retained-inputgroup-to-a-pane)
Headless C
also verifies Form label stacking with focus retained and DataTable pins,
horizontal scroll and keyed selection through resize. A zero-width
DataTable ends an active column drag.
[Shared row sizing](docs/RESPONSIVE_LAYOUT.md#fill-the-remaining-width-beside-a-fixed-pane)
[Retained reading pane](docs/TEXT_VIEW.md#fill-a-retained-reading-pane)
TextView resolves pointer selection using the previously painted document when
width, typography or a table's horizontal viewport changes. Selection and
background highlights preserve the painted text runs and their kerning.
Wrapping and hit testing keep visible graphemes intact within a formatting
span. Words with inline face changes move together when wrapped. Headless C
covers Markdown and HTML at several widths, including grapheme breaks for
overlong words. Headless C also covers combining marks, flags, joined emoji and round-trip
double-click and Shift+Arrow selection.
Links containing text and inline images use one accessible focus stop per
visual line. Headless C covers wrapping and activation in Markdown and
HTML. Chromium covers the accessible name and activation from the gallery
image.
Headless C also checks word selection and its highlight on the first reflowed frame.
A standalone or shared drag keeps its starting glyph across pane movement and
reflow, including when it moves outside the origin's vertical scroll viewport.
Headless C verifies cross-view release during resize, copied text and stale
gesture cancellation after collapse or source replacement. Native TextView
uses scoped letter spacing for wrapping, layout and paint. Shaped hit cells
cover mixed directions within a painted span. Directional drags between
prose blocks use logical UTF-8 edges, including a pointer in a line gutter.
Headless C checks forward and reverse Arabic and Latin drags, selection and
copy of intervening blocks, and the existing spatial selection across table
cells. Real-font pointer drags between stacked TextViews also use logical
endpoints, in either direction, and preserve copy order through intervening
panes. Headless C covers the highlights, disabled participants and a gutter
endpoint. Shared directional affinity in ambiguous or side-by-side panes
still uses the spatial band. Tests also cover holding the pointer across
inline styles and reflow during resize.
Tests also cover monospace code, negative tracking and reflow that splits a
ligature. Native syntax colors and streaming fades retain
one shaped run per eligible visual span. Headless C verifies identical glyph
coverage under syntax colors, fade across an appended word, and reduced motion.
Wrapped native spans retain their paragraph direction when the contextual
shape fits the reserved advance. Headless C verifies native cell positions
and selection paint on a wrapped Arabic and numeric paragraph, direction
reset at a hard break, and syntax-color pixels at a soft break. A long
paragraph in a narrow pane falls back to isolated lines when repeated
shaping would exceed the per-layout input budget.
Compatible inline formatting spans share paragraph direction and visual
ordering in native TextView. Headless C checks an Arabic and bold numeric
line before and after wrapping, including paint, logical hits and
selection between two visually reordered number groups. Interleaved spans
split into visual fragments and keep their original byte order for selection.
Native tests cover paint and hits for these fragments, link activation on both
sides of an intervening non-link span, and per-span fallback for a combining
cluster crossing a style boundary. The bilingual TextView example uses
the shaped WASM provider for letter spacing and contextual wrapped lines.
Chromium checks measured body and code runs, reflow, Arabic word selection
and copied UTF-8 text. Cross-style shaping and default Canvas tracking and
span shaping remain open.
[TextView selection](docs/TEXT_VIEW.md#document-format-and-interaction)
The WASM Theme preview exposes line height and all three paragraph wrap modes.
Headless Chromium checks line-height and wrap changes on mobile, and gradient
pixels and copied C on mobile and desktop. Canvas bounds gradient masks to the
viewport and active clips for long unwrapped lines.
[Typography preview](docs/TYPOGRAPHY.md)
TextView shares a baseline across body and code fonts when the host supplies
exact line baselines. Headless native tests cover FreeType fallback, and
Chromium checks body and inline Geist Mono layout against Canvas metrics.
List markers and passive task boxes follow the first text line when an inline
image makes that line taller. Headless C also covers resizing the image onto
a later line. The WASM gallery demonstrates the numbered item.
[TextView typography](docs/TEXT_VIEW.md)
C TextView and its retained setter reparse the same source at runtime without
replacing the document. Headless C covers keeping a Markdown or plain-text
selection by its source range, clearing HTML selection, and capacity rollback.
The retained setter repaints on demand.
[Runtime TextView format](docs/TEXT_VIEW.md#switch-format-while-the-view-is-open)
A sized retained Settings pane with a live Select now fits in a composed
Dialog Body. Headless C verifies popup dismissal and focus restoration.
Attached pane wrappers follow their parent's solved height in the same frame
without contributing to the scroll range.
[Settings in a dialog](docs/SETTINGS.md#mount-settings-in-a-dialog)
The named Body in a retained Dialog or AlertDialog can place panes side by
side and stack them at their combined minimum width. Headless C verifies
same-frame text wrapping, stable focus and selection, one Button activation
while resizing, fixed Footer placement and opener focus restoration.
The native preferences example uses the same policy.
[Responsive dialog Body](docs/DIALOG_COMPOSITION.md#stack-body-panes-when-the-dialog-narrows)
Custom Command results use zero available width in the current frame when
padding fills a definite column. Headless C verifies collapse and restore
without selection or confirmation events.
Retained Command Header, Footer and Empty support responsive panes at the
palette's current inner width. Headless C covers nested layout, wrapping,
single keyboard activation during resize and clicking an Empty action after
stacking. An authored Empty height reserves room up to the result viewport cap.
[Responsive Command slots](docs/COMMAND.md#stack-palette-controls-at-narrow-widths)
Unresolved intrinsic widths still use follow-up measurement. In Command,
a width change can change which virtual rows call the application's synchronous
measure and content callbacks. Same-frame layout for those rows needs a
submission-time width or an explicit prepared-row contract.
[Reading pane example](docs/TEXT_VIEW.md#apply-typography-to-a-reading-pane)

Immediate and retained C Message use scoped typography for built-in text.
Bubbles measure the painted face. At a narrower supplied width the body wraps
and the footer moves in the same frame. The WASM example verifies the larger
serif style with the existing action footer.
Retained Message and MessageScroller also fill a definite Column or share a
definite Row with a TextView. Headless C verifies same-frame text and Footer
reflow, one Footer action during resize and silent collapse during an active
Button or scrollbar gesture. The runnable conversation fills the current
window width. [Conversation layout](docs/MESSAGE.md#fit-a-conversation-beside-a-reading-pane)

Notification titles and messages inherit the current box typography in
immediate C. Retained cards restore the scope from their logical ancestors
and accept per-card overrides. Responsive cards wrap at the current
width. The Reports example uses the same setter. Window resize updates
the card and slot width on the current frame, preserving any expansion
or collapse already in progress. Native and WASM regressions exercise
resizing with motion enabled.
[Notification typography](docs/NOTIFICATION_COMPOSITION.md#set-the-cards-typography-in-retained-c)

Alert and Bubble share scoped typography for their built-in text, including
Alert in a retained Notification Body. Severity still supplies the foreground.
Headless C verifies wrapping during resize and reaction pills after a line
height change. The WASM previews offer larger type.
[Status typography](docs/ALERT_BUBBLE_GUIDE.md#share-typography-with-status-messages)
Composed Tooltip uses the containing box's typography to measure and paint
its literal text and shortcut. Headless C checks a scope change while open,
vertical centering and stacking at a narrower width. The WASM preview offers
the larger type alongside the shortcut and copyable C.
[Tooltip typography](docs/CONTENT.md#share-typography-with-the-tooltip)
Plain Tooltip also fits and centers wrapped rows with scoped font settings
in immediate and retained C. Headless bridge checks override and reset,
current-width reflow, the original trigger description and one queued close.
The WASM gallery checks centered rows with larger type.
[Retained Tooltip typography](docs/CONTENT.md#fit-centered-text-on-a-retained-tooltip)
Empty uses scoped typography in plain and composed C. Composed text aligns
per wrapped line, including in the WASM larger-type preview. Retained Empty
reserves its current width before the surrounding Row reflows.
[Empty typography](docs/EMPTY.md#share-typography-with-an-empty-state)
GroupBox titles inherit scoped typography and foreground in immediate and
retained C. A definite retained Row reserves a fixed or measurable GroupBox
before reflowing an adjacent TextView. Headless C exercises resize with a
focused Publish button and one activation. The WASM GroupBox preview
includes larger type. [GroupBox layout](docs/CONTENT.md#fit-a-groupbox-beside-a-growing-pane)

Composed Dialog and AlertDialog use scoped typography for fallback Title
and Description in Base, Styled and retained C. Built-in copy clears the
Close button. Headless C and the WASM gallery exercise wrapped text, current
panel height and Footer position during resize. Authored slots control their
own placements.
[Composed dialog typography](docs/DIALOG_COMPOSITION.md#share-typography-with-a-composed-dialog)
Retained Footer ButtonGroups can wrap beside fitting labels and standalone
Buttons on the resize frame and stack as space runs out. Headless C verifies the current
width, inherited font size, focus and typed action delivery across reflow.
[Responsive Footer example](docs/DIALOG_COMPOSITION.md#join-named-footer-actions-in-a-buttongroup)

Command fits built-in single-line results and group headings at their
current widths. An ellipsis leaves room beside a result's shortcut and
preserves the full name for search and accessibility.
[Palette typography](docs/COMMAND.md#fit-long-result-labels-and-headings)

Immediate and retained C Form use scoped typography for built-in labels, help
and validation. Immediate and retained C can switch between horizontal and
stacked labels from the current container width. Headless retained checks
cover exact breakpoints, help wrapping, and focus, edits and semantics
through resizing. The WASM gallery demonstrates the immediate C layouts
with larger type.
[Responsive form example](docs/FORMS.md#reflow-a-form-and-share-its-typography)
[Retained preferences](docs/FORMS.md#fit-a-retained-form-to-its-pane)

Standalone calendars and DatePicker calendar panels use scoped typography for
their grid and headings. Long locale labels fit their lanes, and the date
targets retain their size and names. The WASM previews expose the same scope
and show the corresponding C usage.
[Calendar typography](docs/CALENDAR_PRESENTATION.md#share-typography-with-a-calendar-or-picker-popup)

Styled Sheet and the simpler Styled surfaces use box typography for built-in
titles and descriptions. Sheet reflows at the current width, keeps Close
clear of the title, and keeps the fixed footer pinned in the WASM gallery.
Retained C verifies the inherited text and queued Close.
[Sheet heading guide](docs/SURFACES.md#reflow-a-sheet-heading-with-scoped-typography)

Built-in Checkbox, Switch, Toggle and Radio labels now use the containing
box's typography in immediate and retained C. RadioGroup descriptions
follow the same scope. Named sizes still set label size and indicators keep
their dimensions. A text-only Toggle grows to fit a wrapped label.
[Choice typography](docs/CONTROLS.md#share-typography-across-choice-controls)

Accordion and Collapsible use the containing box's typography for default
titles in immediate and retained C. A larger line height grows the default
row and keeps the chevron centered through resizing. Named sizes and
explicit heading styles keep precedence. The WASM gallery includes the
inherited typography preview.
[Disclosure typography](docs/DISCLOSURE.md#share-typography-with-the-surrounding-pane)

C and retained C support nine named weights from Thin to Black. Native face
selection uses the exact style for layout and raster, and the WASM Theme
gallery measures and paints with the matching CSS weight. Immediate native C
and retained SDL C can register fixed variable-font instances using numeric
weight, width and other supported axes. Headless checks cover advance changes,
ink changes, a retained Label reflowing after replacement, and an older text
layout keeping its instance. C can select a collection face or named
instance, and the optional Linux Fontconfig provider resolves installed
families. Native C can now register several weight instances from one file
or embedded font in a single call, with shared axes such as `wdth`. Headless
tests cover layout reflow and preserving the prior family on failure.
Per-draw axes and macOS and Windows family discovery remain open.
[Weight guide](docs/TYPOGRAPHY.md#choose-a-font-weight) · [Variable fonts](docs/TYPOGRAPHY.md#register-a-variable-font-once-per-style)

InputGroup and NumberInput now reserve their current heights beside a
filling viewport in a definite-height retained Column. Headless C verifies
that occupied addon rows and taller line heights keep the footer in place
during resize. Editing the group and stepping the NumberInput each deliver
one ordinary Change.
[Workspace layout](docs/RESPONSIVE_LAYOUT.md#fill-the-height-between-a-toolbar-and-a-status-bar)

A retained Toolbar can reserve its current height before or after a
filling viewport. Headless C verifies the preset bar, multiline captions,
tall Inputs, Clipboard and NumberInput. Resizing keeps the footer in place
and preserves focus and Click or Change delivery.
[Toolbar layout](docs/TOOLBAR.md#fit-a-toolbar-above-a-growing-viewport)

| Work | Landed evidence / next requirement |
| --- | --- |
| Nested surface focus | A focused TextView clears selection on Escape, then a fresh Escape reaches its Dialog. Headless C verifies same-batch keys, shared selection, descendant link focus and typed close with trigger restoration. [TextView guide](docs/TEXT_VIEW.md#escape-inside-a-surface) |
| Nested surface teardown | Private-display C verifies that closing a retained Dialog, Sheet or Popover retires child modals, preserves their values and leaves focus restoration to the parent. The workspace preferences example confirms before discarding a draft. [Retained C guide](docs/DIALOG_COMPOSITION.md#close-a-hierarchy-of-retained-surfaces) |
| Sheet input policy | Immediate Base, Styled and retained C trap keyboard focus while allowing outside pointer activation. The strict build and 37 private-Xvfb checks cover routing, wheel and touch overlap, completed close and the runnable example. Styled Root verifies placement and nested-modal focus. Headless Chromium verifies the gallery's mouse, touch, keyboard and accessibility activation. Physical input acceptance remains open. [C guide](docs/SURFACES.md#keep-keyboard-focus-in-an-inspector) |
| Sheet focus reveal | Base, Styled and retained C bring newly keyboard-focused or accessibility-focused Body controls into view with each measured Sheet policy. Headless checks cover fixed heading and footer, nested viewport ownership and manual scrolling after focus. Chromium verifies focused settings in the same WASM preview. Physical assistive technology and focus during simultaneous reflow remain open. [C guide](docs/SURFACES.md#reveal-focus-in-a-scrolling-sheet) |
| Root Sheet replacement | Styled C can swap a mounted Sheet from the next application-content pass. Private-Xvfb fixtures cover held input, close completion, reused child IDs and focus return. The WASM Root View switches between two inspectors with individual state. Physical accessibility remains open. [C guide](docs/ROOT.md#replace-a-mounted-sheet) |
| Notification intervals | Headless C covers Range in Body, Single in Actions, first-frame horizontal sizing, vertical fixed lengths, keyboard and accessibility proposals, and touch capture. Closing while dragging expires old receipts, and reopening preserves the confirmed value. The runnable trim preview applies a new endpoint inside a card. [C guide](docs/NOTIFICATION_COMPOSITION.md#edit-an-interval-in-retained-c) | Language builder composition and physical input acceptance remain open. |
| Notification dates | Retained C keeps localized DatePicker and DateTimePicker in the card and their calendars clear of Close and optional Clear. Headless checks cover touch, keyboard date and time changes, outside focus, accessible range presets, and stale text during omission and exit. Reports updates a review date. The Appointment example edits civil time from the Actions slot. Language builder coverage and physical accessibility remain open. [C guide](docs/NOTIFICATION_COMPOSITION.md#schedule-a-review-in-retained-c) |
| Notification palettes | Retained C supports inline ColorPicker and nonmodal palettes in the card. Headless checks cover narrow placement, outside touch with focus preserved, trigger toggle, accessible swatch confirmation and stale hex input on omission or exit. The Appearance example confirms a hex color from Actions. Language slot acceptance and popup authoring remain open. [C guide](docs/NOTIFICATION_COMPOSITION.md#choose-an-accent-in-retained-c) |
| DataTable interactions | Immediate C and the WASM gallery support exact cell and header actions, with focus independent of selection and sorting. Retained C and all five language bindings can capture ordered selection, sort, cell invocation and context requests. Each language binding supports a typed poll and after-step callback. Private X11 AT-SPI checks verify input evidence and native selection state. Retained C and all five language bindings support column resizing, reordering and typed observations. The runnable inboxes preserve applied widths and order through keyed sorting. Retained C and all five language bindings can freeze the first displayed columns while the rest scroll. Headless binding checks cover the boundary and keyed refresh. The composed gallery keeps group headings visible while the Name column is pinned. [Column pinning](docs/BRIDGE_COMPONENTS.md#pin-retained-datatable-columns-in-c) Retained C and all five language bindings support configurable multi-selection and exact set snapshots. Private X11 AT-SPI verifies the C provider. Private X11 also verifies polite native sort announcements, heading descriptions and no replay on window reactivation. Retained C adds numbered sticky row headers with stable-key activation, context, Row-mode selection and private X11 AT-SPI Click coverage. Python, JavaScript, TypeScript, Go and Rust support the same layout, copied records and callbacks. Retained C and all five bindings can show a busy status and pause paging during loads. [Loading state](docs/BRIDGE_COMPONENTS.md#show-a-retained-datatable-loading-state) Retained C and all five language builders support passive cell and column heading content with stable addresses and virtualization. Retained C also supports display-span groups and passive row headings, group headings and status regions. Retained C supports a Button at a keyed body cell with its own focus and activation, copied input evidence, and continued table scrolling. Headless tests verify that fully clipped actions leave focus and accessibility order. Keyed cells can also mount a Checkbox, Switch or Toggle with its own Boolean change notification and a live address query. The C inbox includes a watch switch and a workflow status Input that saves on Enter. Headless Input checks cover draft ownership, clipping and stale IME after suspension. A retained C Select also edits checked workflow values in a keyed cell through the ordinary selection queue and closes when clipped or suspended. [Select cell](docs/BRIDGE_COMPONENTS.md#choose-a-value-in-a-keyed-datatable-cell) Private Linux AT-SPI verifies the cell Checkbox's exposed role, Click action and checked state. Language wrappers, broader interactive composition and physical screen-reader checks remain open. [Boolean cell controls](docs/BRIDGE_COMPONENTS.md#put-a-boolean-control-in-a-keyed-datatable-cell) [Cell Buttons](docs/BRIDGE_COMPONENTS.md#add-a-button-to-a-keyed-datatable-cell-in-c) [Cell content](docs/BRIDGE_COMPONENTS.md#compose-retained-datatable-cells-and-headings-in-c) [Python row headers](docs/BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md#enable-datatable-row-headers) · [JS/TS row headers](docs/BRIDGE_VALUE_NOTIFICATIONS_JS.md#enable-datatable-row-headers) · [Go row headers](docs/BRIDGE_VALUE_NOTIFICATIONS_GO.md#enable-datatable-row-headers) · [Rust row headers](docs/BRIDGE_VALUE_NOTIFICATIONS_RUST.md#enable-datatable-row-headers) · [C row headers](docs/BRIDGE_COMPONENTS.md#enable-retained-datatable-row-headers-in-c) [Native sort announcements](docs/NATIVE_ACCESSIBILITY.md#datatable-sort-announcements) [Python multi-selection](docs/BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md#select-and-archive-several-datatable-rows) · [JavaScript and TypeScript multi-selection](docs/BRIDGE_VALUE_NOTIFICATIONS_JS.md#select-and-archive-several-datatable-rows) · [Go multi-selection](docs/BRIDGE_VALUE_NOTIFICATIONS_GO.md#select-and-archive-several-datatable-rows) · [Rust multi-selection](docs/BRIDGE_VALUE_NOTIFICATIONS_RUST.md#select-and-archive-several-datatable-rows) · [C multi-selection](docs/BRIDGE_COMPONENTS.md#select-multiple-retained-datatable-rows-or-cells-in-c) · [Column geometry](docs/BRIDGE_COMPONENTS.md#resize-and-reorder-retained-datatable-columns-in-c) [C example](docs/BRIDGE_COMPONENTS.md#observe-each-datatable-interaction-in-c) · [Python example](docs/BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md#handle-datatable-interactions) · [JS/TS example](docs/BRIDGE_VALUE_NOTIFICATIONS_JS.md#handle-datatable-interactions) · [Go example](docs/BRIDGE_VALUE_NOTIFICATIONS_GO.md#handle-datatable-interactions) · [Rust example](docs/BRIDGE_VALUE_NOTIFICATIONS_RUST.md#handle-datatable-interactions) |
| Retained Tree events | All five language bindings dispatch typed selection, branch expansion and row invocation on the shared queue, with legacy fallback and runnable document previews. Base and styled Tree separate accessibility focus, row invocation and branch expansion. Chromium verifies the gallery mirror, and private X11 AT-SPI verifies typed retained selection and invocation through the optional SDL provider. Physical accessibility acceptance remains open. [Tree actions](docs/TREE_EVENTS.md#targeted-accessibility-actions) |
| Dialog and scrolling | Six-slot C composition, intrinsic first-open sizing, long-body scrolling with a fixed Footer and idle quiescence pass focused native checks and the full headless browser gate (`f728908e` artifact). New headless regressions cover held mouse/touch/Space and stale accessibility activation on reopen. Alpha.5 deploys the focused C and gallery behavior. Alpha.16 ships Styled Root mounting and named retained slots in C and all five language builders. Table touch-drop is integrated. Native window-service lifecycle remains open. |
| Text editing | Working source supports default Ctrl/Command+A, word navigation, Home/End, Command-arrow boundaries and Shift selection. ComboBox and Command preserve text boundary shortcuts alongside list navigation. Retained C and five language bindings provide exact per-field overrides on standard editors and typed Input/InputGroup Submit. Headless C and Chromium cover standard navigation. Headless C covers compound key routing and retained overrides. Physical macOS keyboard and accessibility acceptance remain open. [Keyboard guide](docs/INPUT.md) · [Submit guide](docs/INPUT_SUBMIT.md) |
| TimeField | Localized examples pass headlessly from the alpha.5 Python wheel, npm tarball, Go module and Rust crate. Working source covers ordered IME in C, injected SDL3 and Chromium. The repaired SDL3 fixture and portable tests verify that a delayed commit is discarded when an arrow key changes the selected segment after preedit clears. Chromium AX and private Linux AT-SPI tests verify the committed time, segment values and delegated focus. The native C field and Chromium gallery support direct Set Value through Linux AT-SPI. Other browser engines, physical IME and screen-reader checks, and interactive native binding examples remain open. [C contract](docs/TIME_FIELD_LOCALIZED.md) · [Binding evidence](docs/binding-coverage.json) |
| SDL rendering | V1 baseline and pure source-range design are recorded. Private preflight source passed initial focused checks, including 216 frozen-validator comparisons; private extraction is integrated as `16827ec9`. Its exact-limit boundary fixtures and frozen-validator comparison now pass three combined headless checks (0.16 seconds); broader rendering regressions remain open. Compile-only native/WASM guard measurements now preserve all 37 existing offsets and alignment; native object cost is +8 bytes, WASM +0. SDL V2 is now integrated (`e05071c1`): strict root build and three focused private-Xvfb tests pass, including actual software BGRA transfer, failure/reentry/restoration checks and the legacy ABI. Initial capability-query failures are retained; native format/limit handling was corrected. The C SDL_Renderer V2 route shipped in alpha.4. Broader renderer and platform acceptance remain open. SDL_Renderer software acceptance does not establish SDL_GPU, Sokol or hardware support. |
| Icon and Badge | Alpha.4 includes the C bridge SVG resource API. Working source adds retained Icon and Badge in C, Python, JavaScript, TypeScript, Go and Rust. Current and older providers are covered. Python and Node examples passed from offline-installed packages and in hidden SDL. The installed Go example passed headlessly and the source example in hidden SDL. Rust passed seven retained CTest groups, including source-built and shared libraries, hidden SDL, and actual alpha.4, pre-resource and incomplete Badge providers. The inbox passed in an independent offline project using the packaged Rust crate and its bundled C source. The retained builders ship in alpha.5. See the [Python](docs/PYTHON_ICON_BADGE.md), [Node](docs/NODE_ICON_BADGE.md), [Go](docs/GO_ICON_BADGE.md) and [Rust](docs/RUST_ICON_BADGE.md) inboxes. |
| Skeleton | Alpha.4 ships the owned palette and responsive C presentation. Alpha.5 adds responsive builders for Python, JavaScript, TypeScript, Go and Rust. Working source shows profile, article-list and table-row loading transitions with app-owned sizing and downloadable C source. The opt-in C ThemeSet registry v2 imports a dedicated solid Skeleton color, including transparent paint and secondary fallback. ThemeSet gradients and foreign import APIs remain open. [Presentation guide](docs/SKELETON_RESPONSIVE.md) · [Registry guide](docs/THEME_REGISTRY_GUIDE.md#import-a-dedicated-skeleton-color) · [Bridge guide](docs/BRIDGE_SKELETON.md) |
| Retained Sidebar | Retained C supports expanded and compact pinned regions, SVG Item artwork, and nested navigation with independent route selection and typed caret changes. Headless checks cover repeated changes, input and omission, scrolling bounds, capacity and selection after removal. The workspace example exercises nested routes and account Menus with a local sign-in state. Pinned Menus can open in either rail mode and use the ordinary typed command record without changing the selected route. Expanded slots accept Input, Select and Combobox with ordinary typed notifications. The runnable workspace uses a searchable picker in its header. Headless C verifies the independent body scroll, popup focus return and stale IME suppression on collapse. [Workspace picker](docs/SIDEBAR.md#add-a-workspace-picker-or-search-box) Retained C can configure the Sidebar scrollbar per instance. Immediate and retained C support targeted row activation. Chromium verifies action and focus paths. Private X11 AT-SPI verifies disclosure, row activation, and independent focus and selection in the expanded retained rail. AT-SPI reads both expansion states on branch rows and carets. Disabled descendants omit Enabled and Sensitive. Physical screen-reader checks remain open. [Retained Sidebar guide](docs/SIDEBAR.md#pin-a-header-and-account-footer-in-retained-c) · [Native evidence and limits](docs/NATIVE_ACCESSIBILITY.md#sidebar-actions) |
| Native starter | Working source switches from a pinned Sidebar to a compact Sheet below MD. Private X11 checks verify intermediate rendering and focused page input across six widths. Headless checks cover navigation focus handoff, pinned account controls, clipped links, held mouse/touch and unsaved edits. Short Settings pages scroll by wheel, touch and form focus. Current-frame reveal keeps a focused Projects tab visible during a simultaneous width/height shrink and preserves manual scrolling afterward. Projects has a resizable list/detail pair and bounded tabs, verified with 48 private-X11 presentations across six widths and headless interaction tests. The extracted alpha.5 starter passes installed checks. Physical drag and other hosts remain open. See the [starter guide](docs/NATIVE_APP_STARTER.md) and [Linux evidence](docs/LINUX_LIVE_RESIZE.md). |
| Typed Slider | C/Python/JS/TS/Go/Rust authoring is integrated with focused checks. Rust current/legacy, 43 old/provider, four compile-fail and matching default-static checks pass. Go and Rust examples can open SDL windows and have clean-install headless checks for accepted ranges, rejected vertical ranges and a single thumb. Minimum-compiler acceptance for these example modes remains open. Python/JS/TS/Go copied-wire evidence checks passed focused acceptance. Alpha.4 contains the typed model and bridge subsets. The opt-in Linux C adapter passes native AT-SPI Set Value and mailbox checks. Retained C copies [presets and custom palettes](docs/SLIDER_PALETTE.md#use-a-palette-on-a-retained-slider). Headless software verifies Aurora Light's gradient, disabled thumb omission and acceptance of a receipt issued before a palette edit. The broader inactive-field matrix, palette wrappers, foreign host opt-in, other OS adapters and physical screen-reader acceptance remain open. |
| Backgrounds, shadows and text | Public C software V2 query/render is integrated with 20 focused headless/freshness checks; released in alpha.4. Shared CPU helpers passed focused acceptance (including a corrected include-order fixture); owned-frame extraction (integrated; 24 headless checks and actual WASM layout compilation pass), SDL integration is now covered by focused checks; the other three adapters and foreign authoring APIs remain open. V2 transforms/owned text support up to 64×; the existing scaled-font API retains its separate 16× limit. |
| Validation | Alpha.19 passed hosted CI, native callbacks, all three browser shards, clean installed packages and isolated native starter checks. GitHub, Pages and the Go proxy were checked after publication. [Release evidence](docs/validation/alpha19-release.json) |

**Resource rule:** reuse existing build directories, serialize heavy builds, and keep automated windows off the desktop. Remove only confirmed disposable artifacts; preserve source and independently landed work.

**Maintainer/external gates:** package-registry ownership/authentication and actual
macOS/Windows/GPU/assistive-technology acceptance need their own evidence. They do
not block source work that can be validated headlessly on Linux.

## Beta exit criteria

The first beta requires evidence for the C API, Linux native support and the
WASM gallery.

1. **Components.** Keep all 78 entries and resolve or document known behavior and demo regressions in the first-beta scope.
2. **Usable C APIs.** Document and test consistent events, responsive layout, styling and typography.
3. **Accessibility and input.** Verify semantics, keyboard, touch, IME and assistive technology on the supported Linux and browser paths.
4. **Reliable Linux host.** Verify window, renderer and media behavior. Label the remaining hardware and platform checks.
5. **Reproducible delivery.** Validate the exact source and publish matching library, native starter and website artifacts, with reproducible C examples and concise human and agent docs.

Full macOS and Windows acceptance, complete foreign-language API coverage and
registry publication can follow the first beta. Published binding and platform
subsets keep their compatibility checks and documented limitations.

## Implementation priorities

1. **C component APIs.** Finish consistent typed interactions and compound
   styling in immediate and retained C. Qualify new contracts with C examples and
   tests, and carry their binding expansion into the later binding milestone.
   Immediate C Tree supports passive row composition after the existing typed
   observers run. The WASM file explorer adds folder and file icons and secondary
   labels while preserving row selection and typeahead. Opt-in typed context
   requests support right-click, Menu and Shift+F10. The gallery offers a
   File actions button for touch and assistive technology. Base and Styled C
   can now expand unloaded folders and publish a busy state while the owner
   loads children. The gallery loads the docs branch on demand, then touch
   users can pan the overflowing viewport. Retained C can opt into queued row context
   requests, and its file-actions example opens a dialog for the requested
   Item. Retained C can also append loaded children while preserving existing
   handles. Base, Styled and retained C can filter loaded labels while preserving
   source keys and stored expansion. The gallery and retained file explorer each
   have a Filter files field. Base and Styled C support keyed multi-selection,
   and the gallery shows row checkboxes and the selected count.
   [Multi-selection](docs/TREE.md#select-multiple-rows)
   Retained C also owns a multiple-selection set and queues each applied
   membership change. Private X11 AT-SPI verifies that an accessible Click
   adds a second member. [Retained file picker](docs/TREE.md#select-files-in-a-retained-c-tree)
   Immediate and retained C can reveal a loaded row with scroll alignment
   and optional ancestor expansion. The gallery loads and centers a file
   while preserving selection and the current filter.
   [Reveal a row](docs/TREE.md#reveal-a-row-by-key) · [Retained C](docs/TREE.md#reveal-a-retained-c-item)
   Retained C Tree Items can show a file icon, type badge or other passive
   content. Selection, branch toggles and actions still belong to the Item.
   The file explorer opens its context actions from the type badge.
   [Retained row guide](docs/TREE.md#compose-a-retained-c-tree-row)
   Retained C can move a whole subtree before, after or into another Item
   while preserving handles, selection and expansion. The file explorer
   uses it for Move to Archive. [Subtree moves](docs/TREE.md#move-a-retained-c-subtree)
   Immediate single- and multiple-selection C now propose typed mouse, pen
   and opt-in touch drops. The gallery's Reorder files mode keeps selection by key and offers
   Move up and Move down through the same owner operation.
   [Drop requests](docs/TREE_EVENTS.md#request-a-drop-on-a-tree-row)
   Retained C also queues drop proposals with Item handles and placement for
   both selection modes. Its file explorer uses the same operation for a
   drop and Move to Archive. [Retained drop requests](docs/BRIDGE_VALUE_NOTIFICATIONS.md#retained-tree-drop-requests)
   Drag edge scrolling in immediate and retained C reaches offscreen rows
   without dropping capture when the source scrolls out of view.
   Retained C can atomically move selected subtrees within one Tree or transfer
   them to a second Tree while preserving Item handles. The file picker uses
   the same operation for a drag into Archive and a keyboard-accessible action.
   The WASM gallery can reorder a selection by drag or through Move selection to end.
   [Batch moves](docs/TREE.md#move-selected-subtrees-together-in-retained-c) ·
   [Retained transfers](docs/TREE.md#drag-between-retained-c-trees)
   Base, Styled and retained C now support explicit mixed row heights.
   The WASM File details example exercises multiline rows and keyed reveal.
   [Row heights](docs/TREE.md#give-individual-rows-more-room)
   Automatic measurement, immediate cross-model gestures and wider language
   coverage remain open.
   [File Tree](docs/TREE.md#compose-a-file-tree-row) · [Context requests](docs/TREE_EVENTS.md#request-row-context-actions)
   · [Retained context requests](docs/BRIDGE_VALUE_NOTIFICATIONS.md#retained-tree-context-requests)
   · [Lazy loading in C](docs/TREE.md#load-children-on-demand) · [Retained C](docs/TREE.md#load-a-retained-c-folder) · [Filtering](docs/TREE.md#filter-file-names) · [Retained Input example](docs/TREE.md#filter-a-retained-tree-from-an-input)
   Retained C Sheet supports all four edges, explicit thickness, dismissal
   policy and motion. Headless checks verify drag resizing, disabled resizing,
   reduced motion and one Close after exit. [Drawer guide](docs/SURFACES.md#configure-a-retained-sheet-in-c)
   Immediate and retained C can style the Sheet panel and backdrop. The
   gallery demonstrates an accent panel with a shadow and a clear backdrop.
   [Sheet styling](docs/SURFACES.md#style-a-sheet-panel-and-backdrop)
   Retained C can mount reusable actions in a fixed Footer Row. The body
   scrolls independently, and Apply queues its own Click. Exit motion blocks
   further activation before the completed Close.
   [Fixed Sheet actions](docs/SURFACES.md#keep-sheet-actions-visible-while-the-body-scrolls)
   Retained C can intercept built-in Sheet dismissal with typed proposals and
   schedule an explicit close result. The drawer demonstrates guarded drafts.
   [Sheet dismissal](docs/SURFACES.md#keep-a-draft-open-on-a-dismissal-request)
   C Sheets can reserve per-edge viewport space for custom window chrome.
   Resize limits follow the inset area and the backdrop still covers the
   viewport. [Viewport insets](docs/SURFACES.md#reserve-space-for-window-chrome)
   The optional C inspector keeps the workspace active, including during
   panel exit. The WASM gallery previews the mode.
   [Nonmodal inspector](docs/SURFACES.md#keep-the-workspace-active-behind-an-inspector)
   Immediate and retained C can compose a fixed header with ordinary child
   events. The gallery exercises Reset while keeping the named Sheet open.
   [Sheet header](docs/SURFACES.md#compose-a-fixed-sheet-header)
   Styled C Root mounts a composed Sheet and reserves notification space
   around its visible bounds during window resize and motion.
   [Root Sheet](docs/ROOT.md#mount-a-composed-sheet)
   Retained C Popover can queue optional dismissal requests and leave the panel
   open while an owner decides. An explicit close still reports completion
   through the existing lifecycle. The runnable account panel guards a draft.
   [Popover dismissal](docs/POPOVER_ANCHORS.md#guard-dismissal-in-retained-c)
   Immediate C Resizable reports copied per-input movement and commits in Base
   and Styled. The nested WASM preview shows independent divider feedback.
   [Resizable events](docs/RESIZABLE.md#observe-divider-changes-and-commits)
   Immediate C Carousel observes each applied selection, including navigation
   from its built-in accessibility controls. The gallery reports the source.
   [Carousel events](docs/CAROUSEL.md#observe-selection-changes-in-c)
   C Notification reports admitted card, action and Close activations through
   Styled and Root, plus exact completed-close IDs and causes. Base reports
   recognized system responses. Retained C reports typed card and Close-control
   activations and distinguishes timeout from explicit closure. OS delivery
   remains host-owned.
   [Notification events](docs/STATUS_COMPONENTS.md#observe-activations-in-c)
   Immediate C TextView observes links with input evidence and clears cancelled
   secondary presses. The gallery demonstrates all four activation routes.
   [TextView events](docs/TEXT_VIEW.md#observe-link-activations)
   Questionnaire already has a persistent C observer with frozen answer and
   submission payloads. Input origin remains unknown at the Base callback.
   [Questionnaire observer](docs/QUESTIONNAIRE_OBSERVER.md)
   Retained C also reports typed navigation, answer, completion and submission
   through the existing queue. The language builders still receive legacy JSON.
   [Retained Questionnaire events](docs/QUESTIONNAIRE.md#read-typed-events-in-retained-c)
   Joined Button groups have typed changes in
   all five bindings. Immediate C and the WASM gallery support shared Button
   paint phases for joined segments. Retained C copies the same phases for
   standalone Buttons, joined children and named Dialog/Notification actions.
   All five language builders expose the same copied phases.
   [Retained Button paint](docs/BUTTON_STYLES.md#configure-copied-paint-in-retained-c)
   Standalone and joined immediate C Buttons support solid and gradient state
   fills in Draw V2 frames. Software and the interactive Button gallery have
   headless pixel checks. Retained C can compose and present Draw V2 through
   SDL_Renderer or submit a frame to an application-owned software target.
   Retained Buttons, joined segments and named Dialog and Notification actions
   support the same fill phases. General Canvas Draw V2 support and language
   bindings for these fills remain open. [Retained Draw V2](docs/BRIDGE_DRAW_V2.md)
   [Button backgrounds](docs/BUTTON_STYLES.md#set-backgrounds-for-button-states)
   Retained C can set a cursor on Button, Checkbox, Switch, Toggle, Radio
   and the MessageScroller jump Button. The same setter covers joined Buttons,
   RadioGroup items, choice triggers and Items, including keyed DataTable controls.
   The matching WASM previews exercise per-control cursor overrides.
   [Cursor guide](docs/INTERACTION.md#customize-a-control-cursor-in-c)
   Typed Dialog Footer actions are in C and all five
   bindings. C and all five bindings report known built-in dismissal causes on
   existing CLOSE records. All five language bindings dispatch both typed
   events to optional builder handlers.
   [Dialog callbacks](docs/DIALOG_COMPOSITION.md#use-typed-callbacks-in-python)
   Retained C Dialog and AlertDialog now copy panel and slot refinements and
   expose a conditional POPUP shadow target. The runnable settings example
   exercises open, save and the queued close outcome.
   [Modal appearance](docs/DIALOG_COMPOSITION.md#style-the-panel-and-slots-in-retained-c)
   Immediate C pairs DatePicker with localized single-date or range entry.
   Enter validates the complete range before updating either endpoint. The
   gallery shows both compositions and their copyable C usage. Retained entry
   and DateTime ranges remain open.
   [Typed dates and ranges](docs/DATE_LOCALE_YEAR.md#let-users-type-a-date)
   Immediate C and the WASM gallery expose the ColorPicker palette and hex
   popup with scoped keyboard, pointer and accessibility actions. The optional
   HSLA tab applies live channel batches with float precision and color ramps.
   Retained C reuses the popup with copied swatches, byte-exact RGBA and
   separate queued Change, Lifecycle and Commit. The appearance preferences
   example exercises native authoring and headless confirmation.
   Immediate and retained C navigate the swatch grid with arrows and Home/End,
   reveal focus in a short panel and confirm with Enter or Space. Native
   screen sampling and broader theme and validation parity remain open.
   [ColorPicker popup](docs/COLOR_PICKER_POPUP.md#add-a-palette-popup-in-retained-c)
   Retained C and all five bindings can poll for Menu and DropdownButton Item
   activations on the existing queue. All five builders also offer typed
   callbacks with legacy Change fallback.
   [Menu callbacks](docs/BRIDGE_VALUE_NOTIFICATIONS.md#menu-and-dropdownbutton-command-activations)
   Retained C and all five bindings can read their supported typed categories in one stream.
   Retained C and all five language bindings expose typed date, time and RGBA
   changes for Calendar, DatePicker, default TimeField and ColorPicker.
   All five language builders dispatch these notifications through typed
   owner handlers. Retained C uses the shared typed poll. Configured localized
   TimeField keeps its separate queue.
   [Picker callbacks](docs/design/RETAINED_PICKER_CALLBACKS.md)
   Retained C and all five language bindings can poll for applied Checkbox,
   Switch and Toggle values. All five language builders also dispatch these
   changes to optional typed owner handlers.
   [Boolean callbacks](docs/design/RETAINED_BOOLEAN_CALLBACKS.md)
   All five language builders dispatch typed applied values for Slider,
   NumberInput, Rating and Pagination. Retained C uses the shared typed poll.
   [Scalar callbacks](docs/design/RETAINED_SCALAR_CALLBACKS.md)
   Retained C and all five language bindings distinguish Command query
   edits, selection and Item confirmation with available input evidence.
   All five language builders also dispatch typed changes and confirmations
   through separate optional handlers. Retained C uses manual polling.
   [Command callbacks](docs/design/RETAINED_COMMAND_CALLBACKS.md)
   A retained C regression verifies independent row bounds and pointer
   confirmation for two Command palettes in one view. Working source adds
   [grouped, fill-width Command palettes](docs/COMMAND.md#group-a-retained-c-command-palette)
   in retained C, with a runnable workspace example. Retained results can
   show a subtitle and a format badge while the Item keeps its accessible
   name, search matching and typed activation. [Custom results](docs/COMMAND.md#compose-a-retained-command-result)
   Foreign builders still author flat palettes.
   Retained C and all five language bindings expose typed Tree selection
   and expansion and can opt into typed Tree row invocation. Existing Item
   Click delivery uses the same queue.
   Retained C and all five language bindings can opt into per-Enter Submit
   for Input and InputGroup. Retained C also offers password Input and
   InputGroup with redacted Change and Submit. Wrappers and Settings password
   defaults remain open.
   [Input submits](docs/INPUT_SUBMIT.md) · [Password fields](docs/INPUT.md#mask-a-retained-c-password-field)
   All five language builders support typed plain-text Change for Input,
   Textarea, Editor and InputGroup. Retained C uses manual TEXT polling.
   [Python release draft](docs/BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md#handle-applied-text-changes) ·
   [JavaScript and TypeScript release drafts](docs/BRIDGE_VALUE_NOTIFICATIONS_JS.md#handle-applied-text-changes) ·
   [Go release draft](docs/BRIDGE_VALUE_NOTIFICATIONS_GO.md#handle-applied-text-changes) ·
   [Rust release draft](docs/BRIDGE_VALUE_NOTIFICATIONS_RUST.md#handle-applied-text-changes)
   RadioGroup, Tabs, Select, List and Stepper have typed manual polling.
   All five language builders also support typed owner callbacks after step.
   Retained C Settings can mount checked Select fields with typed changes and
   reset to the original option. [Preferences example](docs/SETTINGS.md#add-a-dropdown-to-retained-settings)
   List, Select and styled Combobox accept focus and activation on an enabled
   option through the C accessibility action path. Flat and hierarchical
   menus target the requested row, and both DropdownButton Link controls accept
   activation. The WASM mirror forwards these actions. A private Linux X11
   AT-SPI client verifies Select, flat Menu and both DropdownButton Link
   controls. Tabs supports exact activation and focus-only navigation. Headless
   Chromium verifies offscreen reveal, and Linux AT-SPI verifies manual
   activation. Retained C adds opt-in typed reorder requests with keydown or
   pointer evidence and a move operation that preserves Item identity. The Tabs
   gallery demonstrates pointer and keyboard reordering in the standard and
   both bounded modes and provides copyable immediate C. The keyboard path
   carries its own evidence in Base, Styled and retained C. Bounded Styled
   and retained strips autoscroll toward either edge during a captured drag.
   Headless Chromium verifies both axes and dropping beyond the initial viewport.
   Cross-strip moves remain open.
   [Tabs events](docs/TABS_EVENTS.md) · [Immediate gallery example](docs/CHOICE.md#tab-drag-reorder-requests) · [Retained workspace example](docs/CHOICE.md#reorder-retained-tabs-from-a-workspace)
   The opt-in Linux SDL shared provider now exposes retained apps to AT-SPI.
   A private X11 client verifies Checkbox notifications, controlled Slider
   value requests, hidden-window withdrawal and wake from idle. Wayland,
   default binding packages and physical screen-reader checks remain open.
   [Retained SDL setup](docs/NATIVE_ACCESSIBILITY.md#retained-sdl-applications) ·
   [Menu events](docs/MENU_EVENTS.md) ·
   [DropdownButton events](docs/DROPDOWN_EVENTS.md) ·
   [Native validation](docs/NATIVE_ACCESSIBILITY.md#validation)
   [Python deployment review](docs/BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md#handle-applied-selection) ·
   [JavaScript and TypeScript deployment reviews](docs/BRIDGE_VALUE_NOTIFICATIONS_JS.md#handle-applied-selection) ·
   [Go deployment review](docs/BRIDGE_VALUE_NOTIFICATIONS_GO.md#handle-applied-selection) ·
   [Rust deployment review](docs/BRIDGE_VALUE_NOTIFICATIONS_RUST.md#handle-applied-selection) ·
   [Selection callback checkpoint](docs/design/RETAINED_SELECTION_CALLBACKS.md)
   Retained C and all five language bindings support
   Notification Body and Actions slots and style the card fill, border,
   corners and shadow. All five also style the independent Close Button and
   its icon. Retained C and all five builders can query eligibility for
   Alert, GroupBox, Collapsible and Rating descendants. The runnable reports
   examples apply typed Rating changes and leave the card open. Shared
   providers with the original slot factory keep their original kinds. Retained
   C also mounts fitted Select and Combobox lists in both slots. The Reports
   example assigns a reviewer through the ordinary typed queue and leaves
   the card open. Headless C covers Escape, outside focus and closing the
   card with an open list.
   [Notification composition](docs/NOTIFICATION_COMPOSITION.md)
2. **Layout and typography.** Finish resize reflow, font families and weights,
   spacing and wrapping, and text gradients across supported renderers.
   Headless Chromium verifies the shared focused, editable caret policy for
   Input, Textarea and Editor, including steady carets under reduced motion.
   OtpInput also honors reduced motion and keeps its editable cell caret
   steady during IME preedit.
   Injected SDL3 focus events verify that the caret hides while the window is
   inactive and restarts immediately on reactivation. The WASM gallery and
   manual and callback SDL3 hosts can sleep between caret transitions.
   Chromium verifies repaint on typing and steady reduced motion. Linux
   headless SDL checks cover prompt input and timer shutdown. The responsive
   starter uses callback deadlines and passes private X11 live resize.
   Physical macOS and Windows callback scheduling remains unverified.
   [Caret scheduling](docs/CORE.md#redraw-scheduling)
   Native C can opt into placeholders when configured fonts lack coverage.
   The retained C bridge and all five language bindings expose the same policy
   on SDL with bidi text. Private X11 and software rendering verify that the
   rest of the frame still presents.
   [Native font policy](docs/TEXT.md#keep-rendering-when-a-glyph-is-missing)
   Native C and retained SDL C can select explicit TTC and OTC faces and
   named variable-font instances. The native fixture tests loaded metrics
   and glyphs, and hidden SDL tests immediate heading reflow after replacing
   a style slot. The optional Linux Fontconfig provider resolves installed
   families and generic aliases. Headless C uses an isolated font database
   to test exact-family rejection, numeric weight and width matching, and
   the selected face's geometry and raster. macOS and Windows lookup remain
   open.
   [Font collection guide](docs/TYPOGRAPHY.md#select-a-face-from-a-font-collection)
   [Linux system fonts](docs/TYPOGRAPHY.md#use-an-installed-system-font-on-linux)
   The optional shaped WASM gallery loads explicit faces and composes tight
   glyph tiles with the existing draw commands. Headless Chromium checks
   tracked widths, copied C, mobile mixed-direction gradients and V2 paint.
   The Theme preview exposes weights from the supplied variable fonts and
   italic from supplied faces. Chromium checks widths, glyph pixels and the
   available styles when changing families.
   The same build can link the Unicode regex Input provider. Wasmtime and
   Chromium verify typing, rejection and editing with both providers loaded.
   Headless Chromium renders all 78 gallery routes with that build.
   [Combined gallery build](docs/INPUT_REGEX.md#enable-regex-in-the-wasm-gallery)
   The shaped build reuses bounded glyph coverage and completed text tiles.
   Northstar reuses tiles during resize when their clipped glyph area stays
   the same. Chromium matches the resized frame against a cold redraw. The
   shaped profile uploaded 29 KB in the sampled resize frame, down from
   853 KB. Median resize submission was 21.60 ms for shaped text and 13.05 ms
   for Canvas in the latest run. The Pages workflow keeps Canvas as the default
   and offers shaped text in Theme and TextView on demand. It uses a
   checksum-pinned SDK and fonts. Browser checks cover download isolation,
   navigation, reload and fallback.
   [Browser tracking evidence](docs/TYPOGRAPHY_ROADMAP.md#shared-shaper-in-wasm) ·
   [Frame timings](docs/PERFORMANCE.md#shaped-text-in-the-wasm-gallery)
   Single-line Label ellipsis uses the current width and preserves the full
   accessible name in immediate and retained C. A preview with U+2028 follows
   the first paragraph's direction for alignment and marker placement.
   Headless C checks paragraph separators and directional isolates.
   The WASM Label preview shows a right-to-left paragraph that starts with
   digits. Wrapping previews also support
   a line limit at a definite width and put the marker on the last visible row.
   [Label guide](docs/LABEL.md#limit-a-wrapping-label-to-a-few-lines)
   Retained Carousel, VirtualList and Resizable Item captions share the
   surrounding typography. Headless C checks scoped draw styles and keeps
   slide and virtual row extents stable. A Resizable pane deducts its wrapped
   title before allocating the remaining document height on the resize frame.
   [Resizable workspace](docs/RESIZABLE.md#fill-a-retained-workspace)
   A retained action Row reserves its current height above or below a
   filling viewport. It reserves the width of measurable controls before
   wrapping fitting Labels. Plain Labels keep their longest word intact and
   short captions keep their natural widths. Badge, Tag, Kbd, Marker, Shimmer
   and Spinner contribute their measured widths. Headless C checks filling viewport
   geometry, fixed footers, scoped typography, focus and action delivery on
   the resize step.
   A fitting title also reserves the current width of an InputGroup or NumberInput.
   The test verifies focus and footer placement when the row narrows and reopens.
   Select, Combobox, Menu and DropdownButton triggers also reserve their widths
   before a fitting title wraps. The retained C check covers a caption and font
   change during resize, the filling preview and footer, and Select focus return.
   [Action row guide](docs/RESPONSIVE_LAYOUT.md#fit-an-action-row-above-a-growing-workspace)
   A responsive header also reserves its stacked height above a filling
   document. Headless C verifies the available width beside a fixed sidebar,
   stable footer placement and keyboard activation during resize.
   [Stacked header example](docs/RESPONSIVE_LAYOUT.md#stack-a-header-above-a-filling-document)
   A wrapping ButtonGroup in a definite Column reserves every row before
   allocating a neighboring filling viewport. The check covers different
   segment sizes and keyboard focus during resize.
   [Wrapping ButtonGroup](docs/BUTTON_GROUP.md#fit-joined-actions-beside-a-document)
   An ordinary fitting Column reserves its wrapping title and action Row
   above or below a filling document. It supports an assigned width or its
   natural width within the page. The Row can contain a nested pane with a
   fixed, growing or natural width. A title and subtitle in a fitting
   Column can wrap as a group beside a measurable Button. Headless C verifies
   compact and wrapped summaries, inherited typography, sibling widths,
   one activation during resize and an anchored footer.
   [Stacked summary](docs/RESPONSIVE_LAYOUT.md#fit-a-stacked-header-or-footer-to-its-content)
   A trailing Textarea reserves its committed rows at the new width on resize.
   Headless C verifies TextView and Scrollable layouts, scoped typography,
   the row cap, and focus and notification delivery. Typing in a trailing
   editor can update one vertical Scrollable, TextView, vertical VirtualList,
   DataTable, Tree, MessageScroller or Sidebar in the same frame. Headless C checks rows, link targets,
   overscan, scrollbar geometry, scroll range and collapse. DataTable checks
   also cover grouped headers, a fixed action footer, both scroll axes, paging
   and sparse row requests at the resolved size. Tree checks cover mixed row
   heights, a centered reveal during the edit, and pending reveals through
   collapse. MessageScroller checks current row heights after width and
   typography changes, tail following, reading position, scrollbar and jump
   placement, and scroll notice order through collapse and reopening.
   Sidebar checks expanded and compact pinned regions, input
   cancellation on collapse, offset restoration, and numeric actions on a newly
   visible scrollbar. Other viewport families still need same-frame projection.
   [Textarea reflow](docs/TEXTAREA.md#reflow-a-retained-textarea) · [TextView example](docs/TEXT_VIEW.md#keep-a-document-aligned-with-a-growing-reply) · [VirtualList setup](docs/VIRTUAL_LIST.md#fit-the-viewport-to-a-retained-pane) · [DataTable setup](docs/TABLE.md#fit-a-retained-datatable-to-a-responsive-pane) · [Tree setup](docs/TREE.md#fit-the-file-tree-to-its-pane) · [Conversation setup](docs/MESSAGE.md#fit-a-conversation-beside-a-reading-pane) · [Sidebar setup](docs/SIDEBAR.md#fit-a-rail-above-a-growing-editor)
3. **Accessibility and input.** Close semantic adapter gaps and verify support
   with real screen readers, touch hardware and input methods.
   The optional Linux provider exposes explicit LabelledBy relations. A private
   AT-SPI client verifies that labels resolve while mounted and that the relation
   disappears and returns with the label. The install receipt includes the
   pinned relation patch and its checksum. [Label relationships](docs/NATIVE_ACCESSIBILITY.md#label-relationships)
   An overflowing TextView can receive Tab focus and scroll with hidden bars.
   Headless C and Chromium verify line and page navigation, unchanged selection
   and return to the start of the document. Headless C also checks a scroll key
   and viewport resize in the same frame, including edge consumption and focus
   in retained height-fill layouts. [TextView keyboard scrolling](docs/TEXT_VIEW.md#scroll-a-document-with-the-keyboard)
   Immediate and retained C can opt a Scrollable into Tab focus and keyboard
   navigation with hidden bars. Arrow keys move their own axes. Page and edge
   keys prefer the overflowing vertical axis. Child controls keep their keys.
   [Scrollable keyboard navigation](docs/SCROLL.md#scroll-a-pane-with-the-keyboard)
   Scrollable considers each wheel event once at its routed target. Headless C
   and Chromium verify that a single batch can reach and leave a boundary without
   reapplying an earlier delta. Headless C also verifies ancestor handoff and
   the final-offset observer. TextView now applies ordinary wheel and keyboard
   scrolling routed to the document in queue order. Headless C and Chromium
   verify both orderings. Initial pointer routing still uses the previously
   displayed viewport. [Wheel routing](docs/SCROLL.md) · [TextView keyboard scrolling](docs/TEXT_VIEW.md#scroll-a-document-with-the-keyboard)
   A Core regression test checks that closing a popup preserves the accessibility
   text values of surviving controls.
   Input and Textarea preserve the committed caret and selection during finger
   pans. Headless Linux verifies Input inside a scrolling pane. Headless
   Chromium verifies page scrolling over Input and viewport scrolling inside
   Textarea. A tap places the caret on release. Textarea uses the displayed
   rows if a resize also occurs. Physical touch acceptance remains open.
   [Input guide](docs/INPUT.md) · [Textarea guide](docs/TEXTAREA.md)
   Both localized TimeField modes allow page pans over a segment. In ordered
   C, a pan preserves the selected segment. A tap selects a segment on release
   even when the press and release arrive in different frames. Later keys in
   the release batch edit that segment. Headless Linux and Chromium cover the
   event ordering and the gallery gesture.
   [Localized TimeField](docs/TIME_FIELD_LOCALIZED.md)
   Text fields have standard selection and navigation keys by default.
   Immediate C, retained C, Python, JavaScript, TypeScript, Go and Rust can
   override individual shortcuts. The retained APIs cover Input, Textarea,
   Editor, Input Group and NumberInput. Composed and segmented controls keep
   their own key policies. Headless Chromium verifies clipboard shortcuts,
   Unicode and Undo in the WASM gallery. Trusted browser clipboard commands
   also copy, cut and replace the current public selection. Headless
   Chromium verifies Input and Textarea, including direct paste validation
   for NumberInput. Canvas context menus and physical mobile clipboard
   actions remain open.
   [Keyboard editing guide](docs/INPUT.md#default-keyboard-editing)
   List, Select, nested Menu and Tree match Unicode label prefixes from host
   text events. Linux headless checks verify cycling, Tree's automatic and manual
   selection, and retained Tree notifications. Chromium verifies accented
   Tree and submenu navigation and Combobox filtering. Base, styled, single and
   multi Combobox share Unicode lowercase substring matching. Private X11
   verifies SDL3 keyboard typeahead, selection and activation. Physical keyboard
   layout, dead-key and IME acceptance remain open.
   [Choice guide](docs/CHOICE.md) · [Tree guide](docs/TREE.md)
   List, Select and Combobox publish logical option positions in bounded and
   filtered lists. Headless Chromium checks the ARIA attributes. Private
   X11 checks the count and position reported by AT-SPI for a bounded Select.
   PageUp and PageDown reveal more options while preserving the committed
   selection. The gallery's bounded List demonstrates paging with a hidden bar.
   [Choice accessibility](docs/ACCESSIBILITY.md#choice-option-positions)
   Rating accepts AT-SPI Set Value in stars. Private X11 checks the immediate
   and retained paths, step rounding, unchanged focus, and existing Change
   delivery. Physical screen-reader acceptance is still pending.
   [Rating accessibility](docs/NATIVE_ACCESSIBILITY.md#rating-value)
   Ordinary Slider accepts AT-SPI Set Value in its application units. Private
   X11 checks step rounding and one existing scalar Change in a retained C app.
   [Slider accessibility](docs/NATIVE_ACCESSIBILITY.md#scalar-slider-values)
   Sheet resize recovers from consumed mouse or touch releases and from omitted
   frames, preserving the last applied thickness. Native Set Value checks
   current-scope admission before its ordered resize reduction.
   [Sheet guide](docs/SURFACES.md)
   Linux AT-SPI ScrollTo reveals a mounted DataTable cell on both axes with
   hidden scrollbars, leaving pinned columns, focus and selection in place.
   [DataTable ScrollTo](docs/TABLE_EVENTS.md#reveal-a-mounted-cell-without-focusing-it)
   Styled and retained Tree reveal mounted Items through ScrollTo. Private X11
   verifies the retained path with a hidden scrollbar and unchanged selection
   and focus. Styled C also covers overscan rows and branch buttons.
   [Tree ScrollTo](docs/TREE.md#reveal-a-mounted-item-with-assistive-technology)
   MessageScroller reveals mounted semantic messages without moving focus.
   Private X11 verifies top-edge placement with hidden scrollbars. Headless C
   checks nearest and bottom placement, the follow-latest Change, and
   application-driven scrolling between the request and its application.
   [MessageScroller ScrollTo](docs/MESSAGE.md#reveal-a-mounted-message-with-assistive-technology)
   A batched touch pan can continue from MessageScroller into its enclosing
   Scrollable at an edge. Headless C verifies that the pan cancels a nested
   Button tap, a subsequent tap activates it, and already-consumed wheel
   input leaves the conversation's offset and following policy intact.
   Removing a styled conversation now releases its styling once. Private
   X11 and the retained C fixture verify shutdown after removing it.
   [Nested conversation scrolling](docs/MESSAGE.md#pan-a-conversation-nested-in-a-scrollable-pane)
   Styled Sheet and composed Dialog and AlertDialog can reveal mounted Body
   controls without moving focus or the fixed header and footer. Private X11
   exercises AT-SPI ScrollTo on Sheet. Composed Dialog and AlertDialog are
   covered by the headless C action tests.
   [Surface ScrollTo](docs/NATIVE_ACCESSIBILITY.md#reveal-a-control-in-sheet-or-a-composed-dialog)
   Command reveals mounted results at fixed or growing widths while preserving
   query focus and highlight. A private X11 client verifies this with hidden
   scrollbars. Headless C also checks reveal in Settings virtual overscan and
   its navigation pane without changing page or group selection.
   [Command accessibility](docs/NATIVE_ACCESSIBILITY.md#command-result-selection) ·
   [Settings accessibility](docs/SETTINGS.md#reveal-a-mounted-preference-with-assistive-technology)
4. **Linux native reliability.** Verify live resize, high-DPI rendering,
   hidden windows, renderer recovery and native video and audio on Linux.
   Broader platform acceptance follows. Preserve the existing macOS Retina
   and static-linking work and continue portable Windows checks.
5. **Language bindings.** Extend Python, JavaScript, TypeScript, Go and Rust
   from the verified C contracts. Preserve the already shipped subsets and
   exercise each expanded API with a reproducible app.
6. **Distribution.** Complete PyPI, npm and crates.io publication. Keep GitHub
   release assets, the native starter, Pages and the Go module reproducible
   during the earlier milestones.

## Remaining beta scope

Each unchecked row is an **unfinished scope**, potentially containing landed
subsets. The table also tracks follow-up platform and binding coverage. The
[first-beta criteria](#beta-exit-criteria) define the initial release scope.

Current release results appear in [Release wrap-up](#release-wrap-up).
The alpha.19 Linux and WASM preflight and its staged artifact checks are part
of the historical release record.
[Preflight](docs/validation/alpha19-integration-preflight.json) ·
[Staging receipt](docs/validation/alpha19-staging.json) ·
[Published alpha.19](docs/validation/alpha19-release.json)

The frozen bridge Icon regression passes its draw, pixel, event and
allocation checks. Attachment presentation state is allocated per live
Attachment. ButtonGroup snapshots fit the original event queue record.
At default limits, Linux x86-64 bridge constructor allocation requests
fell by 16.3 MiB. [Allocation measurements](docs/PERFORMANCE.md#retained-bridge-startup-allocations)

| Done | Area | Remaining work |
| --- | --- | --- |
| [ ] | C component APIs | Close known immediate and retained API gaps in interaction, styling and composition. Test changed behavior and reported regressions. See the family breakdown below. |
| [ ] | Responsive layout and speed | Native starter and dashboard pass continuous resize on private X11. The SDL software inbox verifies same-frame hover in 1,000 and 10,000 rows. Single-line Input follows each resolved width for caret, selection and IME. Growing Textarea rewraps during resize in unclipped columns with fixed widths, resolvable percentages or fitting grow caps. Dashboard and starter use fixed and flexible column declarations, and the gallery verifies first-frame Textarea wrapping beside a later details pane and when stacked. Opt-in Styled and retained Textarea resolve sibling-dependent widths with or without wrapping, including both overlay axes and tall viewports. Wrapped Styled Textarea also handles folds and inline tokens. Physical input-to-display latency, resize on other hosts, general intrinsic sizing and annotated preedit remain open. [Inbox measurements](docs/PERFORMANCE.md#native-datatable-inbox) |
| [ ] | Shadows and backgrounds | Retained C styles ROOT and POPUP independently for Select, Combobox, Menu and DropdownButton in standard layouts, composed surfaces and Item panels. Keyed DataTable Select and virtualized Settings fields share these roles. [Choice control shadows](docs/BRIDGE_PART_SHADOWS.md#choice-controls-and-their-popup-panels) Alert, Bubble and GroupBox expose ROOT for their painted frames. Headless C verifies the smaller Bubble caster and independent Alert and GroupBox shadows in a Notification. [Content frame shadows](docs/BRIDGE_PART_SHADOWS.md#alert-bubble-and-groupbox-frames) Toggle faces, including keyed DataTable cells, and both linear Progress surfaces also accept copied shadows. Style changes request redraw in an idle host. [Toggle and Progress](docs/BRIDGE_PART_SHADOWS.md#toggle-faces-and-linear-progress) Complete the remaining root, nested-part and popup ownership across C components. Finish gradients and renderer support, clipping, opacity, resource limits and failure behavior. Preserve legacy rendering. Binding expansion follows the C and Linux milestones. |
| [ ] | Typography and design tokens | Complete font-family/provider, weights/stretch/axes, tracking, line-height, wrapping and alignment coverage. The native C missing-glyph policy is verified with software and SDL software V1/V2. Retained C, Python, JS/TS, Go and Rust can configure it on SDL with bidi text. Verify sizes, spacing, rounding and gradient text across the C and WASM beta paths. Retained C choice and form controls, Form, Settings and both Badge kinds use the shared scale. Toolbar, Tag, DescriptionList and linear Progress also support it. The runnable C preferences view and headless tests cover live resizing, edit preservation and the legacy defaults. [Design sizes](docs/DESIGN_SIZES.md) |
| [ ] | Events and async UX | All 78 C families have a documented event disposition and compatibility contract. The optional Linux async example has offline worker and transport tests. Extend C interaction and accessibility coverage within those contracts. Schedule new binding helpers after Linux acceptance. [Event coverage](docs/design/COMPONENT_EVENTS_REMAINING.md) · [Async example](examples/async_fetch/README.md) |
| [ ] | Touch, states and scrollbars | One retained C API styles the scrollbar on 23 bounded owners. Tabs supports both axes, manual activation and an overflow menu. List supports a visible-row limit. Headless tests cover focus, selection and hidden scrolling. Menu bars reach the final row in each overflowing level with pointer drag and End. Retained C supports cursor overrides for basic controls and for popup triggers and Items. Physical touch, pan/pinch, cursor coverage on additional parts and host-specific states remain open where applicable. Language helpers are follow-up. [Scrollbar guide](docs/SCROLLBAR_APPEARANCE.md#set-a-style-on-one-retained-c-viewport) · [Bounded Tabs and List](docs/CHOICE.md#bounded-tabs-and-list-in-retained-c) |
| [ ] | Accessibility and preferences | Menu, DropdownButton, submenus and Select publish popup state in the WASM gallery. Editable Combobox adds the focused query value and active suggestion to the browser accessibility tree. A Linux AT-SPI client verifies popup state and mounted relationships for Menu, DropdownButton, Select and Combobox, plus ordered Menu and DropdownButton expansion events. The DropdownButton metadata fixture distinguishes the synchronous callback state from the collapsed command frame. It verifies Combobox suggestion selection and focused query text with caret and selection requests. Shaped query character bounds and point-to-offset lookup survive unchanged suggestion selection. Headless shaping checks chip removal and withdraws geometry when a callback rewrites the painted query. Private Linux AT-SPI verifies whole and range edits on the query, plus retained clipboard editing and Query notices with selection preserved. Command search exposes editable text and shaped geometry. A single native edit carries accessibility evidence into the Query notice. Chromium verifies scoped textbox names, validation state and focused committed Input and Textarea values, including read-only fields and CUI keyboard selection. Browser caret and selection requests reach those editors, including CRLF, backward selection and replacement through IME. Linux AT-SPI reads committed text, caret and selection in focused plain Input and Textarea, including read-only fields. Storage is bounded and text is withdrawn on focus loss or password mode. The retained Linux provider passes native caret, selection and whole-value replacement requests. It drops stale requests and keeps editing rules. Editors configured with history record one undo step per accepted replacement. Native line queries follow Textarea wrapping during resize. Native word queries use Unicode segmentation and keep long lines and cross-run selections intact. Styled Input and visible Textarea rows expose shaped character extents, range extents and point queries across shaping runs with distinct grapheme boxes. The Linux AT-SPI client verifies mixed Latin and Greek, Hebrew fallback and bidirectional point mapping. Textarea geometry follows reflow and scroll. Shared or overlapping clusters still need geometric support. Linux AT-SPI hides controls behind the active modal, publishes its Modal state, retires hidden action tokens and restores navigation on dismissal. Private X11 verifies a nested portaled alert and a modeless dialog. Chromium verifies modal isolation, nested opener restoration and popup relationships inside dialogs. Retained C SDL apps can opt in to a light and dark system palette pair and switch back to an explicit preset. Tree and Sidebar branches expose collapsed and expanded state through the same C marker as Accordion and Collapsible. Private X11 verifies Tree and Sidebar state and typed activation. Tap-to-toggle HoverCard publishes disclosure state, verified in AT-SPI and Chromium. Popover publishes a dialog popup from Base and Styled C, with an independent AT-SPI open and child dismissal test. ColorPicker publishes its palette dialog and preserves browser modal isolation. DatePicker and DateTimePicker expose named calendar dialogs. Private AT-SPI verifies date selection and focus return. Chromium verifies modal isolation and explicit month and year disclosures. The optional Linux provider distinguishes disabled and read-only controls. Private X11 verifies disabled Button, text field, Menu row and retained Sidebar Item states, along with availability change events. Linux AT-SPI inserts and deletes ranges in focused plain Input and Textarea through the C host queue. Private X11 verifies Unicode, cross-row deletion, Ctrl+Z restoration, stale and read-only requests. Plain retained Input, Input Group, Textarea and Editor now enable bounded undo and redo. Headless tests cover exact overrides and history reset on app replacement. Retained SDL connects Input, Input Group, Textarea, Editor, Command search, Combobox and NumberInput to the keyboard clipboard. Immediate C can register a context default. Private X11 and headless Chromium verify clipboard editing, query filtering and numeric draft validation. The existing read-only and password rules apply. Private Linux AT-SPI verifies clipboard copy, cut and paste on focused editable Input and across rows in Textarea. Immediate and retained C on Linux SDL can opt in to portal contrast and reduced-motion settings. Retained C follows them independently and restores the selected preset after high contrast. A private session bus verifies idle wake, portal restart, shutdown and retained updates through step and run. The SDL window owns the optional observer. Stop clears pending wakes, restart reuses the window's event, and the V1 host layout check passes. The examples show both policies. Private Linux AT-SPI and Chromium verify expanded state and focus restoration on panel collapse for Accordion and Collapsible. A mounted Button can gain and lose Expandable in AT-SPI while staying closed. Chromium verifies the equivalent HoverCard policy switch. Button, the primary action of DropdownButton, Toggle and selectable Button groups distinguish pressed, unpressed and ordinary action semantics. C, the gallery and private Linux AT-SPI exercise the contract. Link variants retain their role. The shared Scrollbar reducer accepts numeric position and step requests on each enabled axis. Private Linux AT-SPI verifies a retained Scrollable's offset, Change and disabled state. Chromium verifies keyboard changes on the accessible bar. Linux AT-SPI ScrollTo reveals a mounted descendant of immediate or retained styled Scrollable even with hidden bars. Private X11 verifies nearest and top-edge placement, real bounds and retained Change notifications. Headless C covers two axes, nested panes and target retirement. ScrollToPoint, other scrolling component families, physical desktop appearance changes and real screen-reader acceptance remain open. [SDL appearance](docs/SDL_SYSTEM_APPEARANCE.md#retained-c-apps) · [Linux text focus](docs/NATIVE_ACCESSIBILITY.md#focused-public-text) · [Browser text focus](docs/ACCESSIBILITY.md#focused-browser-text-controls) · [Toggle buttons](docs/ACCESSIBILITY.md#toggle-buttons) · [Popup semantics](docs/ACCESSIBILITY.md#menu-and-listbox-triggers) |
| [ ] | Native windows and platforms | Verify Linux host lifecycle, DPI, hidden startup, renderer recovery and installed consumers for the first beta. Track macOS and Windows acceptance as follow-up and preserve Retina and static-linking work. |
| [ ] | Language authoring | After accessibility, input and Linux reliability. Finish component, styling and event coverage in Python, JS/TS, Go and Rust with runnable authored UIs, callbacks and explicit omissions. |
| [ ] | Package-manager delivery | Follow-up. Finish PyPI, npm and crates.io publication and clean install checks. Maintain verified Go module delivery and native dependency guidance. |
| [ ] | Human and agent docs | Keep build/compiler/linker prerequisites, quickstarts, state/events, immediate/retained distinctions, language examples and professional app recipes reproducible. Update metadata and generated skill together; keep discovery concise. |
| [ ] | Website and media | Keep gallery behavior, system/theme selection, search, copyable code, navigation scroll preservation, docs, version display, README media and OG coverage aligned with shipped APIs. Rendered docs and search summaries use CUI terminology with descriptive provenance links. The redesigned website adds Geist, the Northstar app showcase, the current starter download and improved sharing metadata. [Website verification](docs/validation/website-redesign-2026-12-02.md) |
| [ ] | CI, performance and resources | Eleven offline Chromium probes now fetch their local WASM as binary. The same-artifact Popover browser phase fell from 70.9 s to 2.1 s locally with all eight cases. Timestamp-preserving generators are integrated (`3088338a`) and verified across 1,170 files. Rust’s embedded CMake build honors Cargo NUM_JOBS with a one-job fallback. Portable hosted CI allows two test processes and bounded nested builds. The four-worker Ubuntu Release jobs passed in 875 s and 490 s. The two-worker alpha.12 baseline took 1,026 s. These measurements span different source revisions and runners. Alpha.7 recorded zero extra push runs across both release tags after the branch-only filter. Alpha.6 had six duplicate runs across those two tags. Installed-package CI exercises both Go variants and runs the shared Rust crate once. [Measurements](docs/PERFORMANCE.md#hosted-check-scheduling) |

### Next component slices

The native starter now combines Resizable, Sidebar, Sheet and Tabs in Projects.
HoverCard remeasures changing content while open and settles after the placement
follow-up. Popover has an optional C trigger link and a keyboard focus example.
The gallery also exercises opt-in focus preservation on outside dismissal and
right-click toggling with keyboard and touch support.
Check reported regressions against the current gallery as each slice lands.

| Order | Component | Next outcome |
| --- | --- | --- |
| 1 | Icon / Badge / Skeleton | Alpha.5 ships the SVG and Badge builders. The copyable Badge inbox uses real photos and nested passive markers, with mouse, keyboard and touch coverage in Chromium. Native tests cover zero, count caps, `SIZE_MAX` and same-ID variant changes. Immediate C and all retained builders share scoped Icon and Label size and tint. The Icon preview demonstrates the scope in WASM. Broader inherited styling and physical-device checks remain open. [Badge guide](docs/BADGE.md) · [Text defaults](docs/TYPOGRAPHY.md#share-size-and-color-with-a-box) |
| 1 | Spinner | Retained rotation and shared SVG artwork work in C, Python, JS/TS, Go and Rust. The gallery demonstrates custom SVG with copyable C. Software and WASM checks cover rotation, raster lifetime and provider fallback. Both Spinner styles can use a box's scoped tint in immediate C and retained builders. Other inherited style properties and hardware acceptance remain open. [Spinner guide](docs/SPINNER.md) |
| 2 | VideoPlayer / Video | The C player and WASM gallery have capability-gated mute and volume, with Chromium proof for keyboard and touch, decoded audio and player-only fullscreen. The optional native FFV1/PCM example applies gain after rendering and passes all 22 private-display/SDL dummy audio checks. Alpha.5 deploys the player. Physical audio and broader codecs remain open. [Player guide](docs/VIDEO_PLAYER.md) · [native sound example](examples/video_player_audio/README.md) |
| 3 | DataTable | Live updates preserve row position and selection. Private-X11 and headless Chromium cover scrolling, paging and keyboard continuation. C and all five language bindings support opt-in 10,000-row snapshots within a 32 MiB native app budget and runnable 40-row inboxes. Ordinary setters accept 32 rows. Alpha.5 ships the copied snapshots and inbox examples. Immediate C, retained C and the Composed gallery apply physical padding by column key. Private-display tests cover padded cell Buttons, clipped interaction, live column order and budget release. Language helpers and remote adapters remain open. [Column padding](docs/TABLE.md#set-padding-on-one-datatable-column) · [Capacity guide](docs/BRIDGE_COMPONENTS.md#retain-more-than-32-datatable-rows-in-c) |
| 3 | VirtualList | The WASM gallery has a variable-height **Live inbox** example with copyable C usage. Prepending and resizing above the viewport preserve the first visible item and its offset. Removing it moves the replacement to the top where scroll bounds allow. Alpha.5 deploys the C example. Alpha.9 adds retained C and five-language support for variable heights and order updates with opt-in anchoring. Headless checks include runnable inboxes and the alpha.7 fallback. The integration branch adds retained horizontal layouts, tested with variable widths, live edits, scrolling and the alpha.14 fallback. Linux AT-SPI reveals a named overscan row with hidden scrollbars and reports one Change. Revealing unmounted rows, retained cross-axis scrolling, host measurement and physical accessibility remain open. [Live update guide](docs/VIRTUAL_LIST.md#preserve-position-during-live-updates) · [Mounted row reveal](docs/VIRTUAL_LIST.md#reveal-a-mounted-row-with-assistive-technology) |
| 3 | Table | Alpha.5 deploys independent header backgrounds and alternating rows. Retained C adds shared row sizes, copied backgrounds, fixed and flexible column widths and independent heading and body alignment. Immediate and retained C span adjacent columns in headings and body cells. Both C APIs style individual cell insets, fills, borders and corners. Headless Chromium verifies responsive widths, span semantics and independent cell paint. Retained C headings and body cells can mount a passive Row of composed content with a stable accessible name. Explicit retained Header, Body and Footer groups share one grid and keep body stripes across groups. The text caption stays outside the grid. Immediate and retained C paint the root, groups, rows and caption independently. Retained C inherits authored text colors within the table. Retained C supports live cell Buttons, boolean controls, Slider, Input, NumberInput and Rating through regular child events. Immediate and retained C support proportional shared tracks with fit or minimum-preserving overflow. Retained Scrollable can opt into horizontal scrolling for wider tables. Retained C cells mount Select, Combobox, Menu, DropdownButton, DatePicker, DateTimePicker and palette ColorPicker with ordinary typed events. Per-cell flex refinements, dedicated palette tokens, nested viewport content and native screen-reader acceptance remain open. [Proportional grids](docs/TABLE.md#resolve-a-shared-column-grid) [Live cells](docs/TABLE.md#put-live-controls-in-a-cell) [Part styling](docs/TABLE.md#style-a-table-section-row-or-caption) · [Sections and caption](docs/TABLE.md#group-rows-and-add-a-caption) · [Cell composition](docs/TABLE.md#compose-a-heading-or-body-cell) · [Column spans](docs/TABLE.md#span-adjacent-columns) · [C review queue](docs/TABLE.md#style-a-retained-table-in-c) |
| 4 | Sidebar / Sheet | Starter Projects and Settings use the same pinned account controls. Headless tests exercise navigation and focus across layout changes. Linux AT-SPI reveals a mounted Sidebar row while preserving focus and the selected route. Headless C checks that the header and footer stay pinned. The extracted alpha.5 starter passes. Physical host behavior remains to be verified. [Sidebar guide](docs/SIDEBAR.md) |
| 4 | Resizable | Projects remembers separate pane sizes for desktop and stacked layouts. Headless tests verify drag during resize, compact keyboard resizing and cancellation across axes. Private X11 confirms the seam and pane paint across all six host widths. Alpha.5 ships the starter. Physical-device checks remain open. |
| 4 | Tabs | Projects verifies bounded scrolling, horizontal touch pan, overflow selection and focus handoff when resize hides the trigger. Private X11 confirms the selected tab stays visible and focused. Linux AT-SPI also reveals a clipped tab without changing focus or selection. Headless C checks both strip orientations. Alpha.5 ships the bounded-tabs starter example. [Tabs guide](docs/CHOICE.md) |
| 4 | TitleBar | Exercise decorated Cocoa traffic lights and Retina placement on a Mac. Close documented native drag and system-window menu gaps by host capability. [TitleBar guide](docs/CHROME.md#title-bar) |
| 5 | Dialog / AlertDialog | Composed Base and Styled surfaces drop held mouse, touch and Space on reopen, with focus restored and fresh activation verified. Intrinsic sizing and fixed-Footer scrolling have focused checks. Styled C Root now mounts both composed modal kinds, with shared stack capacity, nested focus restoration and close requests. The retained C bridge and five language builders support named slots, a fixed Footer and typed close results. The account settings examples also pass from clean Linux headless package installs. Retained C and all five language builders offer named Footer action and built-in dismissal snapshots on the existing Click and Close. All five language bindings dispatch both typed events to opt-in handlers. Retained C can hold an unsaved draft open and schedule a close with an explicit outcome. The settings example exercises Escape, Discard and Save. Foreign guard bindings and broader native host integration remain open. [Composition guide](docs/DIALOG_COMPOSITION.md) |
| 5 | Popover / HoverCard | HoverCard has compact, wrapped and near-edge WASM profiles with copyable C, verified live reflow and narrow touch placement. Popover has admitted-only C trigger relationships, explicit focus entry and Escape return, opt-in outside focus handoff, and a right-click toggle that keeps keyboard and tap activation. The gallery maintains a stable canvas while an outside touch closes an overflowing Popover. Alpha.5 deploys these gallery fixes. Retained C and all five language builders expose placement, dismissal, focus and opt-in right-click. Headless tests cover modal gating and older-provider fallback. An injected right-button event passes through the real SDL software host in private Xvfb. Physical-device and accessibility validation remain open. [Right-click guide](docs/POPOVER_ANCHORS.md#right-click-in-retained-builders) |
| 5 | Select / Combobox / Command | Alpha.5 shipped full-width rows and hit targets. Headless Chromium verifies Select trigger centering, keyboard selection and edge taps across all three components. Working source measures custom Command rows at the current width in unclipped columns with fixed or resolvable percentage widths, including when short lists narrow the track. Reflow preserves visible selection and manual scroll. Command also matches Unicode lowercase substrings in labels and keywords. Retained C and all five language builders distinguish copied ComboBox query and selection changes through an opt-in poll on the existing queue. Headless checks cover the current provider and an older provider without the category. All five language builders also dispatch both reasons through an optional typed handler with runnable deployment forms. Retained C uses the typed poll. [Retained ComboBox guide](docs/BRIDGE_VALUE_NOTIFICATIONS.md#combobox-change-reasons) Sibling-dependent allocations and physical-device checks remain open. |
| 6 | Kbd | Immediate C and retained C, Python, JS/TS, Go and Rust format typed shortcuts with Unicode 17 uppercase and copied accessible names. Immediate C pills support shared box overrides, font tokens, responsive wrapping and gradient text. The integration branch adds optional retained keycap width, wrapping, typography and solid or gradient paint. Plain hints inherit scoped size and solid color. C can query a host resolver for the first stroke in current, explicit, focus or global context. The gallery demonstrates live rebinding. Hosts still own precedence, focus context and dispatch. [Kbd guide](docs/KBD.md) |
| 6 | Button / Checkbox / Radio / Switch / Slider | Verify the shared size scale and hover, pressed, focus, disabled and loading states. Immediate C and WASM support Button focus treatments on joined groups and with style callbacks. All five retained bindings support built-in Button focus paint. Retained C and all five language builders have joined action, single selection and multiple selection Button groups. Child Clicks and copied Change snapshots share the event queue. Retained C can apply shared segment sizing, variant and phase paint, with local child paint overrides. Immediate and retained C support wrapped joined rows and independent shell styling. The C schedule and WASM preview preserve selection and activation through reflow. Shared-style and shell language wrappers remain open. [Wrapped groups](docs/BUTTON_GROUP.md#wrap-a-group-inside-its-container) [Shared segment style](docs/BUTTON_GROUP.md#share-segment-styles-in-retained-c) [ButtonGroup guide](docs/BUTTON_GROUP.md) |
| 6 | Accordion / Collapsible | Immediate and retained C presenters support shared sizes, centered SVG indicators, responsive widths and per-trigger background, focus and cursor styles. The WASM Accordion uses a joined card with dividers after each section. Headless bridge tests and the workspace preferences example exercise copied styling, legacy queued events and opt-in single-open/collapse behavior. Python, JS/TS, Go and Rust expose the retained presentation features and queued callbacks with runnable preferences examples. Immediate C, retained C and the gallery include shared and per-item heading typography, expanded and disabled row boxes, responsive title wrapping and inset dividers. Retained C, Python, JS/TS, Go and Rust examples exercise those styles and queued events. Immediate C, retained C, the five language bindings and the gallery support hover, keyboard-focus and press title styles. Physical accessibility remains open. Retained C, Python, JS/TS, Go and Rust can poll typed expansion with the historical owner, start and end values, and input evidence. Each language builder also has an optional owner handler. [Retained events](docs/DISCLOSURE_EVENTS.md#retained-expansion-notifications) · [Disclosure guide](docs/DISCLOSURE.md#joined-groups-and-trigger-styles) · [Retained C and bindings](docs/BRIDGE_COMPONENTS.md#style-retained-accordion-and-collapsible-from-c) |
| 6 | RadioGroup / Radio | The opt-in C group presenter and WASM gallery crossfade marks while selection updates synchronously. Standalone C Radio keeps its shared-integer contract. The retained C bridge and all five language bindings expose both fades with existing queued events. Headless C and Chromium cover motion, reduced motion and settling. Immediate C supports rich descriptions and decorative content. Retained Item descriptions and the gallery expose the supporting text semantically. The C bridge and all five bindings support opt-in passive decorative children. Tests cover current rendering and the alpha.7 fallback. Immediate C, the C bridge, all five language bindings and the gallery support option tooltips with focused tests. Immediate C, the gallery, retained C and all five bindings support signed tab ordering with one stop per group. Headless tests verify the earlier-provider fallback. Alpha.8 includes these Radio additions. Alpha.9 adds shared C and WASM paint callbacks and standalone controlled select-only requests. Retained C and all five language builders add copied paint layers. The delivery forms use them, and headless checks verify selected, hovered, pressed, focused and disabled appearance, geometry, and older-provider fallback. Synchronous requests in the bindings and native preference observation remain open. [C guide](docs/RADIO_GROUP.md#style-the-group-and-its-options) |
| 6 | Stepper | The gallery switches axis as the preview shrinks or its type grows and demonstrates validation, indicator feedback, keyboard and touch. The new opt-in Wrapped Fill mode reflows labels in C, the gallery and retained C, Python, JS/TS, Go and Rust. Callers can probe it on installed providers. Alpha.16 ships optional Centered Fill in C, the WASM gallery and all five language bindings. Connectors follow actual marker geometry through reflow. Older providers can fall back to Wrapped Fill. Arbitrary child styling and native accessibility remain open. [Stepper guide](docs/STEPPER_NAVIGATION.md#wasm-gallery) |
| 6 | Rating | Alpha.9 C and WASM add shared sizes, custom SVG marks and colors, and hover preview that preserves the committed rating. Retained C and all five language builders expose copied configuration and shared SVG mask ownership while keeping queued scalar changes. Headless tests cover half steps, step-down, keyboard, touch and earlier providers. The feedback forms show how to update a label from the change callback. Platform accessibility remains open. [Rating guide](docs/NUMERIC.md#rating) |
| 6 | Pagination | C and the WASM gallery exercise shared sizes, responsive rows, a centered counter, configurable page budgets, icon-only arrows and scrolling ellipsis jump menus. C, the gallery and the retained bridge support localized hover hints on Previous/Next chevrons. Headless tests cover delayed mouse and pen hover, bounds, dismissal, and no hint on tap. Native and Chromium tests cover focus return, stale choices, the 100-page bound and mobile touch. The retained C bridge, Python, JS/TS, Go and Rust offer the extended options with the existing scalar event. Python, Node, Go and Rust headless checks also cover ordinary paging with the published alpha.6 bridge. Immediate C, retained C, the gallery and all five language builders support fractional custom heights with named-size restoration. Headless tests cover older and incomplete providers. Extended Pagination uses shared Button paint for hover, press, keyboard focus and open menus, with a current-page outline and pointer cursor. Chromium checks light and dark canvas pixels. These changes ship in alpha.7. Physical-device acceptance remains open. [Frame guide](docs/NUMERIC.md#pagination) · [retained C guide](docs/BRIDGE_COMPONENTS.md#configure-a-retained-pager-from-c) |
| 6 | Input / Textarea | Native regressions cover the caret and IME anchor at a full-width Textarea wrap. Headless Chromium checks Alt+Arrow word movement and selection across wraps. Single-line Input retains its existing Up/Down policy. Growing Input and InputGroup place the caret and selection in the current width. Chromium exercises resize with active preedit. Growing Textarea updates visual rows, auto-grow height and the IME caret inside an unclipped column with a resolvable width, including fitting grow caps and nested percentages inside a resolvable clipping ancestor. Pointer selection during a width-only resize uses the displayed rows before reflow. No-wrap Textarea reuses measured rows during viewport resize, verified on a 200,000-line document. Retained C and all five language builders expose Textarea width, row sizing, wrapping, read-only, Tab handling and a placeholder. Retained Input supports width, height, design size, read-only, alignment and a placeholder in C and all five language builders. Opt-in Styled C, retained C and the WASM Details preview support same-frame sibling-dependent widths with wrapping on or off and visible, hidden or auto-hide overlays on both axes. Tall viewports use ordinary frame capacity. The opt-in Styled path also reflows folds and inline tokens. Legacy immediate Textarea, active preedit with annotations and physical IME acceptance remain open. Keep new Editor features lower priority. |
| 7 | Notification | Immediate C, Root and retained C, Python, JavaScript, TypeScript, Go and Rust can opt into wrapped cards and a dedicated Close lane. The Root option also reports the next wake. Headless checks cover narrow layouts, dismissal and legacy presentation. One retained Button action per card is integrated and leaves the card open. Retained cards can opt into five-second auto-hide with hover/focus pause and one Close after exit. Linux private Xvfb exercises expiry in a quiet SDL run loop. Retained C and all five bindings offer named Body and Actions columns and an authored card shadow. Retained C and all five bindings also support fill, border and corner overrides. Retained C and all five bindings add Close Button state styling and embedded icon replacement. Retained C admits fitted Menu and DropdownButton actions in both named slots. Both provide typed commands, independent Close and headless input and ownership checks. The DropdownButton keeps its primary Click while the dropdown is open. More descendant families, built-in OS delivery, other native hosts and physical accessibility acceptance remain open. [Notification guide](docs/STATUS_COMPONENTS.md#notification) · [Retained example](docs/BINDING_BUILDERS.md#notification-cards) |
| 7 | Attachment | The opt-in C presenter and gallery fit long filenames and descriptions with one-line grapheme ellipsis, full semantic labels and independent typography. The card reserves space for progress and retry. Headless C verifies text geometry, action dispatch and the original entry points. Chromium verifies both orientations, small cards, real previews and independent actions. Retained C and all five language facades support copied metadata styles, lifecycle overrides, shared sizes and real RGBA previews. Retained C and the five language builders queue Open, Remove and Retry with input evidence. All five language builders dispatch these records to optional owner handlers and provide typed manual polling. Their upload workspaces exercise all three actions. Retained C and all five language builders support preview fallback, overlays, metadata and action slots with headless geometry and child-event checks. Removing configured Attachment and disclosure nodes now passes shutdown regression tests. The WASM gallery includes a copyable C card demonstrating all four slots. Physical accessibility remains open. [Attachment guide](docs/MEDIA.md#fit-file-names-and-descriptions) · [Retained events](docs/ATTACHMENT_EVENTS.md#retained-actions) |
| 7 | DatePicker / TimeField | Chromium covers localized historical date selection by keyboard and touch, including batches across year pages and popup focus return. The ordered TimeField gallery covers composition, preview-edge navigation and named accessible values. Physical native input and broader accessibility actions remain open. [DatePicker guide](docs/DATE_LOCALE_YEAR.md) · [Focus routing](docs/design/TIME_FIELD_FOCUS_ROUTING.md) |
| 7 | Chart / Plot | Chromium verifies continuous strokes and optional circular Line markers at desktop/mobile widths and 1×/2× display scales. Plot mouse/touch zoom and slow touch pan pass. The SDL_Renderer host verifies Shift-drag, anchored Ctrl-wheel and injected finger pinch in a hidden software window. Chromium verifies page handoff over disabled, horizontal-only and vertically bounded Plots. Linux headless tests exercise dispatch evidence and the legacy capture policy. Immediate C projects named Band and Point axis labels. The WASM deployments examples share scales across bars and axes and paint totals at the bar tips. The stacked example uses two C series, matching legend swatches, and an accessible breakdown. Physical touch and native ancestor handoff remain open. [Categorical axes](docs/PLOT.md#label-categorical-axes) |

### Component gaps to close

| Families / area | Outstanding acceptance scope |
| --- | --- |
| Controls | Configured Badge artwork has a direct C route and a retained C container. The strict gallery WASM build and full headless browser gate passed on artifact `f728908e`, including configured artwork and child activation. All 42 representative touch cases also pass. Python, JavaScript, TypeScript, Go and Rust expose configured authoring in alpha.5. Linux X11 Slider Value requests pass through the optional immediate C adapter and retained SDL shared provider. Physical screen-reader validation and default binding package delivery remain open. Immediate C can apply independent state fills to the Switch track and thumb in Draw V2, including with typed synchronous requests. Retained C copies the same palettes for ordinary Switches, Settings fields and keyed DataTable cells. Software and private-display SDL tests verify paint and the existing typed changes. Toggle shares state fills in immediate and retained C. The gallery demonstrates standalone and joined controls, and retained C can choose Ghost or Outline and control focus paint in keyed DataTable cells. [Toggle guide](docs/CONTROLS.md#style-the-toggle-surface-by-state) Checkbox adds the same state palette on the indicator across immediate and retained C. The WASM demo keeps distinct checked and mixed marks. Radio adds standalone and per-option indicator fills in immediate and retained C. The retained group can supply shared phases with local overrides. Typed Slider adds shared state fills for the track, fill and each inner thumb. The WASM gallery tests painting on both axes. Linear Progress has independent track and fill brushes in immediate and retained C. Retained C can animate values or show an indeterminate bar. Wider styling, size, alignment, icons, rounding and shadows across controls remain open. [Progress guide](docs/PROGRESS.md#style-the-track-and-fill) [Switch state fills](docs/CONTROLS.md#style-the-track-and-thumb-by-state) · [Retained C example](docs/BRIDGE_DRAW_V2.md#style-each-part-of-a-retained-switch) · [Checkbox fills](docs/CONTROLS.md#checkbox-indicator-fills) · [Radio fills](docs/RADIO_GROUP.md#style-the-indicators-by-state) · [Slider fills](docs/STYLED_SLIDER_MODEL.md#style-the-track-fill-and-thumbs-by-state) |
| Date/time/color | Immediate C DatePicker has locale formatting, bounds and typed changes for single dates and ranges, with Calendar forwarding, presets and clear. Base and Styled C report typed popup edges for standard dates, preset/clear and DateTime. The gallery exercises each route. Retained C supports inclusive ranges and reports typed range changes and opt-in popup events in both modes. The runnable appointment example covers both. Retained C Calendar and DatePicker support built-in locales. DatePicker adds copied patterns, shared sizes and minimal or focus-ring styling. Headless tests verify historical navigation and canonical events. Retained C adds copied presets by mode, optional Clear and focused Delete. Headless tests verify pointer, keyboard and accessibility activation and queued event order. Retained C adds optional localized numeric entry with atomic range commits and the usual typed queue. Headless tests verify rejected drafts, popup event order and SDL clipboard shortcuts. Retained C mounts civil DateTime with typed date/time changes, precision, preset and clear actions, and copyable example. Short DateTime popups preserve presets and time controls with a styled vertical scrollbar. Headless native tests verify scroll, focus reveal and event ordering. The WASM gallery exercises wheel and touch in short windows. Date-only single, range and preset popups share responsive scrolling. Headless native and Chromium tests cover short-window selection, preset reachability and value-before-close ordering. [DateTime appointment](docs/DATE_TIME_PICKER.md#schedule-an-appointment-in-retained-c) [Retained date entry](docs/DATE_LOCALE_YEAR.md#pair-a-retained-datepicker-with-a-text-field) [Presets and Clear](docs/DATE_PICKER_ACTIONS.md#add-presets-and-clear-to-a-retained-datepicker-in-c) [Locale guide](docs/DATE_LOCALE_YEAR.md#localize-a-retained-picker-or-calendar-in-c) Retained C Calendar, DatePicker and DateTime support copied date bounds and blackout spans across input, presets and owner writes. [Availability guide](docs/DATE_LOCALE_YEAR.md#restrict-dates-in-retained-c) Foreign range and popup events follow the C work. [Retained ranges](docs/BRIDGE_VALUE_NOTIFICATIONS.md#pick-a-date-range-in-retained-c) Immediate C DateTime reports applied civil date/time changes. All three immediate C DatePicker variants share optional trigger and clear-button sizes, minimal paint and a focus-ring setting. The WASM gallery combines named sizes and appearance with localized value patterns and existing typed events. The gallery demonstrates localized single-date and atomic range entry. Picker Escape restores month or year focus before a later key closes the popup. Ignored Escape preserves queued preset and time edits. Time ranges and broader locale and accessibility acceptance remain open. [Picker events](docs/PICKER_EVENTS.md#date-picker-selected-dates) · [Display patterns and trigger styling](docs/DATE_LOCALE_YEAR.md#set-the-trigger-size-and-appearance) |
| Overlays | Retained C styles the Popover panel and its conditional shadow target. Immediate C supports model-owned open state and typed dismissal requests. Retained C Sheet supports configurable placement, sizing, dismissal, motion and fixed Header and Footer Rows with ordinary child events. Immediate and retained C style its panel and backdrop, inset its viewport and offer persistent nonmodal input. Styled Root mounts that composition with fixed regions and panel-aware notifications. Immediate and retained C HoverCard support shared popup paint, eight clamped anchors and opt-in keyboard focus ownership. Tab can leave an interactive card. Closing with focus inside restores the eligible trigger. Retained C also supports tap-to-toggle from accepted Button actions and two outside dismissal policies. Headless tests cover cancelled touch, queue saturation and injected SDL finger events. Physical touch and binding wrappers remain open. Immediate C and the gallery support fitted Tooltip content, shortcut hints and a managed group with scheduled reveal and animated handoff. A mixed pointer and focus-trap policy, direct composed Sheet replacement, Dialog host lifecycle and physical accessibility remain open. A nested Popover can claim Escape while its trigger retains focus. Structural C scopes pass it to an owning ancestor and rejection keeps the original target. Base and Styled C, the retained C bridge and headless WASM cover this route. Styled single and multi Combobox also close suggestions before the enclosing dialog, preserving query focus and selection. Headless C verifies custom Base scope and IME behavior. Interactive HoverCard can opt into the same Escape ownership in immediate and retained C. The WASM dialog preview covers desktop and tap mode. Nonmodal single and multi Select and flat Menu can dismiss from the focused trigger before the dialog. Hierarchical Menu and DropdownButton preserve the root on repeat or dismissal opt-out. Retained Popover, HoverCard and Tooltip withdraw on parent close and at the start of an animated Sheet exit. Broader cross-family Escape and focus scenarios remain open. [Select in a dialog](docs/CHOICE.md#use-select-inside-a-dialog) · [Menu Escape](docs/MENU_EVENTS.md) · [Routed HoverCard](docs/HOVER_CARD_EXTENDED.md#dismiss-a-card-before-its-parent-dialog) · [Combobox](docs/CHOICE.md#use-combobox-inside-a-dialog) · [Nested Escape](docs/POPOVER_ANCHORS.md#dismiss-a-nested-popover-before-its-parent) [Controlled Popover](docs/POPOVER_ANCHORS.md#control-open-state-in-c) · [Sheet styling](docs/SURFACES.md#style-a-sheet-panel-and-backdrop) · [Retained HoverCard](docs/HOVER_CARD_EXTENDED.md#compose-an-interactive-card-in-retained-c) · [Managed Tooltip](docs/CONTENT.md#coordinate-tooltips-for-a-set-of-controls) |
| Tables | Retained static Table supports passive and live cell composition. Broader layout and native accessibility verification remain open. DataTable has keyed body Buttons, Checkboxes, Switches, Toggles and single-line Inputs with independent focus and events. [The C inbox](docs/BRIDGE_COMPONENTS.md#edit-a-keyed-datatable-cell-in-c) saves keyed drafts on Enter and offers a [checked workflow Select](docs/BRIDGE_COMPONENTS.md#choose-a-value-in-a-keyed-datatable-cell). Retained C can claim one near-end request, append copied rows or cancel by request ID. The offline example covers retry, delayed responses and keyed viewport preservation. The host owns the remote transport and service cursor. An optional summary footer stays fixed below the body. Immediate and retained C expose header row hierarchy, column spans and logical grid positions. The WASM gallery mirrors that structure. A [retained live footer](docs/TABLE.md#keep-datatable-actions-in-the-footer) mounts ordinary controls and keeps Archive selected visible in the inbox example. A [retained live body cell](docs/BRIDGE_COMPONENTS.md#compose-controls-in-a-keyed-datatable-cell) can hold a Row of independent controls, with stable address and state across sorting and column reorder. A composed Select keeps its own portal, typed changes and trigger and popup shadows alongside sibling controls. Composed Combobox adds a sized query field and typed query and selection, with a team assignment example. Headless tests cover options beyond the pane, stale option input during loading and IME retirement on pane scroll. Retained live cells also accept Menu and DropdownButton. Typed commands resolve the stable row key, and popup targets retire when a keyed snapshot or scrolling moves the cell. [Cell commands](docs/BRIDGE_COMPONENTS.md#put-a-command-menu-in-a-keyed-datatable-cell) Live keyed cells also mount DatePicker and DateTimePicker. Both use a nonmodal calendar outside the cell, preserve values through suspension, and suppress stale input during movement. [Calendar cell guide](docs/BRIDGE_COMPONENTS.md#schedule-a-date-in-a-keyed-datatable-cell) A cell ColorPicker starts with an XS palette, keeps its own typed notices, and retires the popup on motion or loading. [ColorPicker cell guide](docs/BRIDGE_COMPONENTS.md#edit-a-color-in-a-keyed-datatable-cell) Immediate Base and Styled C bind borrowed sparse row windows with logical geometry and typed events for loaded rows. Retained sparse data, physical scrolling and screen-reader acceptance remain open. [Summary footer](docs/TABLE.md#add-a-fixed-datatable-summary) [C paging guide](docs/BRIDGE_COMPONENTS.md#load-another-datatable-page) |
| Messages | Retained C supports named slots with regular child controls. MessageScroller accepts rich and legacy rows, preserves the viewport on opt-in inserts, removals and moves, and exposes a typed Change for offset and following policy. Retained C supports atomic range splicing for page loads, replacement and trimming. Headless C verifies stable surviving rows, capacity, failure and child events. Immediate and retained C style the jump Button with standard paint phases, solid or gradient fills, custom text and icon, and unchanged scroll events. Chromium verifies touch return to latest. Jump tooltips, physical screen reader checks and language wrappers remain open. [Jump styling](docs/MESSAGE.md#style-the-built-in-jump-button) [Conversation example](docs/MESSAGE.md#compose-a-conversation-in-retained-c) |
| Charts/plots | Retained C supports all seven Chart models, stock and custom pointer tooltips, opt-in typed datum activation, and copied category density, grids and value-axis placement. Immediate and retained C can fit measured category and value captions independently to the current chart size. Retained Plot supports numeric, Band and Point axes, automatic or authored ticks and grid, pan, zoom and reset, historical picks, and mouse or pen tooltips with stock coordinates or custom rows. Its vertical and horizontal bars use clipped body targets and keep original source coordinates in typed events. [Retained bars](docs/PLOT_INTERACTIONS.md#show-retained-plot-samples-as-bars) Linear, Natural and Step After lines and areas keep the point targets with optional dots. Natural Area applies even-odd fill to folded curves. [Connected marks](docs/PLOT_INTERACTIONS.md#connect-retained-plot-samples) Both offer one opt-in Tab stop and readout for source-order browsing. Headless tests exercise typed Enter, Space and targeted Core accessibility Activate alongside pointer picks. Immediate and retained C compose Checkbox legends for Line, Area and Radar. The WASM example verifies touch and visible-series pixels. [Chart legends](docs/CHART.md#compose-an-interactive-series-legend) Keyed retained Plot series combine dots, bars, lines and areas and keep datum identity across reorder. A Checkbox can hide a series without changing the domain. [Keyed series](docs/PLOT_INTERACTIONS.md#combine-series-in-one-retained-plot) Grouped bars and signed stacks share body picking and preserve raw source values. [Retained bar layouts](docs/PLOT_INTERACTIONS.md#group-or-stack-retained-bars) Touch long-press hover, arbitrary category keys, automatic tick formatting, broader legend behavior, motion and physical input acceptance remain open. [Plot viewport](docs/PLOT_INTERACTIONS.md#add-a-viewport-to-a-retained-plot) · [Plot tooltips](docs/PLOT_INTERACTIONS.md#customize-the-retained-pointer-tooltip) · [Axis labels](docs/PLOT_INTERACTIONS.md#label-retained-plot-axes) · [Chart axes](docs/CHART.md#configure-axes-on-a-retained-chart) · [Chart dashboard](docs/CHART.md#open-details-from-a-retained-chart-datum) |
| App structure | Carousel arrows and pagination honor Disabled in native and WASM tests. Horizontal touch yields vertical page pans. Sidebar has native and Chromium proof for pinned clipping, proportional scroll/drag and focus reveal on mounted rows. Carousel has viewport-relative slide sizing and optional wrapping on both axes in immediate C, retained C and language builders, and the WASM gallery. Retained arrows and wrapping slide markers share Carousel selection events, accept passive custom content and use the shared design scale. Content-sized slides settle on both axes in immediate and retained C, the gallery, and the language builders. Retained apps can freely place ordinary Carousel navigation buttons with shared snap rules and events. [Retained C Dock](docs/DOCK.md#open-and-close-panels-in-retained-c) can open, rename and close live tabs while preserving occupied splits. It can [restore a saved layout](docs/DOCK.md#save-a-retained-workspace) by recreating Item keys before first paint. Tabs can queue [close requests](docs/DOCK.md#confirm-before-closing-a-retained-tab) for an app-owned confirmation. Retained Dock Items can mount live toolbar Rows above their bodies. The workspace refreshes a report summary with an ordinary Button and keeps toolbar state through split and tab moves. Headless C verifies inactive and clipped actions, disabled state, teardown and unchanged roster serialization. [Panel toolbars](docs/DOCK.md#add-actions-to-a-retained-panel-toolbar) Retained C Dock fills either axis and resolves root layouts with known siblings from the first frame, including an expanded or compact Sidebar. Other bounded containers clip and settle after measurement. [Dock fill sizing](docs/DOCK.md#fill-the-available-space-in-a-retained-workspace) Retained C Items can place Maximize in the toolbar, menu, both or neither. The actions menu can offer Close in place of the tab button, using the same confirmation queue. [Built-in panel controls](docs/DOCK.md#place-the-built-in-panel-controls) Retained toolbar Rows can mount Input, Select and Combobox. The workspace renames tabs on Enter and filters Activity. Headless C verifies portaled options, clipping and retirement of stale IME on pane moves. [Toolbar editing](docs/DOCK.md#edit-or-filter-from-a-retained-panel-toolbar) The SDL_Renderer host and retained C can guard window close and quit with a copied request and an app-owned confirmation. Private X11 verifies both loop modes, decline and retry, the full widget queue and legacy close. The Dock workspace uses the same Dialog for panel and window decisions. [Close guard](docs/ROOT.md#confirm-before-closing-a-native-window) Dock toolbars also mount Menu and DropdownButton with copied Item commands and independent primary actions. The Reports example refreshes its overview or resets the counter. [Toolbar commands](docs/DOCK.md#add-a-command-menu-to-a-retained-panel-toolbar) Additional Dock editor and popup kinds, broader Sidebar composition and platform accessibility, and remaining Root window services stay open. Sidebars with fixed heights work inside composed Dialogs in Styled Root and retained C. Styled C supports percentage and grow widths in the Dialog Body column and beside changing siblings in a Row, with pinned regions and independent scroll through resize. Zero height fills the inner height of a direct fixed-height Row in Styled C. Intrinsically sized parents require an explicit rail height. Retained C supports pixel extents and nested Escape and focus return with a pinned picker. [Nested layout guide](docs/SIDEBAR.md#put-a-sidebar-inside-a-composed-dialog) Verify composed apps. |
| Settings | Localized search and compact layout preserve splitter state. Immediate C and WASM compose Markdown beside standard fields. Retained C supports passive Markdown and live Button, Checkbox, Switch, Toggle, Input, Select, Combobox, Menu, DropdownButton, DatePicker, DateTimePicker and palette ColorPicker descriptions with independent events and focus clipping. Immediate and retained C can virtualize group content, jump to unmeasured groups and preserve the scroll anchor through reflow. Native headless checks cover offscreen reset, menus and keyboard navigation. The 48-workspace WASM example tests wheel and touch navigation, search and activation. Input, Select and Combobox preserve their values through viewport changes and reset. [Searchable sample chooser](docs/SETTINGS.md#search-for-a-sample) Other popup and editing kinds, and language coverage for descriptions and virtualization, remain open. [Editable preview](docs/SETTINGS.md#compose-an-editable-preview-in-a-retained-description) [Help action example](docs/SETTINGS.md#add-a-help-action-to-a-retained-field) [Virtual Settings](docs/SETTINGS.md#virtualize-a-long-settings-page) · [Retained Settings](docs/SETTINGS.md#virtualize-a-retained-c-settings-page) · [Layout](docs/SETTINGS.md#fit-settings-to-a-parent-layout) |
| Command | Retained C supports owned header, footer and empty content, loading state, and opt-in Escape requests. A composed Dialog can fit a full-width palette and let the app decide whether to close. Headless checks cover responsive rows, keyboard scope, FIFO ordering and trigger focus return. Retained C can also compose passive result rows with stable Item identity. Immediate C can use app action IDs for typed dispatch and focus-scoped shortcuts with global fallback. Headless C checks input evidence and callback order. The WASM palette applies the same queued demo action from a row or the host shortcut. Retained C can copy a resolved Kbd hint and an app action ID into an Item and dispatch the ID from the existing queue after step. Immediate C measures custom rows at their current width when panes declare their minima and grow weights. The workspace gallery stacks its details pane at narrow widths. A named Dialog Body stays valid with zero-width results and restores their bounds on resize. Intrinsic widths supplied by later siblings still need a follow-up for custom heights. Retained C can hide search, accept app-filtered results, or remove the frame. The workspace example runs both new presentation modes. Headless checks cover retained focus handoff, stale IME and key input, action ordering, and stable Item identity through result refresh. Retained C can insert or remove passive separators between direct results and groups. Headless checks cover collapsed separators after filtering, unchanged action paths, semantic option counts and the shared row cap. Retained C highlights and reveals a suggested Item silently and can focus the query or quick-action palette after layout. Headless checks cover clipped targets, modal focus admission, omitted palettes, virtual scrolling and real input ordering. Immediate C can suppress stale confirmation when a selected action retires the palette owner. The WASM Dialog closes after Command returns. Immediate and retained C inherit font family, style, size, line height and ordinary foreground. The search, caret and result geometry resize together. Intrinsic widths and more granular typography controls remain open. [Action owner lifetime](docs/COMMAND.md#retire-an-action-owner) [Highlight and focus](docs/COMMAND.md#set-the-highlight-and-focus-in-retained-c) [Result separators](docs/COMMAND.md#divide-retained-command-results) [Presentation modes](docs/COMMAND.md#choose-a-quick-action-or-app-filtered-palette-in-retained-c) [Retained actions](docs/COMMAND.md#dispatch-retained-actions-after-the-step) [Host action guide](docs/COMMAND.md#connect-a-palette-to-your-apps-actions) [Command guide](docs/COMMAND.md#handle-escape-in-a-retained-command-dialog) |
| Text/editing | TextView parser/plugins/selection/typography and Textarea behavior. Questionnaire batched input and confirmation have native regressions. Its remaining work includes styling, localization, nested-root integration and accessibility. Editor expansion remains lower priority. |
| Video/audio/speech | Verify physical audio and media lifecycle on advertised hosts, and expand native codec coverage. Keep browser decoding, native dummy audio and physical audio output as separate checks. |
| Every other family | Track known demo regressions and documented limitations. Full end-to-end comparison with the frozen baseline is deferred. |

For each changed path, verify applicable state ownership, callbacks and
results, keyboard, pointer and touch input, focus and semantics, visual states,
responsive bounds, omission and resource lifetime. Record justified
nonvisual and host exceptions. Apply the same coverage family by family
when the deferred frozen-baseline audit resumes.

### Reported regressions: closure checklist

These groups remain open until existing fixes are reconciled with regression
coverage and the deployed gallery. This is an acceptance checklist, not a claim
that every listed defect still reproduces.

- [ ] **Alignment and sizing:** button/control text, Accordion caret, Avatar initials,
  Pagination counter, Select label, Tooltip, DatePicker, AlertDialog and HoverCard
  content sizing; all applicable size tokens, including Attachment layout.
- [x] **DatePicker gallery deployment acceptance** · Headless Chromium verified
  dates and ranges, presets and Clear, and civil DateTime on Pages revision
  `72cea9ad6` with desktop pointer and emulated touch.
  [Deployment evidence and commands](docs/validation/website-redesign-2026-12-02.md#deployed-datepicker)
- [x] **Attachment, Resizable and VideoPlayer gallery deployment acceptance** ·
  Pages revision `fe57f68dc` passed 62 Attachment sizing cases and 24 Resizable
  drag cases. VideoPlayer passed decoding, seek, sound controls and player-only
  fullscreen in headless Chromium.
  [Deployment evidence and commands](docs/validation/website-redesign-2026-12-02.md#deployed-attachment-resizable-and-videoplayer)
- [ ] **Images and presentation:** real Attachment/Image previews, avatar stack,
  semantic Alert/Bubble variants, reusable Message demo, Notification action/close
  spacing and Markdown code blocks.
- [ ] **Input and selection:** Radio exclusivity, Rating stars, Stepper behavior,
  Calendar icons, locale/year selection, full-width Select/Combobox/Command,
  InputGroup wrapping and text navigation/scrolling regressions.
- [ ] **Layout and navigation:** working Resizable/Dock/VirtualList demos, Sidebar
  clipping, bounded Tabs scrolling/overflow button, meaningful Toolbar find and
  Theme demos, native TitleBar capability/fallback, gallery scroll preservation.
- [ ] **Data and motion:** DataTable sorting and consistent scrolling,
  alternate/header backgrounds, Chart line quality, Plot pan/zoom/pinch,
  Progress and Sheet animation, optional scrollbar appearance only where useful.
- [ ] **Media:** reusable player plus base video surface; visible seek controls,
  video-only fullscreen, audible playback and documented host support.

## Validation and delivery gates

- [ ] Keep all 78 entries in [the feature ledger](docs/gpui-parity.json)
  and record the behavior and limits of changed APIs. Record shipped subsets
  and omissions in [binding coverage](docs/binding-coverage.json).
- [ ] Warnings, meaningful regressions, legacy compatibility, capacity/failure/
  lifetime tests and applicable CI checks pass on the integrated revision.
- [ ] Generated distributions, source metadata and consumer skill are fresh.
- [ ] Native Linux tests use `python scripts/test_local.py --build-dir build`;
  browsers run headless. No automated windows on the maintainer’s desktop.
- [ ] [Platform evidence](docs/PLATFORM_MATRIX.md) distinguishes compile, runtime
  and physical GPU/OS/assistive-technology acceptance; unsupported checks stay deferred.
- [ ] Performance and memory claims have reproducible evidence and limitations.
- [ ] Exact release artifacts, provenance, checksums, installed examples and
  deployed website revision verified before declaring delivery complete.

Historical source evidence and remaining acceptance:

| Slice | Evidence | Still required |
| --- | --- | --- |
| December 4 local integration | Source tree `1128d7731` builds with warnings as errors. Private Xvfb passes all 867 configured Linux checks across two runs, with installed fonts for the three fixture-dependent cases. Separate checks cover retained Textarea reflow, keyboard scrolling, ordered TimeField taps, TextView reading position, workspace layout and touch editing. Headless Chromium passes the focused Scrollable, TimeField and TextView suites and all 49 touch cases. The working tree passes the formatting check that failed on `main`. | Integrated in the signed batch through `de6e742fc`. Physical input, assistive technology and GPU acceptance remain open. [Hosted qualification](https://github.com/mattmezza/cui/actions/runs/47389331296) |
| Working C API branch | `0528116ac` passed all 816 configured Linux checks in private Xvfb, including the native starter and its independent consumer. The default WASM gallery passed headless Chromium. All 128 displayed C excerpts compile. [Integration evidence](docs/validation/c-api-integration-0528116ac.json) | Hosted workflow, optional Regex gallery profile, physical acceptance and release checks remain open. |
| Combined C API worktree | All 816 private-Xvfb tests pass after a strict 935-step build. The default and Regex-enabled WASM galleries pass the full headless suite and compile all 128 displayed C excerpts. The linked Regex fixture and gallery IME checks also pass. [Local qualification](docs/validation/c-api-combined-4eca8f53e.json) | Integrated locally in `4dd7674e5`. Hosted delivery and physical acceptance remain open. |
| Signed C API gallery | `40ceb7983` passes the default gallery's headless Chromium suite, including 80 stories and all 133 displayed C excerpts. The downloadable native starter verifies against 508 payload hashes and has the source manifest's exact 78 entries. [Gallery evidence](docs/validation/c-api-gallery-40ceb7983.json) | Verify the revised site's exact release build and deployment. |
| Signed C API Linux build | The strict build completes. The first private-Xvfb run passes 816 of 820 checks, including the extracted native starter consumer. A second run passes the repaired usage-guide check and all three probes that initially lacked font fixtures. [Linux evidence](docs/validation/c-api-linux-40ceb7983.json) | Hosted CI, installed release artifacts and physical acceptance remain open. |
| Composed dialog keyboard reveal | The baseline fixture reproduced an offscreen focused Button. All 20 focused private-Xvfb checks pass with the fix. Dialog and AlertDialog reveal the next or previous Body control on Tab, preserve manual scroll while focus is unchanged, and use current geometry if a child moves during resize. The Footer stays fixed. The Root fixture also passes on WASI from the generated single headers. [Fixture](tests/unit/test_root_dialog_composition.c) · [Guide](docs/DIALOG_COMPOSITION.md) | Hosted gallery and physical assistive-technology acceptance remain open. |
| Composed dialog backdrops | Immediate and retained C support default, custom and clear backdrops for Dialog and AlertDialog. Clear preserves modal focus and dismissal. The strict build passes 15 focused private-Xvfb checks. The default WASM gallery from tree `a4ff66b00` passes the full headless Chromium suite, compiles all 132 displayed C excerpts and verifies both backdrop demos with touch at 390 px and 2× density. [Guide](docs/DIALOG_COMPOSITION.md#set-the-modal-backdrop) | Hosted deployment, foreign authoring and physical acceptance remain open. |
| Retained surface popup retirement | Reproduced a stale Select popup after Dialog close. The strict build now passes 24 focused private-Xvfb checks, including Dialog, AlertDialog, Sheet and Popover close with Select, Combobox, Menu and DropdownButton children. Old option bounds cannot change the value during close. Animated Sheets dismiss child menus on exit and Escape still returns focus from a reopened popup to its trigger. [C fixture](tests/unit/test_bridge_dialog_composition.c) · [Guide](docs/DIALOG_COMPOSITION.md#place-a-choice-or-menu-in-the-footer) | Other nested popup kinds and physical input acceptance remain open. |
| Retained calendar and color popup retirement | Tree `70daf9650` passes 21 focused private-Xvfb checks after a strict build. DatePicker, date ranges with actions, DateTimePicker and palette ColorPicker preserve applied values and emit only the parent Close on parent dismissal. Tests reject stale selections, cover picker reopening attempts during Sheet exit and preserve typed Escape notices after reopening. [C fixture](tests/unit/test_bridge_dialog_composition.c) · [Picker events](docs/PICKER_EVENTS.md#datepicker-popup-events) | Additional nested surface combinations and physical input acceptance remain open. |
| Retained anchored popup retirement | Tree `6e60b3fef` passes all 28 focused private-Xvfb checks after a strict build, including the SDL HoverCard and Popover checks. Six new cases cover nested Popover, HoverCard and Tooltip in Dialog, AlertDialog, Popover and animated Sheet. Stale child actions are rejected, parent Close restores focus, and fresh child Escape or dismissal requests work after reopening. [C fixture](tests/unit/test_bridge_dialog_composition.c) · [Guide](docs/DIALOG_COMPOSITION.md#place-a-choice-or-menu-in-the-footer) | Physical input acceptance remains open. |
| Retained Chart axes | Tree `fbee0d9c5` passes 16 focused private-Xvfb checks after a warnings-as-errors build. Tests cover category count and stride across four Cartesian models, grid pixels, inside and outside value labels, copied options, legacy defaults and pointer evidence from the previously painted gutter. The C dashboard and strict C11 guide excerpt pass. [Chart guide](docs/CHART.md#configure-axes-on-a-retained-chart) · [C fixture](tests/unit/test_bridge_chart_model.c) | See the category and value fitting rows below for subsequent work. |
| Chart category label fitting | Tree `6453921d1` passes 16 focused private-Xvfb checks with a warnings-as-errors build. Native tests cover four Cartesian families, both Bar orientations, explicit-density precedence and retained resizing. Chromium verifies that Line and Area keep the endpoints and restore labels after a 1280-to-390-to-1280px resize at 2× density. Both other Chart browser suites and the gallery excerpt compile gate pass. [Guide](docs/CHART.md#fit-category-labels-as-a-chart-resizes) | Deployment remains open. See the value-axis fitting row below. |
| Chart value label fitting | Tree `48d705246` passes 16 focused private-Xvfb checks after a warnings-as-errors build. Native tests cover narrow and wide axes, both horizontal Bar directions, retained sizing, unchanged tick formatting and raster revision. Three headless Chart suites pass. The gallery checks dense Line, Area and Bar axes at 390px and 2× density. [Guide](docs/CHART.md#fit-value-labels-along-an-axis) | Full release qualification remains open. |
| Retained Notification title editor | The warnings-as-errors build and 12 focused private-Xvfb checks pass. The Reports example applies a title with an inline Save action. The fixture checks both slot roles, width caps, narrow layout, copied Submit, targeted addon activation and draft retention across reopen. [Guide](docs/NOTIFICATION_COMPOSITION.md#edit-a-title-in-retained-c) | Language builder acceptance and release delivery remain open. |
| Retained responsive panes | The warnings-as-errors build and 25 focused private-Xvfb checks pass, including the source package and both widths of the runnable C workspace. The fixture verifies exact-fit stacking, nested widths, first-frame Textarea wrapping, preserved focus and one typed edit. The generated docs and API index include the new setter. [Guide](docs/RESPONSIVE_LAYOUT.md#stack-retained-panes-when-they-no-longer-fit) | Physical live-resize acceptance and language builder authoring remain open. |
| Button typography | All 22 focused private-Xvfb checks pass with warnings treated as errors. Native Inter verifies tracked ellipsis and glyph rasterization. Retained ButtonGroup preserves joined bounds and ordered Click and Change during a typography update. Headless Chromium verifies the larger dialog action face and centered placement through resize. [Guide](docs/BUTTON.md#share-typography-with-the-surrounding-ui) | The language builders keep their existing typography options. |
| Choice label typography | Focused private-Xvfb checks cover inherited family, weight and line height, named size precedence, wrapped Toggle labels, indicator geometry and input during resize. Headless Chromium verifies the scaled WASM Dialog Checkbox at both widths. [C fixture](tests/unit/test_control_label_typography.c) · [Retained C fixture](tests/unit/test_bridge_input_layout.c) | The language builders keep their existing text defaults options. |
| Rating and ButtonGroup styling | The warnings-as-errors build and 17 focused private-Xvfb checks pass, including both runnable C examples and the package source test. The rebuilt WASM Rating passes desktop and 390px touch checks in headless Chromium. [Shared sizes](docs/DESIGN_SIZES.md#retained-c-controls) | New usage is documented for C. Release delivery remains open. |
| Retained Dock toolbar palette | The strict build and 17 focused private-Xvfb checks pass. The Reports workspace updates its accent from the ordinary RGBA event. The retained fixture covers touch, Escape, accessibility, outside focus, and stale edit retirement after a tab switch, move, clip or disable. [Guide](docs/DOCK.md#pick-a-color-from-a-retained-panel-toolbar) | The language builders keep their existing Dock subset. |
| Retained Chart point activation | The strict build and 16 focused private-Xvfb checks pass. Mouse, pen, touch, keyboard and targeted accessibility actions report the original visible series slot in Line, Area and Radar. Tests cover queue order, model replacement, visibility, disabled state, failed presentation and the runnable C dashboard. [Guide](docs/CHART.md#activate-a-retained-series-point) | The five language builders keep the scalar subset. Hosted and physical checks remain open. |
| Chart series legend | The working branch passes 17 focused private-Xvfb checks after a warnings-as-errors build. Three headless Chromium suites pass, including touch, checked states and visible-series pixels in Line, Area and Radar at 390px. The retained C example and all 133 gallery C excerpts compile. [Guide](docs/CHART.md#compose-an-interactive-series-legend) | Deployment remains open. Plot legends and foreign Chart authoring remain separate work. |
| Retained Plot categorical axes | Tree `1a15f505d` passes 14 focused private-Xvfb checks after a warnings-as-errors build. Tests cover Band and Point placement, reversal, owned labels, resize, zoom, touch picks, numeric restoration and the runnable C example. The local website renders the guide and API index. All 20 existing Plot interaction and categorical mark cases pass in headless Chromium. [Guide](docs/PLOT_INTERACTIONS.md#use-band-or-point-categories-in-retained-c) | Retained mark expansion, language builders and physical acceptance remain open. |
| Retained Plot bars | All 14 focused Linux checks pass in private Xvfb after a warnings-as-errors build. Tests cover vertical and horizontal bars, Band thickness through resize and zoom, reversed and log10 scales, hover, overlapping touch picks, Core accessibility and a historical pick when switching back to dots. The runnable dashboard and C guide excerpt pass. The local website renders the guide and API index, and all 20 existing Plot browser cases pass headlessly. [Guide](docs/PLOT_INTERACTIONS.md#show-retained-plot-samples-as-bars) | Multiple retained series, stacking, physical input and release delivery remain open. |
| Retained Plot lines and areas | All 17 focused Linux checks pass in private Xvfb after a warnings-as-errors build. Software pixels verify lines between offscreen endpoints through pan and zoom, clipped Area fill on both sides of the baseline, reversed and categorical X, Step After, and log10 gaps. Typed pointer and accessibility events keep original source data. The C examples and strict guide excerpt pass, and the 20 existing WASM Plot cases pass in headless Chromium. [Guide](docs/PLOT_INTERACTIONS.md#connect-retained-plot-samples) | Retained stacking and grouped bars remain open. The browser cases exercise immediate C gallery stories. |
| Retained Plot Natural curves | Warnings-as-errors build and all 19 focused private-Xvfb checks pass. Software pixels cover a cubic between offscreen endpoints after zoom, extreme projection, reversed X, log gaps, and single-blend even-odd Area fill across folds. The retained C example also runs with categorical axes. [Guide](docs/PLOT_INTERACTIONS.md#connect-retained-plot-samples) | Multiple retained series, stacking, legends and physical acceptance remain open. |
| Retained Plot keyed series | Headless C verifies mixed mark paint order, copied labels and styles, pen tooltip keys, historical touch picks, keyboard and Core accessibility activation, and stable inspection across reorder. The categorical workspace exercises a Checkbox legend. [Guide](docs/PLOT_INTERACTIONS.md#combine-series-in-one-retained-plot) | Broader legend layouts and physical acceptance remain open. |
| Retained Plot bar layouts | Headless C verifies sparse grouped lanes, Band clipping and reversal, signed stacks with a shared baseline, horizontal log scales and raw values in tooltip and historical picks. The C workspace runs both layouts and exercises the Forecast Checkbox. [Guide](docs/PLOT_INTERACTIONS.md#group-or-stack-retained-bars) | Hosted qualification, foreign authoring and physical touch remain open. |
| Retained Plot pointer tooltips | Tree `ea5ea45ce` passes 13 focused private-Xvfb checks, including the Chart and Plot regressions, C workspace and generated skill contract. The guide excerpt compiles with strict C11 warnings. Tests verify copied text, typed mouse and pen hits, modal gating, 32 rows and recovery from overflow. Both shared Chart tooltip suites pass in headless Chromium. [Plot guide](docs/PLOT_INTERACTIONS.md#customize-the-retained-pointer-tooltip) · [C fixture](tests/unit/test_bridge_plot_viewport.c) | Retained foreign authoring and physical input acceptance remain open. |
| Pinned Sidebar editors | Working source on `0528116ac` builds with warnings as errors and passes all 816 configured Linux checks in private Xvfb. The Harbor Workspace example and strict C guide excerpt pass. The generated docs, SDK mirrors and agent skill pass their checks. [Headless cases](tests/unit/test_bridge_sidebar_slots.c) | Verify the hosted and physical routes. Fixed-size nesting in composed Dialogs is covered by the layout follow-up. |
| Nested Sidebar layout | Styled Root verifies first-frame percentage and grow widths, changing sibling widths, and height fill in a padded fixed-height Row. Resize keeps pinned regions in place, updates the scroll range and hides the bar when all content fits. All 31 focused private-Xvfb checks pass. The same Root fixture passes on WASI against the generated single-header distribution. Rebuilt Chromium Sidebar and Root checks pass. [Root fixture](tests/unit/test_root_dialog_composition.c) · [Core fixture](tests/unit/test_scroll_layout_contract.c) · [C bridge fixture](tests/unit/test_bridge_sidebar_slots.c) | Use explicit heights in intrinsically sized parents. Hosted qualification remains open. |
| Command in a narrow Dialog Body | The new fixture reproduces a Core layout failure before the fix, then verifies collapse, re-expansion and quiet callbacks with explicit widths and widths set by a sibling. All 30 focused private-Xvfb checks pass. The same Command fixture passes with the generated single-header distribution on WASI. The rebuilt default gallery passes the focused desktop and mobile Command checks in headless Chromium. [Command fixture](tests/unit/test_command.c) · [Core fixture](tests/unit/test_scroll_layout_contract.c) | When a later sibling determines a custom row's width, its height settles on a follow-up frame. Hosted qualification remains open. |
| Responsive Command panes | Native headless checks cover first-frame widths, stacking, collapsed rows, callback counts and pointer activation after reflow. Headless Chromium verifies the inline layout at 1280 and 390 pixels, the first modal frame, pointer and touch activation, and a compilable gallery example. [C fixture](tests/unit/test_command.c) · [Browser fixture](tests/web/test_choice_panel_width.py) · [Guide](docs/COMMAND.md#put-a-palette-beside-a-flexible-panel) | Intrinsic sibling widths settle on a follow-up frame. Hosted qualification remains open. |
| Command owner retirement | Native headless checks cover retirement during dispatch, multiple Enter events, Base results, input evidence and ordinary confirmation in a fresh generation. The headless Chromium gallery confirms that a Dialog action closes its session once, skips stale confirmation and opens a fresh palette. [C fixture](tests/unit/test_command_events.c) · [Browser fixture](tests/web/test_choice_panel_width.py) · [Guide](docs/COMMAND.md#retire-an-action-owner) | Physical window teardown stays with the host outside submission. Hosted qualification remains open. |
| Command text defaults | Native headless checks verify scoped font size, foreground, ordinary and state colors, caret hit testing, row measurement, first-frame geometry and a retained keyed activation. Headless Chromium verifies the larger text preview and its changed hit areas with mouse and touch. [C fixture](tests/unit/test_command.c) · [Retained C](tests/unit/test_bridge_command_notifications.c) · [Guide](docs/COMMAND.md#inherit-size-and-foreground-from-the-containing-box) | The full C scope covers family, weight, italic, monospace, tracking and line height. Retained authoring beyond size and foreground remains open. |
| Command frame and result paint | All 36 focused Linux checks pass in private Xvfb after a strict build. The tests verify caller brush copying, disabled precedence, theme fallback, shadows, filtering and unchanged typed activation. Headless Chromium verifies Canvas gradient pixels, the result paint bounds and pointer and touch activation. [Immediate C](tests/unit/test_command.c) · [Retained C](tests/unit/test_bridge_command_notifications.c) · [Guide](docs/COMMAND.md#style-the-frame-and-results) | Hosted qualification remains open. See the next row for the additive part styles. |
| Command part styles | Immediate and retained C style frame, Search and action rows with independent borders and corners. Retained Items can override shared styles. Headless checks cover the frame's first-pass border insets, clipped widths, copied phase values and unchanged typed activation. Retained C verifies the copied Search shadow through hide, show and reset. Headless Chromium verifies the styled WASM preview by mouse and touch. [C guide](docs/COMMAND.md#style-the-frame-and-results) | Broader typography and hosted qualification remain open. |
| Command result selection and accessibility focus | Private Linux AT-SPI reads selected and focused states separately, verifies one typed Click and follows ArrowUp without moving CUI keyboard focus. Headless C covers clipped and omitted targets and both palette focus owners. Headless Chromium verifies the relation on the actual focused browser input through keyboard, pointer, touch, filtering and focus exit. [Guide](docs/COMMAND.md#expose-the-highlighted-result) | Physical screen-reader and hosted acceptance remain open. |
| Retained Notification Menu | The focused private-Xvfb runs pass all 27 checks, including the Reports workspace, copied command identity and input evidence, fitted touch targets, Escape, outside dismissal, inert and removed slots, and earlier Menu and Notification APIs. The rebuilt gallery's existing Root and responsive Notification smoke checks pass in headless Chromium at 1280 and 390 pixels. [C fixture](tests/unit/test_bridge_notification_action.c) · [Runnable example](bindings/bridge/examples/notification_composition.c) | The retained Menu composition was verified in C. Gallery coverage for that composition and dedicated language and physical accessibility checks remain open. |
| Retained Notification split button | All 28 focused checks pass in private Xvfb with the strict build. The C fixture verifies the two touch targets, full-width popup, independent Close, Escape and focus return, resizing, inert state and stale input. The Reports workspace and strict C guide excerpt pass. Both existing WASM DropdownButton suites pass in headless Chromium at three viewport and density profiles each. [C fixture](tests/unit/test_bridge_notification_action.c) · [Guide](docs/NOTIFICATION_COMPOSITION.md#pair-a-primary-action-with-a-dropdown-in-retained-c) | Split-button composition was verified in C. A moving popup anchor follows completed layout. A dedicated gallery story, language helpers and physical accessibility remain open. |
| Retained Dock toolbar commands | 30 focused checks pass in private Xvfb after a strict build. The SDL bridge smoke passes separately with its two font fixtures. The new C case covers Menu and DropdownButton, typed copied Item commands, independent primary activation, touch and Core accessibility input, Escape focus return and stale input after clipping or tab switch. The Reports workspace exercises Refresh and Reset. [Test](tests/unit/test_bridge_dock_close.c) · [Guide](docs/DOCK.md#add-a-command-menu-to-a-retained-panel-toolbar) | Dedicated gallery, foreign builders and physical input or accessibility acceptance remain open. |
| Retained DataTable cell commands | All 49 focused Linux checks pass across two private-Xvfb runs after a strict build. Tests verify a fitted Menu and DropdownButton, copied Item commands, independent primary activation, touch and Core accessibility input, Escape focus return, and stale input after a visible keyed reorder, horizontal scroll or loading. The runnable inbox and strict C guide excerpt pass. [Fixture](tests/unit/test_bridge_data_table_row_headers.c) · [Guide](docs/BRIDGE_COMPONENTS.md#put-a-command-menu-in-a-keyed-datatable-cell) | Dedicated gallery, foreign builders and physical input or accessibility acceptance remain open. |
| Retained DataTable calendar pickers | Private Linux checks verify typed date and time changes, touch opening, Escape focus return, outside activation, and stale input after scrolling, loading, disabling and keyed row movement. A composed Dialog retires the nested calendar on close and restores focus. The runnable appointment example edits a civil time without selecting its row. [C fixture](tests/unit/test_bridge_data_table_row_headers.c) · [Guide](docs/BRIDGE_COMPONENTS.md#schedule-a-date-in-a-keyed-datatable-cell) | Physical assistive technology and input, language authoring and hosted qualification remain open. |
| Retained DataTable ColorPicker | Private Linux checks verify the theme and custom palettes, touch opening, Escape focus return, outside activation, typed swatch confirmation and stale input after scrolling, loading, disabling, keyed movement and palette replacement. A composed Dialog retires the palette and restores opener focus. The workspace example confirms a hex color without selecting the row. [C fixture](tests/unit/test_bridge_color_picker_popup.c) · [Guide](docs/BRIDGE_COMPONENTS.md#edit-a-color-in-a-keyed-datatable-cell) | Physical assistive technology and input, language authoring and hosted qualification remain open. |
| Immediate DataTable row windows | Base and Styled C retain only the caller's current window descriptors in the index. Headless checks cover an offset past row 62,000, visual gaps, wheel movement through an unloaded viewport, atomic range selection, exact typed activation and stale target retirement. Plain keyboard navigation can seek into a hole and focus the real cell or row-number heading on delivery. The WASM Indexed inbox covers a far jump, touch scroll, disabled loading and silent keyboard focus handoff. [Guide](docs/TABLE.md#reach-unloaded-rows-from-the-keyboard) · [Browser fixture](tests/web/test_table_selection_contracts.py) | Hosted qualification and physical acceptance remain open. |
| Retained DataTable row windows | Private-display C covers far offsets, copied responses, keyed selection and control remount after eviction, stale replies after fast scrolling, failed or hidden frames, and allocation rollback. It also verifies a one-row cache can seek to the last of 100,000 rows, reject a superseded destination and transfer focus without replay. The offline inbox runs a jump, a delivery failure and a retry through the ordinary UI controls. [Guide](docs/BRIDGE_COMPONENTS.md#load-a-retained-datatable-row-window) | The WASM gallery demonstrates immediate C. Retained language authoring remains open. |
| Combined Linux regression | Alpha.4 `8597916f`: strict 1,214-step build; 606/607 checks pass, zero CTest skips (619.03s); sole generated-summary repair passes six affected checks | Preserve the original failed run; do not report a single607/607 run. Exact-revision hosted/platform/delivery checks remain. |
| Dialog composition | `ef893a34` idle fix; focused native checks and full browser gate on artifact `f728908e` pass | Broader lifecycle. Alpha.5 deploys the focused behavior and nested-touch checks pass. |
| Localized TimeField | Integrated `49267cc4`; native/source/ABI checks and keyboard gallery gates pass. Working source covers ordered IME and formatted semantic values. Chromium AX and Linux AT-SPI verify the current time, discrete values and segment focus. Released language artifacts pass headless examples. | Other browser and platform accessibility editing, physical IME and screen-reader qualification, and interactive native binding acceptance. |

Receipts travel with their source changes. Use the alpha.17 receipt above for
exact-source acceptance and delivery.

Detailed validation receipts live in [docs/validation](docs/validation).
Older green runs do not cover newer source; worker checks do not establish
integrated, released or deployed support.

## Deferred or lower priority

- **Full family verification:** later, audit all 78 immediate and retained C families against the frozen baseline and record verified behavior and justified exceptions. The full audit stays part of the overall parity goal.
- **Incremental repainting:** separate exploration in [issue #1](https://github.com/mattmezza/cui/issues/1), not an added beta blocker.
- **Editor expansion and ColorPicker polish:** lower priority; existing regressions still require fixes.
- **v1.0:** follows beta acceptance; see [v1 readiness](docs/V1_READINESS.md).

## Maintenance rule for humans and agents

This is the repository’s running beta checklist, not a replacement for the detailed
API contracts or validation receipts. Keep status summaries short and link evidence.

Update this document **in the same change** that completes a slice or discovers a
new gap. Update the corresponding detailed ledger/guide too. Check a row only when
its entire scope is complete; attach concise test/commit/release evidence and
retain unresolved exceptions. Refresh the date and delivery facts only when they
change. Keep all 78 manifest entries and preserve independently landed main work.

Detailed references: [component ledger](docs/gpui-parity.json) ·
[binding coverage](docs/binding-coverage.json) ·
[platform matrix](docs/PLATFORM_MATRIX.md) ·
[release gates](docs/RELEASING.md) · [v1 readiness](docs/V1_READINESS.md).
