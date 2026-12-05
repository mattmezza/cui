---
name: cui
description: Build and debug CUI user interfaces in C11, Python, JavaScript, TypeScript, Go or Rust, for native, browser/WASM, headless or embedded hosts. Use for CUI setup, component/API discovery, layout, fonts, themes, responsive composition and backend integration.
---

# Build with CUI

Use the Python 3.9+ standard-library helper beside this file. Resolve its absolute
path from this skill's location; do not assume the skill is in the app checkout.
In commands below, `HELPER` means that absolute `scripts/cui.py` path. No pip
packages are required. The CLI writes UTF-8 to stdout/stderr, including redirected
Windows pipes; consumers should decode its output as UTF-8. The skill includes offline documentation, headers and
examples; it does not include the CUI implementation or compiler toolchain.

For owned background colors, two-stop values and pure sampling, read
`docs/BACKGROUND_VALUES.md` and `include/cui/cui_background.h`. CSS and SOURCE_038
have different alpha/geometry semantics. Pure values alone do not apply paint.
For opt-in Core V2 mode/setters/emission read `docs/CORE_DRAW_V2.md` and
`include/cui/cui_draw_v2.h`. The C software adapter's actual query/render route is
in `docs/SOFTWARE_V2.md` and `include/cui/cui_software.h`: query the initialized
renderer before composition, use its support/defaults, then render V2 explicitly.
The SDL_Renderer C route is documented in `docs/SDL_V2.md` and
`include/cui/cui_sdl3.h`; query its actual capability before composition.
Retained C apps can enable SDL Draw V2 or compose for a caller-owned renderer.
Use `include/cui/cui_bridge_draw_v2.h` and `docs/BRIDGE_DRAW_V2.md`.
Use the actual V2 renderer support for frame admission. The Button lesson in
`docs/WEB_GALLERY.md` shows the limited Canvas preview. SDL_GPU, Sokol, general
Canvas support and foreign bindings remain pending.
`docs/SOFTWARE_V2_PAINTING.md` details the private bounded AREA shadows, per-axis
owned text and publication contract. When copying backend sources, retain
`backends/common/` alongside legacy software private forwarding headers; supplied
SDK/native source bundles carry both. `docs/BACKGROUND_PREPARATION.md` describes
allocation-free preparation, not another public adapter. `docs/TEXT_PREPARATION.md`
describes counted recording, owned source density up to64 and GRAY256 coverage;
public scaled font APIs remain limited to16. No-Bidi rejects contextual/spanned
text, and no-font builds reject TEXT before borrowed bytes. Opaque font/dependency
temporaries are outside the transaction CPU envelope; preserve borrowed graph
lifetime and avoid recursive/concurrent same-font rendering. Existing Plot/effects/
text gradient contracts remain distinct.

## Start with the project's actual integration

Inspect the existing app before choosing a language, host or renderer. Preserve
its stack and dependency strategy. For a new app, infer the intended target from
the request; ask only when the choice materially affects the result and is unclear.
Read `docs/START_HERE.md` through the helper, then only relevant guides below.

```sh
python "$HELPER" read docs/START_HERE.md
python "$HELPER" doctor --profile portable
python "$HELPER" search "searchable dropdown" --kind component
python "$HELPER" component Select --show usage
python "$HELPER" component Select --show limitations
python "$HELPER" component Select --show api
python "$HELPER" component Select --show examples
```

`search` supports component, api and guide filters, weighted literal words, and
labelled partial matches when no entry matches every word. Human output defaults
to five results, JSON to ten; use `--limit N` to request more. Ranking is unchanged.
`component NAME` summarizes usage and retains ALL canonical status, platform,
limitation and feature information, plus canonical public-header paths and handler
types with source-aware full-read commands. Handler-type indexes are not exhaustive;
an empty/missing index means inspect the API and owning headers, not no handlers. `--show examples` indexes guides, sample and
test references rather than printing every shared guide. Read chosen resources.
`component --show all` or `--full` restores the complete previous human output.

`api SYMBOL` and `component --show api` print declaration/resource indexes,
**incomplete contracts**: declarations do not retain header comments, ownership,
errors, types or lifecycle rules. Read the exact authoritative headers and relevant
guides using the printed commands before building. Printed read commands use
POSIX shell quoting; on Windows pass the same arguments with your shell’s quoting. Types/macros without indexed
function declarations produce matching paths only. `api SYMBOL --full` restores
complete matching headers. `--declaration` explicitly selects the concise API view.
No output is clipped or filtered by safety keywords.

Styled C Form accepts width `-1` in a definite, unclipped Column. To choose
inline or stacked labels, query the current width with `cui_responsive_fits`.
See `docs/FORMS.md#reflow-a-form-and-share-its-typography`.

Use `cui_stepper_present` for fill connectors. Choose direction from container
width with `cui_responsive_query`. Choose `CUI_STEPPER_LAYOUT_WRAPPED_FILL` to
wrap UTF-8 labels and descriptions in equal horizontal lanes or beside each
vertical indicator. `CUI_STEPPER_LAYOUT_CENTERED_FILL` centers horizontal
captions and connects adjacent marker edges on both axes. Pass width 0 to
grow and height 0 for natural height. Keep accepted requests in owner state
and resubmit on the next frame. In a definite retained Row, Fill width 0
shares space and a positive width reserves it. Retained builders queue CHANGE.
Probe `supports_stepper_centered_fill` (`SupportsStepperCenteredFill` in Go),
`supports_stepper_wrapped_fill` or `supports_stepper_fill` before selecting
the corresponding layout. See `docs/STEPPER_NAVIGATION.md` and
`docs/BINDING_BUILDERS.md`.

Use `cui_accordion_present` or `cui_collapsible_present` for immediate C.
Pass `cui_disclosure_appearance` for inherited title tokens, state boxes and
joined divider styles. The `_present_with_title_states` variants add hover,
keyboard-focus and press typography and color for built-in enabled titles.
Retained C can copy those states with `cui_bridge_disclosure_set_title_state_v1`.
For language builders, probe `supports_disclosure_title_state`
(`SupportsDisclosureTitleState` in Go) independently. Use
`DisclosureTitleStyle` for copied interaction typography and color.
Closing a styled or retained panel returns lost child focus to its enabled,
visible trigger and preserves any focus transfer already made. See
`docs/DISCLOSURE.md` and the runnable workspace preferences examples.
For retained Accordion and Collapsible sizes, SVG indicators and trigger
styles, probe `supports_disclosure_presentation` (`SupportsDisclosurePresentation`
in Go), then copy a `DisclosureConfig`. Read queued `checked` events after
a frame. See `docs/BRIDGE_COMPONENTS.md` for typed settings, independent
resets and the runnable workspace preferences examples in all five languages.
For retained heading layers and joined dividers, probe
`supports_disclosure_heading` and `supports_disclosure_divider` independently.
Go uses `SupportsDisclosureHeading` and `SupportsDisclosureDivider`. Each
language's workspace preferences example shows the typed setters.
Retained C also supports `cui_bridge_set_design_size` on Accordion and
Collapsible and `cui_bridge_set_control_cursor_v1` on a Collapsible or direct
Accordion Item. Size and cursor updates preserve expansion and queue no change.
See `docs/BRIDGE_COMPONENTS.md#resize-retained-disclosures` for precedence.
Retained disclosure configuration width `-1` fills a definite Column or
Row share. Open panels pass their inside width to growing content on the
same step, including inside a clipped card.
See `docs/BRIDGE_COMPONENTS.md#fit-open-disclosure-panels-to-the-current-width`.
Use box text defaults for built-in Accordion and Collapsible titles.
An explicit design size still sets the title size. Authored title tokens
and trigger boxes keep their own metrics. Use a wrapping title token for
multiline titles. See `docs/DISCLOSURE.md#share-typography-with-the-surrounding-pane`.
For typed expansion in retained C, probe `CUI_BRIDGE_VALUE_DISCLOSURE_V1`
and request it when polling the shared V1 queue. The record carries the
historical owner, previous and final expanded values, and available
input evidence. Accordion keeps net changes in Item order. Collapsible
retains its aggregate Change even after a net-zero toggle batch. Python, JS/TS
and Rust can probe `supports_disclosure_change_notifications` and register
`on_disclosure_change` on the owner. The typed interaction poll consumes these
records without dispatch. Go uses `SupportsDisclosureChangeNotifications`
and `OnDisclosureChange`. Older providers continue to deliver ordinary Change. See
`docs/DISCLOSURE_EVENTS.md#retained-expansion-notifications`.

Use `cui_rating_present` for shared Rating sizes, custom SVG masks, colors and
outline-only preview. The app owns the numeric value. Set
`CUI_RATING_STEP_DOWN_FILLED` for opt-in step-down and choose the bool or the
typed callback for side effects. Retained C uses `cui_bridge_rating_configure_v1`
and queued scalar changes. Python, JS/TS, Go and Rust expose copied
`RatingConfig`. Probe Rating options on earlier providers. See the Rating
feedback forms in `docs/BRIDGE_COMPONENTS.md`.
On Linux with native numeric accessibility enabled, AT-SPI can set the
editable Rating in stars. It snaps to the configured step, keeps focus in place,
and produces the existing aggregate Change. See `docs/NUMERIC.md#rating`.

For retained C VirtualList, use `cui_bridge_virtual_list_set_rows_v1` for copied
item order and extents and opt into anchor preservation. Select a horizontal
layout with `cui_bridge_virtual_list_set_axis_v1` to interpret extents as widths.
Use `cui_bridge_set_visual_size(app, list, -1, height)` to fill a definite
Column or share a definite Row. Zero or unresolved width uses 300 logical
pixels.
Send scroll input through the existing host path. On Linux with the optional
accessibility provider, AT-SPI ScrollTo can reveal a mounted row, including
overscan. Retained rows use their text as the accessible name. See
`docs/VIRTUAL_LIST.md#reveal-a-mounted-row-with-assistive-technology`.

For RadioGroup descriptions, decorative content, tooltips, signed tab order
and C-only paint callbacks, read `docs/RADIO_GROUP.md`. For a controlled
standalone Radio, use `cui_radio_events` or `cui_base_radio_events` in C.
An unchecked option can synchronously request selection. The caller owns
acceptance and invalidates to display the change. Retained bindings use queued
events. See `docs/BOOLEAN_EVENTS.md#standalone-radio`. For retained order,
probe the optional bridge symbol `cui_bridge_radio_set_tab_index_v1` or the
matching capability on Python, JS/TS, Go or Rust. For Rust, probe before
`build_child`. See `docs/BRIDGE_COMPONENTS.md#set-signed-radio-tab-order`.

Keep one zero-initialized `cui_radio_tooltip_state` per option. Retained
applications can use the Item detail setter
in `docs/BRIDGE_COMPONENTS.md` for copied accessible descriptions.
Retained C can add an optional copied hint through
`cui_bridge_radio_set_tooltip_v1` on Radio or a direct RadioGroup Item.
Check for the symbol with dynamically loaded providers. In Python and
JS/TS, check `app.supports_radio_tooltip()` before calling
`option.radio_tooltip(text)`. Rust uses the same probe and
`Builder::radio_tooltip(text, delay_ms)`, with `Some(text)` to set a hint
and `None` to clear. In Go, use `app.SupportsRadioTooltip()` and
`option.RadioTooltip(text)`, with empty text to clear.
The same guide covers passive children inside one RadioGroup Item through
`cui_bridge_radio_item_set_content_v1`, `item.decorate_content()` in Python and
JS/TS, `item.DecorateContent(enabled)` in Go, or
`Builder::decorate_content(enabled)` in Rust. For older providers, check
`app.supports_radio_item_content()` or Go's `app.SupportsRadioItemContent()`.
The retained C bridge and all five language builders support copied Radio paint.
Check `supports_radio_paint()` or Go's `app.SupportsRadioPaint()` before using
layers with an older provider. See
`docs/BRIDGE_COMPONENTS.md#style-radio-states-in-language-builders`.
For retained Radio selection animation, read the Radio section of
`docs/BRIDGE_COMPONENTS.md`. Python, JS/TS and Rust use
`app.supports_radio_motion()`. Go uses `app.SupportsRadioMotion()`.

For Tooltip with a shortcut or passive custom content, use
`cui_tooltip_present_v1` after the trigger and supply a description for custom
content. Set box typography at submission for measured and painted body and
shortcut text, including in `cui_tooltip_group_v1`. Plain Tooltip fits and
centers its rows with scoped font settings in immediate and retained C. Pass
a Tooltip node to `cui_bridge_set_text_defaults_v2` for per-instance changes.
See `docs/CONTENT.md#fit-centered-text-on-a-retained-tooltip`.
In retained C, Tooltip, HoverCard, Dialog, AlertDialog, Sheet and Popover
float over their containing layout without reserving width or gaps. They can
be direct children of a responsive Row or Column. Pass only its ordinary Row
and Column panes to `cui_bridge_set_responsive_panes_v1` as width hints.
See `docs/RESPONSIVE_LAYOUT.md#stack-retained-panes-when-they-no-longer-fit`.
For one hint shared by a set of controls, use `cui_tooltip_group_v1` after
submitting the triggers. Keep one state per group and schedule its nonzero wake
on the same host clock. See `docs/CONTENT.md#coordinate-tooltips-for-a-set-of-controls`.

Set box text defaults for Empty titles and descriptions. Composed Empty aligns
wrapped text using the slot's horizontal alignment and accepts complete slot
styles. Plain retained Empty reserves its fixed or fitting width beside a
growing editor. See `docs/EMPTY.md#share-typography-with-an-empty-state`.

For HoverCard, read the fit section of `docs/CONTENT.md`. Zero height fits
children and may request one follow-up for edge placement. A child height
change remeasures automatically. Tap dismissal and its host limits are in
`docs/HOVER_CARD_EXTENDED.md`.
Combine tap-to-toggle with `relationship` to publish the trigger's collapsed or
expanded state to the browser and Linux AT-SPI. Switching this policy on a
closed trigger updates its disclosure state while the trigger stays mounted.
See `docs/ACCESSIBILITY.md#disclosure-controls`.
Use `cui_popover_link_trigger` after submitting the trigger and optional panel
to expose its dialog popup and expansion state. Call it when closed, too.
The ColorPicker palette publishes the marker automatically. See
`docs/ACCESSIBILITY.md#dialog-triggers`.
Use `cui_begin_hover_card_present_v1` for a themed, bare or refined panel in
immediate C. Set `anchored` and a `cui_popover_anchor` for clamped placement.
See `docs/HOVER_CARD_EXTENDED.md#anchor-the-panel` for gaps and layout timing.
For interactive children in immediate C, use `cui_begin_hover_card_focus_v1`
and pair it with `cui_end_hover_card_focus_v1` when `lifecycle.control_result`
is true. Tab can leave the card. Closing with focus inside returns it to
an eligible trigger. Retained C uses `cui_bridge_hover_card_configure_v1`
for desktop placement, delay, panel style and focus. See the compiling example
in `bindings/bridge/examples/hover_card.c`. Enable tap mode on a preceding
Button anchor with `CUI_BRIDGE_HOVER_CARD_TAP_TOGGLE_V1`. Run the example
with `--tap` and read the same guide for the two outside policies.
Inside a dialog, opt into `cui_begin_hover_card_routed_focus_v1`, or
`CUI_BRIDGE_HOVER_CARD_ROUTED_ESCAPE_V1` with the retained focus-scope flag.
See `docs/HOVER_CARD_EXTENDED.md#dismiss-a-card-before-its-parent-dialog`.
For Popover focus and trigger semantics, read `docs/POPOVER_ANCHORS.md`.
Use `cui_focus` only on the accepted opening action inside a successful begin,
then call `cui_popover_link_trigger` with the current begin result after the panel.
Use `cui_popover_begin_with_outside_focus` and
`CUI_POPOVER_OUTSIDE_FOCUS_KEEP_POINTER` to keep a nonmodal outside click's focus.
Submit a nested Popover under its parent's successful begin/end or retained
node. A press on a child control can extend beyond the parent's panel without
dismissing it or requesting dismissal.
For right-click, call `cui_popover_take_secondary_press` after submitting the trigger.
For immediate C model-owned open state, use `cui_popover_begin_controlled_v1`.
Persist accepted dismissal in the model and balance `cui_surface_end` only
when `submitted` is true. See `docs/POPOVER_ANCHORS.md#control-open-state-in-c`.
For retained C, set `CUI_BRIDGE_POPOVER_DISMISS_REQUESTS_V1` and poll
`CUI_BRIDGE_VALUE_POPOVER_DISMISS_V1`. Keep the panel open by ignoring the request
or call `cui_bridge_set_open(app, panel, 0)` after the step. See
`docs/POPOVER_ANCHORS.md#guard-dismissal-in-retained-c`. Foreign builders omit it.
Retained builders offer placement and focus via `popover_options`
(`PopoverOptions` in Go) and optional `secondary_trigger` (`SecondaryTrigger` in Go).
Probe provider support. Wire ordinary activation to your trigger's callback.
See the retained right-click section in the same guide for runnable account menus.
Retained C uses `cui_bridge_popover_set_style_v1` for panel paint and padding.
Use the shared `POPUP` shadow target. See
`docs/POPOVER_ANCHORS.md#style-the-retained-panel-in-c` for the runnable C panel.

`read PATH` still prints the exact full document; `info` lists paths and hashes.
For broad Markdown guides use `read PATH --headings`, then
`read PATH --section 'Exact heading title'`. Sections include child headings up to
the next heading of equal or higher rank. These are explicitly partial views,
with line ranges, omitted-line counts, source digest and a full-read command;
they do not establish a complete contract or standalone program. The scanner
recognizes ATX (`#`) headings outside fenced/indented code, not every CommonMark
extension. Duplicate titles, missing headings and unterminated fences fail; use the full read rather
than guessing. Select the relevant contract sections, example and shared ownership
headers; use full reads whenever omitted context is required. This saves output,
not the obligation to read the chosen API's complete applicable contracts.

For an existing app, reuse already-understood Core/host setup contracts instead of
rereading them solely for a component lookup. For broad guides inspect `--headings`
first, then retrieve the relevant exact sections. Read complete applicable contracts
and owning headers; use full reads whenever section context or coverage is unclear.

Existing `--json` search/component/api/read shapes and full content are unchanged.
The new summary/declaration/headings/section selectors are human-only and reject
`--json`; omitted component selectors with JSON still return the legacy full data.

Run `doctor --profile TARGET` for the chosen path. For a native window, also run
`doctor --profile native --font /absolute/font.ttf`. These are read-only probes,
not proof that headers, ABI versions or GPU drivers work: configure and build to
verify those. Explain missing dependencies and obtain any necessary authorization
before installing system packages. Do not ask users to manually confirm things
the probe can check. Native Windows prerequisites may need manual/CMake discovery
instead of pkg-config; do not infer unsupported platform parity.

## Pin setup and keep references aligned

For a new source workspace, resolve the desired upstream branch/tag once, then
use its explicit 40-character commit SHA:

```sh
python "$HELPER" resolve --ref main
python "$HELPER" vendor --revision COMMIT_SHA --dest vendor/cui
python "$HELPER" init --template web --revision COMMIT_SHA --dest my-app
```

`init` supports native, portable, web, python, node, typescript, go, rust,
embedding, sdl3, sdl-gpu, sokol and software. `native` creates the existing
standalone SDL3 source bundle, with fonts and Makefile. Other templates create a
complete pinned source workspace and identify an existing example/adapter to
adapt, retaining its build context. They do not synthesize a new production host.
Read the printed entry point and its guide before changing it.

For offline setup, pass `--source /path/to/cui` to vendor/init. This archives
committed Git files only, defaulting to local HEAD; uncommitted edits are excluded.
Alternatively supply `--archive FILE --revision COMMIT_SHA --sha256 HASH` for an
upstream source tarball. Downloads use an immutable GitHub commit URL; the archive
hash is recorded and an optional `--sha256` enforces a previously known checksum.
Existing destinations are refused. No dependency installs or app launches occur.

The helper records `.cui-lock.json` (revision, archive hash and original file
hashes) and `.cui-resources.json` (matching discovery data). Run
`verify --source PROJECT` to detect changes to the original snapshot; application
edits are reported too. New files are not tracked by this verification.

**After setup, pass `--source /path/to/project-or-vendored-cui` on discovery
commands.** For full trees this reads current local headers/docs; standalone
bundles use their matching packaged references. Without `--source`, lookup uses
the installed skill snapshot, which may differ from the app's CUI revision.
Never silently upgrade an existing project to match a newer skill.

## Choose only the references needed

Read these with `read PATH --source CUI_SOURCE`:

| Work | References |
| --- | --- |
| Native C11 app and distribution | `docs/NATIVE_APP_STARTER.md`, `examples/native_bundle/README.md`, `examples/native_starter/README.md` |
| Browser/WASM and Canvas host | `docs/WEB_GALLERY.md`, `docs/WASI.md`. The homepage renders before WASM loads. Live previews use the content-keyed runtime. Check `build-info.json` for the deployed source revision and full checksums. Inspect `web/gallery.c` and `web/gallery.js` for the host. |
| Video surface and player | `docs/VIDEO_PLAYER.md`, `include/cui/cui_video_controls.h`. C audio controls require confirmed mute/gain and host capabilities. The browser demo and optional native FFV1/PCM example provide distinct host paths. No foreign player facade. |
| Python, Node and TypeScript authoring | `docs/BINDING_BUILDERS.md`, `docs/BRIDGE_COMPONENTS.md`, `docs/binding-coverage.json` |
| Go or Rust authoring | `docs/GO_BUILDERS.md` or `docs/RUST_BUILDERS.md`, then bridge coverage |
| Hosting C-authored UI from another language | `docs/LANGUAGE_BINDINGS.md` (different from language component builders) |
| Embedding/custom host or renderer | `docs/INTERFACES.md`, `docs/PLATFORM_MATRIX.md`, relevant `backends/*/README.md` |
| Single-date time editing | `docs/DATE_TIME_PICKER.md`, `include/cui/cui_date_time_picker.h`: separate retained date/time value/state, explicit assignment, Base composition helpers or one-reduction Styled facade, bounded presets/clear/Delete. Same-day confirms; changed-day stays open. Gallery DatePicker has an opt-in Date + time mode with headless desktop/touch proof and copyable C11 usage. Use `cui_date_time_picker_events` or its Base counterpart for copied applied date/time changes after owner/configuration sync. Confirmation stays in the result. Timezone, ranges, custom format parsing and DateTime binding builders remain open. Use `cui_date_time_picker_present_scrollable_v1` for short viewports. Original Styled entry points reject oversize before mutation. |
| Typed date entry | `docs/DATE_LOCALE_YEAR.md#let-users-type-a-date`: use immediate C `cui_date_entry` for one date or `cui_date_range_entry` for a shared selection. Enter validates locale, bounds and disabled dates. Range entry commits both endpoints together from `start .. end`. Drafts are context-owned and reset after external changes. Pure parsers are `cui_date_parse_locale` and `cui_date_range_parse_locale`. The gallery has copyable C. Retained entry methods remain open. |
| Localized TimeField and bridge delivery | Use `docs/TIME_FIELD_LOCALIZED.md` for caller-owned C fields, sizes, ordered semantic values, accessibility Focus and Set Value, and optional IME. The optional Linux numeric adapter and the Chromium gallery accept direct values on editable segments. Other browsers and physical screen readers remain open. Try **One stop per field** in the gallery or `examples/time_field_ordered.c` for the C roster. In that mode a completed touch tap selects its segment on release across frame boundaries. A pan preserves the current segment. Ordered IME uses a generation-qualified segment in the gallery, SDL3 or a custom C host. [Python](docs/PYTHON_TIME_FIELD_LOCALIZED.md), [Go and Rust](docs/GO_RUST_TIME_FIELD_LOCALIZED.md), and [JS/TS](docs/NODE_TIME_FIELD_LOCALIZED.md) include headless alpha.5 examples. The builders omit the ordered frame, direct C sizes and IME. Retained C default and localized TimeField both fit beside a growing TextView. Read the layout section for inherited typography and resize timing. |
| Responsive Pagination | `docs/NUMERIC.md#pagination` covers wrapping, scoped typography, localized chevrons and jump menus. In retained C, `cui_bridge_set_visual_size(app, pager, -1, 0)` fits a definite pane. See `docs/BRIDGE_COMPONENTS.md#fit-the-pager-to-the-current-pane`. Set `custom_size` (1–512 logical px, zero restores named sizing) in immediate C or use `cui_bridge_pagination_set_custom_size` in retained C. Python, JS/TS, Go and Rust require a provider with both height exports. See their examples in `docs/BINDING_BUILDERS.md`, `docs/GO_BUILDERS.md` and `docs/RUST_BUILDERS.md`. |
| Chart display density | Use bitmap pixels for `cui_chart_options.line_width`. For a uniformly scaled Line or Area bitmap, multiply the desired logical width by the bitmap-to-display scale. In C, use `CUI_CHART_LAYOUT_SOURCE_POINT` and set `show_dots` for eight-logical-pixel Line markers. See `docs/CHART.md`. |
| Retained Chart data | `cui_bridge_chart_set_model_v1` copies data, optional series and Sankey links between steps. Enable `cui_bridge_chart_capture_activation_v1` for pointer activation or `cui_bridge_chart_set_datum_navigation_v1` for a Tab stop with arrow browsing and Enter/Space. Both reuse the copied datum record on the wide collection poll. Use `cui/cui_bridge_chart.h` for copied axis options via `cui_bridge_chart_set_axes_v1` and a retained typed tooltip builder. Use `CUI_BRIDGE_CHART_AXES_AUTO_CATEGORY_V1` or `CUI_BRIDGE_CHART_AXES_AUTO_VALUE_V1` for measured caption fitting. Immediate C uses `cui_chart_with_axis_fit_v1` with independent flags. See the dashboard in `bindings/bridge/examples/chart_workspace.c`. Foreign builders keep the scalar subset. |
| Chart series legend | Compose Checkboxes for Line, Area or Radar. Immediate C uses `cui_chart_project_series_v1` with view and scratch through paint. Retained C uses `cui_bridge_chart_set_series_visibility_v1` between steps. Bit zero hides the primary. See `docs/CHART.md#compose-an-interactive-series-legend`. |
| Immediate Chart point picking | Query `cui_chart_hit_series_v1` with the rendered Line, Area or Radar options and a radius in logical units. Use a projected view's `source_series` to recover the original slot. The returned datum label is borrowed. See `docs/CHART.md#pick-a-series-point-in-immediate-c`. |
| Retained Chart point activation | After installing a Line, Area or Radar Model V1, use `cui_bridge_chart_set_series_activation_v1` with pointer capture or datum navigation. The opt-in wide FIFO record carries the original series slot, raw value and copied datum label. Model replacement restores datum mode. The five language builders keep the scalar subset. See `docs/CHART.md#activate-a-retained-series-point`. |
| Plot | Retain `cui_plot_viewport`, reduce before projecting, and bind after submission. `CUI_PLOT_TOUCH_YIELD_VERTICAL` offers vertical pans to the host. Retained C supports numeric axes and copied authored ticks via `cui_bridge_plot_set_axis_ticks_v1`. Use `cui_bridge_plot_set_axis_categories_v1` for Band or Point axes with zero-based point coordinates. Mouse or pen hover works on both. `cui_bridge_plot_set_tooltip_v1` copies optional style and uses Chart’s title and row builder with callback-scoped point data. Pointer picks and keyboard browsing use the same typed collection poll. The five language builders use pixel coordinates. See `docs/PLOT_INTERACTIONS.md`. |
| Retained Plot bars | `cui_bridge_plot_set_bars_v1` copies vertical or horizontal styling over the viewport's existing points. A zero thickness follows Band width. Bar body hover and activation reuse the source point payload. See `docs/PLOT_INTERACTIONS.md#show-retained-plot-samples-as-bars`. |
| Retained Plot series | `cui_bridge_plot_set_series_v1` copies keyed mixed marks and `cui_bridge_plot_set_series_visible_v1` drives legend controls. Poll `CUI_BRIDGE_COLLECTION_PLOT_SERIES_ACTIVATION_V2` for copied series and point keys. See `docs/PLOT_INTERACTIONS.md#combine-series-in-one-retained-plot`. |
| Retained Plot bar layouts | `cui_bridge_plot_set_bar_layout_v1` groups or stacks keyed Bar series in C. See `docs/PLOT_INTERACTIONS.md#group-or-stack-retained-bars`. |
| Retained Plot line or area | `cui_bridge_plot_set_connected_v1` copies Linear, Natural or Step After style. For Area use monotonic X and a numeric Y baseline. Hover and activation keep the same points with hidden dots. See `docs/PLOT_INTERACTIONS.md#connect-retained-plot-samples`. |
| Gradient heading | Use `cui_text_ellipsis_painted` from `cui/cui_text_overflow.h` for copied linear stops and current-frame truncation with the full accessible name. In custom prepaint, submit an already resolved axis to `cui_prepaint_emit`. The writer copies stops and applies inherited opacity. Software, SDL_Renderer, SDL_GPU, Sokol GLCORE and Canvas support this paint. Sokol requires uniform density up to 16×. See `docs/TEXT_GRADIENT.md#fit-a-gradient-heading-beside-a-status-label`. |
| Chart caption typography | Set box text defaults around Chart in immediate or retained C. Pie captions and leaders fit together. Radar dimensions and passive Line/Area legends fit the space available. Line, Area, vertical Bar and Candlestick reserve a category lane for the scoped line height. Enable Bar tip values via show_bar_values or CUI_BRIDGE_CHART_AXES_BAR_VALUES_V1. Measure and render under the same scope. Standalone Base hit helpers use nominal geometry. Styled hover and retained activation account for the scoped lane. See `docs/CHART.md#share-typography-with-chart-captions`. |
| Responsive retained Chart | Pass `-1` width to `cui_bridge_set_visual_size` to follow a definite Column or Row share in C. Width caps at 512; unresolved width uses 320. Pair this with automatic axis fitting for Cartesian captions. See the two-chart dashboard in `bindings/bridge/examples/chart_workspace.c` and `docs/CHART.md#fit-a-retained-chart-to-its-pane`. |
| Sankey label typography | Set box typography around built-in Sankey labels. Automatic margins convert logical label metrics to raster pixels with default or scoped typography and custom measurements. Explicit margins are raster pixels. Apply matching measured margins for raw rendering and hit testing. See `docs/CHART.md#size-sankey-labels-and-their-margins-together`. |
| Plot axis typography | Set box text defaults around a styled `cui_plot_axis`, bitmap Plot or retained C viewport. Explicit label sizes and colors take precedence. Reserve gutters for the resolved metrics. The source-offset axis keeps its unscoped face. See `docs/PLOT.md#set-typography-for-axis-labels`. |
| Plot categories | In immediate C, project named labels with `cui_plot_band_axis_labels` or `cui_plot_point_axis_labels`. Share the Band scale between bar marks and labels. Labels borrow text through rendering. See `docs/PLOT.md` and `examples/plot_recipes/weekly_deployments.h`. |
| Plot bar values | Use `cui_plot_bars_with_labels` for one or more labels at a bar's projected value end. The synchronous collector borrows its arguments. Keep label text live until submission returns. See `docs/PLOT.md`. |
| Stacked plots | Compute a series-major matrix with `cui_plot_stack`, then project each row with `cui_plot_project_stack_series` using the same Band and value scales. Overlay the marks at one origin. See the stacked chart in `examples/plot_recipes/weekly_deployments.h`. |
| Calendar presentation and localized dates | `docs/PICKERS.md`, `docs/CALENDAR_PRESENTATION.md`, `docs/CALENDAR_BEHAVIOR.md`; read `include/cui/cui_calendar_presentation.h` and `include/cui/cui_calendar_behavior.h` for opt-in month/today/neighbor and independent range/year/recenter policies, matching-header/library rebuild and binding limits. DatePicker forwarding uses `docs/DATE_PICKER_CALENDAR.md` and `include/cui/cui_date_picker_calendar.h`; use `_ex_events` for typed final dates with Calendar options. Date-only usage and events are in `docs/PICKER_EVENTS.md` and `docs/DATE_PICKER_ACTIONS.md`. C trigger patterns such as `%d %b %Y` use the `_present` entry points with the same typed observers. See `docs/DATE_LOCALE_YEAR.md` for tokens, fallback and examples. For shared named trigger/clear sizes, Ghost paint or a focus-ring override, pass cui_date_picker_presentation_v1 to the matching _present_v1 function. Calendar cell sizing is independent. Retained C Calendar and DatePicker use cui_bridge_set_date_presentation_v1 for built-in locales. DatePicker also accepts copied patterns and styling flags, and shares cui_bridge_set_design_size. See docs/DATE_LOCALE_YEAR.md#localize-a-retained-picker-or-calendar-in-c for the runnable example and limits. Locale changes preserve canonical event values. A definite retained Column reserves the current Calendar grid height beside a filling viewport, including when Calendar sits inside an ordinary Row. |
| Immediate Tabs reordering | Use `cui_tabs_reorder_events_v1` for Alt+Shift+Arrow. Supply persistent `cui_tab_drag_state` for pointer drag. Apply the returned move by stable ID after rendering. Zero `before` appends. See `docs/TABS_EVENTS.md#keyboard-and-pointer-reorder-requests`. |
| Retained Tabs reordering | In C, enable `cui_bridge_tabs_set_keyboard_reorder_v1`, `cui_bridge_tabs_set_drag_reorder_v1`, or both. Poll `CUI_BRIDGE_VALUE_TABS_REORDER_V1` and apply via `cui_bridge_tabs_move_before_v1` between steps. Dragging to the edge autoscrolls a bounded strip. The language builders omit reordering. See `docs/CHOICE.md#reorder-retained-tabs-from-a-workspace`. |
| Layout and responsive composition | `docs/LAYOUT_GUIDE.md`, `docs/APP_RECIPES.md`, `docs/FORMS.md`, `docs/COMPOSED_APPS.md` |
| Drawer placement, motion, styling, fixed header and footer | `docs/SURFACES.md`. Use `cui_sheet_present_v1` or `cui_bridge_sheet_set_insets_v1` to leave room for chrome. Use `cui_sheet_present_nonmodal_v1` or the C bridge nonmodal flag for a persistent inspector. Use `cui_sheet_begin_composed_v2` with `CUI_SHEET_INPUT_TRAPPED_FOCUS_V1` or the retained C `CUI_BRIDGE_SHEET_TRAP_FOCUS_V1` flag to keep keyboard focus inside while allowing outside pointer actions. Use `cui_sheet_begin_composed_v1` or `cui_bridge_sheet_header_create_v1` for a fixed header. The Body brings newly focused controls into view from its completed geometry. Header and Footer stay fixed. Put Apply in the Footer Row and handle its Button Click before requesting close. Either named Row can be disabled with `cui_bridge_set_disabled`; it keeps its layout while its descendants are inert. |
| Fonts, metrics, fallback and shaping | `docs/TYPOGRAPHY.md`, `docs/TEXT.md`, `docs/BIDI_SHAPING.md`, `docs/IME.md` |
| Theme, density, colors and icons | `docs/DESIGN_SYSTEM.md`, `docs/THEME_GUIDE.md`, `docs/THEME_REGISTRY_GUIDE.md`, `docs/ICON.md` |
| Accordion and Collapsible sizes, indicators, joined groups and trigger styles | `docs/DISCLOSURE.md`, `docs/DISCLOSURE_EVENTS.md`, `docs/BRIDGE_COMPONENTS.md#style-retained-accordion-and-collapsible-from-c` |
| State, identity, ownership and failures | `docs/IMMEDIATE_AND_STATE.md`, `docs/IDS_AND_LIFETIMES.md`, `docs/DEBUGGING.md` |
| Accessibility and touch | `docs/ACCESSIBILITY.md`, `docs/NATIVE_ACCESSIBILITY.md`, `docs/TOUCH_COMPONENT_COVERAGE.md`. Use the finalized owner and generation with `cui_queue_text_input_event_v1`. A C host can reserve `cui_set_text_input_value_capacity_v1` and read the focused plain Input or Textarea's committed value and UTF-8 selection through `cui_get_text_input_value_v1`. Passwords stay transient in the browser. Use `cui_set_semantic_popup_v1` for menu and listbox triggers, or `cui_set_semantic_expandable_v1` with `details.expanded` for other disclosures. Read `cui_semantic_expandable_v1` in finalized snapshots. For editable Combobox, read the query and highlight with `cui_semantic_text_value_v1` and `cui_semantic_active_option_v1`. Linux apps can enable AccessKit with `CUI_BUILD_ACCESSIBILITY=ON` and the retained shared provider with `CUI_BUILD_BRIDGE=ON`. Rebuild the private AccessKit cache for popup states, state-change events and the open-popup relation in Linux AT-SPI. The adapter also exposes the active option. Focused plain Combobox queries support native selection, replacement, range edits and host clipboard operations. Query edits keep the committed option until activation. Installed binding packages omit AccessKit. |
| Optional regex provider | `backends/regex/README.md`, `docs/INPUT_PATTERN_FORMATTING.md` |
| Package/release provenance | `docs/PACKAGING.md`, `docs/RELEASING.md` |
| Platform prerequisites and evidence | `docs/DEPENDENCIES.md`, `docs/PLATFORM_MATRIX.md`, `docs/V1_READINESS.md` |

For a custom Button, publish `checked` and call
`cui_set_semantic_toggle_button_v1` during submission. Read
`cui_semantic_toggle_button_v1` from the finalized semantic list to distinguish
an ordinary action from a toggle that is off. Toggle and ToggleGroup publish
pressed state automatically. The gallery and optional Linux AT-SPI provider
expose it for the Button role. See `docs/ACCESSIBILITY.md#toggle-buttons`.

For a custom C control, set `cui_semantic_details.labelled_by` to the semantic
label's ID. Styled Form associates its visible label automatically. The
optional Linux AccessKit adapter exposes LabelledBy when the target is mounted
in the accessible tree. See `docs/NATIVE_ACCESSIBILITY.md#label-relationships`.

Linux AT-SPI reads shaped character bounds in a focused styled Combobox query.
See `docs/NATIVE_ACCESSIBILITY.md#popup-triggers` for support and limits.

Retained C Sheets can guard an unsaved draft. Configure
`CUI_BRIDGE_SHEET_DISMISS_REQUESTS_V1` while closed and poll
`CUI_BRIDGE_COLLECTION_SHEET_DISMISS_V2`. Use `cui_bridge_sheet_close_v1` for an
explicit result and wait for the ordinary Close after exit motion.
See `docs/SURFACES.md#keep-a-draft-open-on-a-dismissal-request`.

For matching Rust source builds, Cargo's positive `NUM_JOBS` controls the child
CMake `-j` count; use `CARGO_BUILD_JOBS=1` or Cargo `-j1` for serial builds. A
missing/invalid standalone value falls back to1. `CUI_BRIDGE_LIB_DIR` uses an
existing library and skips that CMake build. Read `docs/RUST_BUILDERS.md` and
`bindings/rust/build.rs`; do not assume a separate CMake parallelism environment
variable overrides an explicit Cargo-selected count.

Configure a real font and assets for the selected host. Keep measuring and
painting font configuration consistent; arrange fallback/shaping for the scripts
actually displayed. Read the exact text APIs before implementing font families.
For native Slider accessibility on Linux, read the Numeric Slider actions
section of `docs/NATIVE_ACCESSIBILITY.md` and `include/cui/cui_accessibility.h`.
The ordinary Slider uses application units and reports its existing applied
Change. Typed SliderModel publishes fractions and asks the owner to accept.
The Linux adapter and WASM gallery expose the active modal dialog's scope.
Custom C hosts can read `cui_semantic_modal_state_v1` after the frame.
See `docs/ACCESSIBILITY.md#read-modal-scope-in-a-c-host`.
On Linux, focused plain Input and Textarea publish read-only text to AT-SPI
through the same bounded value reservation as editable fields. Native edit
and selection requests require an editable field. See
`docs/NATIVE_ACCESSIBILITY.md#focused-public-text`.
The WASM gallery also exposes the focused read-only value and keyboard
selection. See `docs/ACCESSIBILITY.md#focused-browser-text-controls`.
Use the opt-in adapter and keep numeric requests separate from confirmed values.
For responsive UI, derive available space from the host. Use
`cui_responsive_columns` for fixed and flexible column widths before submission,
including gaps. Use `cui_responsive_panes` to submit panes side by side or
stacked, with each callback receiving its current width. Pass that width to
controls that wrap during submission, such as Textarea. See
`docs/RESPONSIVE_LAYOUT.md` and the native starter in
`docs/NATIVE_APP_STARTER.md` for a sidebar that becomes a compact drawer while
preserving page, account and edit state. Use distinct IDs for controls in
alternate navigation layouts and transfer focus to a visible counterpart when
closing an overlay at a breakpoint. The starter also uses auto-measured
`cui_scrollable_begin` / `cui_scrollable_end_reveal_y` below its pinned Menu.
It requests current-frame vertical reveal on focus changes and reflow, so
manual scrolling persists between changes. See `docs/SCROLL.md`. Projects keeps
separate Resizable state per axis, sizes a bounded Tabs strip from the detail pane,
and restores tab focus when the overflow button leaves the layout.
Use box text defaults for built-in Button labels and text adornments,
including ButtonGroup segments and Dialog actions. The Button keeps its
variant foreground. Retained Buttons have Base sizing by default. Set
`CUI_BRIDGE_SIZE_INHERIT` to use the scope's font size. See `docs/BUTTON.md`.
Checkbox, Switch, Toggle, Radio and RadioGroup built-in labels follow box
typography. Named control sizes set label size and state colors keep their
component defaults. A text-only Toggle can grow to wrap. Retained C uses
the same scope through `cui_bridge_set_text_defaults_v2`. See `docs/CONTROLS.md`.
In immediate C, percentage box sizes use the remaining parent extent after
padding and main-axis gaps, with a floor of zero. A growing TextView omits
its content when its percentage-width column receives a definite zero width
and keeps its document and selection for reopening. See `docs/RESPONSIVE_LAYOUT.md`.
In retained C, use `cui_bridge_set_responsive_panes_v1` on an ordinary Row
or Column with direct Row or Column children. The bridge copies per-pane
minimums and grow weights, uses a row when the current inner width fits,
and stacks otherwise. On an ordinary non-root Row or Column, use
`cui_bridge_set_visual_size` with `-1` to grow either axis, `0` to fit,
or a positive logical size. A child growing inside a definite column can
pass the current width through to TextView or Textarea. Direct pane widths
come from their responsive parent. Use `cui_bridge_set_container_layout_v1`
for per-edge padding and physical alignment, including at the root. Pane
breakpoints use the width inside the padding. A definite ordinary Row
splits remaining width equally among growing Rows, Columns, Labels, TextViews,
Settings, Charts and Commands in the current frame. Retained Scrollable also
shares the width with `cui_bridge_set_visual_size(app, viewport, -1, height)`.
Zero content extents follow the viewport interior in fill mode. Set a positive
scroll extent for taller or wider content. In immediate C, call
`cui_scrollable_fit_width` in a definite Column before beginning the pane.
For Tab focus and keyboard scrolling with hidden bars, use
`cui_scrollable_begin_keyboard_v1` or `cui_base_scrollable_keyboard_v1` from
`cui/cui_scroll_events.h`. Use the matching ordinary finish/end with `NULL`, or
the event finish/end with an event scope. In retained C, enable it with
`cui_bridge_scrollable_set_keyboard_v1`. See `docs/SCROLL.md#scroll-a-pane-with-the-keyboard`.
Pass the resolved options to its paired end. See `docs/SCROLL.md`.
Retained Scrollable and VirtualList accept height `-1` in the same setter.
They fill the inner height of a definite Row or share a definite Column's
height after fixed siblings and gaps. A zero allocation omits the viewport
and keeps its offset. A filling Scrollable also resizes on the edit frame
above an auto-growing Textarea. Use height `-1` and a growing, default or
fixed width. Supply scroll extents for the enabled axes. A single already
collapsed Scrollable, TextView or VirtualList can reopen on the frame the
editor frees space.
See `docs/SCROLL.md#resize-a-reading-pane-when-an-editor-grows`.
A filling VirtualList above a trailing auto-growing Textarea updates
its mounted items and scrollbar on the edit frame. In horizontal mode the
current width selects the item window and the final height sizes its cards. See `docs/VIRTUAL_LIST.md#fit-the-viewport-to-a-retained-pane`
and `docs/SCROLL.md#fill-the-height-of-a-retained-workspace`.
Use `cui_bridge_set_responsive_panes_v2` with
`CUI_BRIDGE_RESPONSIVE_FIT_CONTENT_V2` on a pane whose width follows its
contents. A resolved preferred width raises its numeric minimum. The group
stacks if that width is unknown or the minima and gaps exceed the allocation.
See `docs/RESPONSIVE_LAYOUT.md#fit-retained-panes-to-their-content`.
For a fitting responsive header above a filling document, use a title
Column and action Row with this pane policy. The header's current rows
reserve space before the page assigns the viewport height. See
`docs/RESPONSIVE_LAYOUT.md#stack-a-header-above-a-filling-document`.
For a growing Label, set width to
`-1` in `cui_bridge_label_configure_layout_v1`. A fitting Label, including an
aligned or gradient paragraph, contributes its natural width. A standard
retained Button contributes its label and padding at the current size.
Nonwrapping ButtonGroups contribute their segments and shell, including
compact groups and groups nested in a fitting Column. The neighboring
document can reflow in that step. See `docs/BUTTON_GROUP.md#fit-joined-actions-beside-a-document`.
Toolbars with passive Item captions, standard Buttons, Clipboard triggers and
definite-width Inputs reserve their current width beside a growing pane.
See `docs/TOOLBAR.md#fit-a-toolbar-beside-a-growing-pane`.
A standalone retained Button, Clipboard or linear Progress reserves its
current height next to a filling viewport in a definite Column. For example,
mount a filling TextView and then a Clipboard for a share panel. See
`docs/RESPONSIVE_LAYOUT.md#use-standalone-actions-beside-a-filling-viewport`.
Retained Checkbox, Switch, Toggle and standalone Radio reserve their label
and indicator height beside a filling viewport in a definite Column. They
also work in a growing Form, which measures the width of each field lane.
See `docs/RESPONSIVE_LAYOUT.md#fit-choice-controls-above-or-below-a-viewport`.
Standalone retained Badge, Tag and Kbd labels and a Spinner also reserve
their current height next to a filling viewport in a definite Column.
Short status items can share a Row that fits their preferred widths.
See `docs/RESPONSIVE_LAYOUT.md#keep-status-items-beside-a-filling-viewport`.
A Toolbar can also reserve its height next to a filling viewport in a
definite-height Column. See `docs/TOOLBAR.md#fit-a-toolbar-above-a-growing-viewport`.
An ordinary action Row can also reserve its tallest child's height plus
padding. The C path covers fitting or wrapped Labels at resolved widths,
Buttons, nonwrapping ButtonGroups, Clipboard triggers, Input, InputGroup and
NumberInput, measurable popup triggers and status items. Plain Labels and
wrapping Labels with width `0` share the remaining space. Short captions keep
their natural width. Plain Labels preserve their longest word's width. The
Row reserves the tallest wrapped height before sizing the viewport.
See `docs/RESPONSIVE_LAYOUT.md#fit-an-action-row-above-a-growing-workspace`.
For an always-stacked summary above or below a filling document, use an
ordinary Column with height `0`, a wrapping Label and an action Row. Leave
the widths at `0` to fit measurable contents within the definite page width,
or use `-1` for a full-width summary. Its height includes padding and the gap.
A measurable nested pane can use a fixed width, share the remaining width
or fit its contents when its natural width and the other controls fit in the Row.
A fitting Column containing only plain or configured wrapping Labels of
width `0` can also shrink beside measurable actions. The title and subtitle
wrap together and reserve the new height on the same step.
See `docs/RESPONSIVE_LAYOUT.md#fit-a-stacked-header-or-footer-to-its-content`.
Retained Resizable pane titles, Carousel slide captions and VirtualList row
captions inherit text defaults from the surrounding Row or Column. A wrapping
Resizable title reserves height before sizing its filling viewport. Carousel
and VirtualList keep their configured item sizes.
Content-sized Rows and Columns reserve the complete wrapped paragraph height.
Use a scroll viewport or a line-limited Label when the region has a height limit.
See `docs/LABEL.md#align-a-retained-label-at-its-allocated-width`.
Letter spacing requires a tracking-capable provider. Fitting Rows and Columns
of these controls also contribute their natural size. Input, Textarea and
InputGroup can share a definite Row at width `-1` or reserve a fixed width.
Use the editor's layout record for Input or Textarea and the visual-size
setter for InputGroup. Textarea and TextView wrap at the current width even
with a fixed Input submitted later. A fixed or default-width TextView also
reserves its width beside a growing document, including in a fitting Column.
Set `cui_bridge_set_visual_size(app, document, -1, -1)` to fill a definite
height, such as below a fixed page heading. Growing TextViews share the
remaining height in a definite Column. A zero allocation keeps selection
and scroll while releasing held gestures. An unresolved height uses 200.
See `docs/TEXT_VIEW.md#fill-the-viewport-below-a-page-header`.
An InputGroup or NumberInput sharing that Column reserves its current
frame height, including the InputGroup's occupied block addon rows.
See `docs/RESPONSIVE_LAYOUT.md#fill-the-height-between-a-toolbar-and-a-status-bar`.
Select, Combobox, Menu and DropdownButton reserve the trigger height beside
a filling viewport, directly or in a measurable Row or Form field. Opening
the popup keeps the viewport height. See
`docs/RESPONSIVE_LAYOUT.md#fit-popup-controls-beside-a-filling-viewport`.
Height-fill retained TextView keeps the current line during width changes.
Styled C can opt in with `cui_text_view_with_scroll_anchor_v1` and one zeroed
`cui_text_view_scroll_anchor_v1` per document. See
`docs/TEXT_VIEW.md#keep-the-current-line-visible-as-text-reflows`.
Rows reserve Rating marks and Clear, ordinary Slider widths, and fixed
SliderModel lengths or cross-axis widths.
Definite Columns reserve OtpInput cell height and the height of wrapped or
centered Stepper lanes, including inside definite-width Rows. Any Stepper
Fill mode can reserve a positive height. See
`docs/RESPONSIVE_LAYOUT.md#fit-verification-steps-and-a-code-field-beside-a-viewport`.
Fixed Chart, Table, DataTable, Tree, Form and DescriptionList widths also
contribute. Proportional Overflow uses the Table's actual grid width.
Rows reserve Avatar's diameter, Image's explicit, decoded or placeholder
width, and Icon's resolved width, including inside a fitting Column.
Their heights also contribute beside a filling viewport, directly in a
definite Column or in a definite-width content-sized Row. See
`docs/RESPONSIVE_LAYOUT.md#fit-a-media-header-beside-a-filling-viewport`.
An ordinary retained ColorPicker reserves its inline width and theme padding,
or its palette trigger width. In a definite Column it also reserves the inline
or trigger height beside a viewport with height `-1`. The floating popup
preserves the trigger footprint.
A retained Sidebar reserves its configured or default 255-pixel expanded
width and a 48-pixel collapsed width before its neighbor wraps. Set Sidebar
height to `-1` to fill the workspace Row and move the pinned account footer
with it. See [Sidebar account rail](docs/SIDEBAR.md#lay-out-an-account-rail-beside-the-main-pane).
Other content-sized controls can use a
fixed-width wrapper or an explicit responsive pane policy.
See `docs/RESPONSIVE_LAYOUT.md`.
For a retained C icon rail, see `docs/SIDEBAR.md`. Create separate expanded and
compact regions with `cui_bridge_sidebar_slot_create_v1`. Put one decorative
Icon child in each Item and set the Item text for its accessible name. Nest
Items for expandable branches and use the same selected-item API for all
descendants. Carets queue disclosure changes and pinned Buttons keep ordinary
Click records. A pinned Menu owns its action Items and queues the usual
Menu Change independently of Sidebar selection. Expanded retained C slots
also accept Input, Select, Combobox and DropdownButton. Use the ordinary typed
polls for text, submit, choice and copied menu commands. The expanded account
split button keeps its primary Click independent of the route and commands.
See [Sidebar account actions](docs/SIDEBAR.md#pair-a-primary-account-action-with-a-menu).
The language builders
expose flat Sidebar Items and standalone Menus.
Scope expanded Sidebar labels with box text defaults. When changing the
font on an immediate virtual Sidebar, update entry estimates and revisions.
Retained C updates menu estimates from the enclosing Row or Column scope.
See `docs/SIDEBAR.md#set-typography-for-navigation-labels`.
In a composed Dialog, use a positive Sidebar height or use zero to fill a
direct fixed-height Row in immediate C. Percentage and grow widths also work
beside sibling panes. Retained C uses a pixel width and supports height `-1`
in layouts that assign a height to the Sidebar. Its body scrollbar fits between
the current header and footer. Composed Dialog and AlertDialog reveal newly
focused Body controls without moving the Footer. See
`docs/SIDEBAR.md#put-a-sidebar-inside-a-composed-dialog`.
A named retained Dialog or AlertDialog Body accepts responsive panes.
Give its direct Rows or Columns minima and grow weights with
`cui_bridge_set_responsive_panes_v1`. The Body uses the current panel width
after insets. See `docs/DIALOG_COMPOSITION.md#stack-body-panes-when-the-dialog-narrows`.
For multiple visible Carousel slides, use `cui_carousel_with_basis` and pass
one fraction per slide. Terminal snaps within rounding precision share one stop.
In the retained C bridge, set the fraction on each
Carousel Item with `cui_bridge_set_carousel_slide_basis_v1`. In the language
builders, check `supports_carousel_basis` (`SupportsCarouselBasis` in Go) and
use `carousel_basis` (`CarouselBasis` in Go) on a direct Item. For vertical
layout, probe `supports_carousel_axis` (`SupportsCarouselAxis` in Go) before
configuring the Carousel. Vertical fractions use the viewport height. Probe
`supports_carousel_looping` (`SupportsCarouselLooping` in Go) before enabling
retained edge wrapping with `carousel_looping` (`CarouselLooping` in Go).
Check `supports_carousel_controls` (`SupportsCarouselControls` in Go) for
opt-in arrows and slide markers. The controls share the ordinary Carousel
selection event. Probe `supports_carousel_slots` (`SupportsCarouselSlots` in
Go) to compose passive arrow and marker artwork. Attach arrow slots to the
Carousel and marker slots to the owning Item. The outer button still owns
interaction. Probe `supports_carousel_control_sizes` (`SupportsCarouselControlSizes`
in Go) to set independent arrow and marker sizes with the shared design
scale. Immediate C also offers `cui_carousel_with_layout` for content-sized
slides. Retain one zero-initialized `cui_carousel_fit` per fitted slide and keep
it with the slide ID when reordering. Drive follow-up frames with
`cui_needs_redraw`. In retained C and language builders, the bridge owns
fit measurements. Use `cui_bridge_set_carousel_slide_fit_v1` or
`carousel_fit` (`CarouselFit` in Go) on a direct Item. Probe
`supports_carousel_fit` (`SupportsCarouselFit` in Go) with an older
provider. A valid fraction replaces fit, and enabling fit replaces a
fraction. For freely placed retained navigation buttons, use
`cui_bridge_carousel_adjacent_v1` to check availability and
`cui_bridge_carousel_step_v1` to select and enqueue one copied change.
Probe `supports_carousel_navigation` (`SupportsCarouselNavigation` in Go)
before using the wrapper methods. Query after layout. In immediate C, use
`cui_carousel_with_layout_observe` and the observing arrow and marker helpers
for copied applied selection changes. Copy the callback record by assignment.
The retained bridge and language builders keep their existing selection queue.
Read `docs/CAROUSEL.md` for layout and examples.
For a Command palette inside a dialog, set `cui_command_options.width = -1` to fit
the body. Custom rows measure at the current width in an unclipped column
with a resolvable allocation, including fixed and percentage widths and a
grow column whose cap fits. Resolve side-by-side panes up front with
`cui_responsive_panes` for first-frame heights. Intrinsic sibling widths
otherwise settle on a follow-up. Padding that fills a definite column gives
custom rows zero width on the current frame. In a composed Dialog Body, a narrow
positive palette width can leave zero width for its result rows. Row
measurement must accept zero and return a positive height. Reflow keeps a
fully visible selection in view. Short custom lists retain the measured row
width as the scrollbar track narrows. Default Command search matches Unicode
lowercase substrings in labels and keywords. The immediate C API supports a
custom matcher. Query callbacks see the raw input. Linux AT-SPI can read and
edit the focused plain search field. A Query notice from one native edit
carries accessibility evidence. In retained C, call
`cui_bridge_command_group_create_v1` and add Item actions under the group.
Pass width `-1` to `cui_bridge_set_visual_size` for a fill-width Command.
In retained C, apply `cui_bridge_set_responsive_panes_v1` to its named
Header, Footer or Empty slot to stack controls as the palette shrinks.
Set a positive Empty height to reserve room for stacked controls within
the result viewport cap. See `docs/COMMAND.md#stack-palette-controls-at-narrow-widths`.
Grouped activation uses the same typed queue. See `docs/COMMAND.md`.
Use an enclosing box's text defaults for Command query and row sizing or
ordinary foreground. Retained C uses the same Row or Column setter.
For independent Search, Result, Group and Empty typography, use
`cui_command_with_surfaces_v3` in immediate C or
`cui_bridge_command_set_typography_v1` in retained C. A NULL retained override
restores that role's inheritance. Use the V3 surfaces member to combine
geometry with state-specific result paint. Language builders expose shared
defaults. See `docs/COMMAND.md#style-the-palettes-text-roles-separately`.
For per-state result title paint, use `cui_command_with_surfaces_v2` or
`cui_bridge_command_set_result_text_gradient_v1` in retained C. The prefix
and ellipsis stay centered in the scoped line height and share the gradient.
See `docs/COMMAND.md#set-the-result-title-paint-by-state`.
For matched TextView body and inline code baselines, configure the same
font and metric providers you render with. In a FreeType host register
`cui_font_text_line_baseline` with `cui_set_text_line_baseline_provider`
between frames. The retained SDL host already configures it. See
`docs/TEXT_VIEW.md`.
Settings matches Unicode lowercase substrings in titles, descriptions and
keywords. Search preserves query whitespace and also controls filtered reset.
Use an item matcher for a custom policy. Set Settings width to `-1` in
immediate C or with `cui_bridge_set_visual_size` in retained C to fill a
parent. The retained root Column and definite Rows with measurable siblings
provide current widths. A positive retained Settings width reserves space
before a growing neighbor wraps. Retained C also accepts height `-1` for the
space between fixed workspace rows. A collapsed pane closes its popups and
keeps field values, page selection and scroll. Height zero or unresolved fill
uses the window height minus standard insets. See `docs/SETTINGS.md`.
For shortcut hints, `cui_kbd_format_stroke` uppercases the first Unicode scalar,
including expansions. Use `CUI_KBD_TEXT_CAPACITY` for a complete result. Hosts
own shortcut bindings. Retained C and the five language builders support
typed strokes and accessible names when the provider exports
`cui_bridge_set_kbd_stroke_v1`. Use a literal with older providers.
Use `cui_kbd_styled` for typed hints or `cui_kbd_label_styled` for a literal.
Retained builders probe `cui_bridge_set_kbd_style_v1` separately for responsive
width, wrapping, box paint and typography. Plain typed hints pick up the nearest
text defaults for size and solid color. Use `cui_kbd_binding_stroke` in C to read
the first stroke from a host's winning binding. In the language builders,
resolve the keymap in application code and update the typed stroke.
See `docs/KBD.md` for language examples and renderer requirements.
For loading placeholders, see `docs/SKELETON_RESPONSIVE.md`. Keep motion per
shape, schedule the earliest wake and attach busy state to the application region.

For current-frame intrinsic scroll-body allocation in C Core, read
`docs/SCROLL_LAYOUT.md` and `include/cui/cui.h`. The opt-in APIs require widths
independent of allocated Y, support ordinary GROW descendants and hidden/overlay
bars, and borrow distinct offset floats through end_frame. An absolute child
attached to its actual parent with inherited clipping can fill either resolved
axis using `-1`. See `docs/SETTINGS.md#mount-settings-in-a-dialog` for retained
Settings with a live Select in a composed Dialog Body. Optional 48-byte
track records stage actual fixed track/thumb boxes with independent visibility
and interactivity; INTERACTIVE owns bar enabled policy even when its submitted
semantic is a disabled placeholder, so clear it to author a disabled bar. Compose
positive fixed-height placeholders and register against
a current Y clamp. The lazy LP64 layout payload is 12856 bytes (16 KiB bound),
including for V1 body-only users, with one resource slot unchanged. Additive V2
layout-record version is independent of draw ABI2/background negotiation: it
works in ordinary V1 draw frames and requires no new renderer support. V2 uses
a144-byte copied record/24-byte region policies for Content/Body peers and
a separate intrinsic Footer; it adds only a2560-byte sidecar/one slot (15416
combined). Compose conditional spacers with Column gap0, distinguish OMIT from
present-empty, and retain source inner clipping/possible oversized Footer overflow.
No implicit whole-Outer fallback. Read exact topology and input-policy limits;
this does not install a dispatcher or Base reducers. Failed opt-in frames
have no valid geometry/prepaint snapshot; clear the error and rebuild next frame.
Existing Scrollable/Base/Dialog behavior and five foreign builder APIs do not
acquire this feature automatically. For the additive C six-slot route, read
`docs/DIALOG_COMPOSITION.md`, `include/cui/cui_dialog_composition.h` and its
`_styled.h` companion. Retain surface plus layout through end_frame, open through
`cui_dialog_open_v1`, and resolve sizing against the current viewport each frame.
Header/Title/Description remain independent; Content has intrinsic minimum,
Body scrolls, Footer remains outside Inner. Present-empty differs from OMIT.
The composed route discards previous scoped input and captures before submitting
the first frame after reopening. Use its open helper for every lifetime.
Root/host ownership and foreign slot builders remain open. Read the guide's
validation scope for each example and backend.

For C Button phase-dependent shadows, read `docs/BUTTON_STYLES.md` and
`include/cui/cui_button_styles.h`: the additive surface facade copies at most
eight mixed layers, preserves instance replay, and reports rejected phase
patches independently of activation. Existing styled structs keep their ABI.
The separate C `cui_button_focus_ex` route adds variant-specific focus paint
or an outer ring with the existing focus-visible policy. The generic
`cui_set_outline_offset` places a paint-only box outline. Retained Button and
named Dialog/Notification actions use `cui_bridge_set_button_focus_v1`.
Probe provider support before opting in on a runtime-selected bridge. Read
`docs/BINDING_BUILDERS.md#choose-button-focus-paint` for language methods and
examples. Immediate C joined groups use `cui_button_group_focus_ex`.
Use `cui_button_group_surface_ex` for per-child paint phases or shadows and
read `workspace->status[i]` for rejected patches. The group keeps joined
corners square. See `docs/BUTTON_GROUP.md#style-each-segment` for the workspace,
lifetime and paint order.
For solid or gradient state fills on a standalone C Button, use
`cui_button_surface_ex_v2` in a Draw V2 frame with backgrounds enabled.
Use `cui_button_group_surface_ex_v2` for joined segments with parallel
per-item palettes. Other frames use the ordinary resolved fill. The Button
gallery has a Gradient fills option. Retained C copies fills through
`cui_bridge_button_set_background_v1` for Buttons and named actions or
`cui_bridge_button_group_set_background_v1` for shared segment phases.
Enable Draw V2 first. The five language builders still use solid phase paint.
See `docs/BUTTON_STYLES.md#set-backgrounds-for-button-states`
and `docs/BRIDGE_DRAW_V2.md`.
For immediate C Switch, pass independent track and thumb fills to
`cui_switch_ex_v2` or `cui_switch_events_v2`. These use the same state
background record as Button. Retained C copies individual phases using
`cui_bridge_switch_set_background_v1`, including Settings and DataTable
Switches. The language builders use the ordinary fills.
See `docs/BRIDGE_DRAW_V2.md#style-each-part-of-a-retained-switch`.
Checkbox uses the same state phases on its indicator. Use
`cui_checkbox_ex_v2` or `cui_checkbox_events_v2` in immediate C and
`cui_bridge_checkbox_set_background_v1` in retained C. In immediate C
the selected fill covers checked and mixed marks. Retained C stores a
Boolean. See `docs/CONTROLS.md#checkbox-indicator-fills`.
Use `cui_radio_present_styled_v2`, `cui_radio_events_v2` or
`cui_radio_group_present_styled_v2` for Draw V2 Radio indicator fills. The group
takes a palette per item and a reusable caller-owned workspace. Retained C
copies a shared phase with `cui_bridge_radio_group_set_background_v1` and an
option phase with `cui_bridge_radio_set_background_v1`. Foreign builders omit
these setters. See `docs/RADIO_GROUP.md#style-the-indicators-by-state`.
Use `cui_styled_slider_model_events_v2` to set Draw V2 palettes for a typed
Slider's track, fill and individual thumb surfaces. Retained C copies each
part and phase with `cui_bridge_slider_set_background_v1`. The current value
request and acceptance contracts stay in force. See
`docs/STYLED_SLIDER_MODEL.md#style-the-track-fill-and-thumbs-by-state`.
Use `cui_bridge_slider_set_palette_v1` to copy a theme preset or custom bar,
thumb and ring in retained C. See `docs/SLIDER_PALETTE.md`.
Use `cui_toggle_ex_v2` or `cui_toggle_events_v2` for Toggle surface fills.
`cui_toggle_group_ex_v2` copies a shared palette for each segment to resolve.
Retained C uses `cui_bridge_toggle_set_appearance_v1` and
`cui_bridge_toggle_set_background_v1`, including in keyed DataTable cells.
See `docs/CONTROLS.md#style-the-toggle-surface-by-state`.
Use `cui_progress_ex_v2` for independent linear track and fill brushes.
Retained C copies them through `cui_bridge_progress_set_background_v1` and
opts into value animation or loading via `cui_bridge_progress_set_motion_v1`.
See `docs/PROGRESS.md#style-the-track-and-fill`.
`cui_button_styled_focus_ex` and `cui_button_surface_focus_ex` apply the chosen
mode before the existing focused callback. Their paint-only variants use
independently registered interaction. The focused patch's BORDER field applies
to the structural border. Retained C and all five language builders support
joined action and selection groups, with shared orientation and focus paint.
Immediate C can request synchronous selection approval. Retained C uses
`cui_bridge_button_set_paint_v1` for copied instance, hover, active, selected,
disabled and focus paint. Python, JavaScript, TypeScript and Rust expose the
same phases via `button_paint`. Go uses `ButtonPaint` or `SetButtonPaint`.
Set a phase on an individual Button, also inside groups and named
Dialog/Notification actions. Check `supports_button_paint()` or Go
`SupportsButtonPaint()` before using paint with an older provider.
See the runnable builder examples in `docs/BUTTON_STYLES.md`. Retained C
can set group-wide size and variant with `cui_bridge_button_group_set_style_v1`
and shared phase paint with `cui_bridge_button_group_set_paint_v1`. A child's
fields in the same phase override the group's. The group still sends the
ordinary Click and selection Change. See the runnable schedule in
`docs/BUTTON_GROUP.md#share-segment-styles-in-retained-c`.

For a wrapped ButtonGroup, use `cui_button_group_wrap_ex` in immediate C.
In retained C, check `CUI_BRIDGE_BUTTON_GROUP_SHELL_V1` and call
`cui_bridge_button_group_set_shell_v1`. Set a nominal segment width and
give the group a width cap when the parent width is unresolved. Rows keep
their own joins. The shell can have its own fill, border, corners and root
shadows. See `docs/BUTTON_GROUP.md#wrap-a-group-inside-its-container`.
Put the group and a filling TextView in a definite Column so the group
reserves its current wrapped height during resize. See
`docs/BUTTON_GROUP.md#fit-joined-actions-beside-a-document`.

For cursors, immediate C uses `cui_set_cursor` after submitting the control.
Retained C uses `cui_bridge_set_control_cursor_v1` for Buttons, Checkbox,
Switch, Toggle, Radio, RadioGroup items and the MessageScroller jump Button.
The same setter supports Select, Combobox, Menu and DropdownButton triggers
and Items, ordinary Slider and typed SliderModel. SliderModel shares one cursor
across the track and all present thumbs. Input, Textarea and InputGroup
use the same setter. NumberInput applies it to its field and both steppers.
DatePicker and DateTimePicker apply it to the trigger and optional Clear.
The date entry and popup controls retain their own cursors. Set it on an
InputGroup for the text field and on each
Item for its action. Styled InputGroup Buttons use the theme's hover and
press fills and keep the normal paint while disabled or loading. DEFAULT
chooses an arrow. INHERIT restores the component policy.
The foreign builders omit the setter. See
`docs/INTERACTION.md#customize-a-control-cursor-in-c`.

Typed builder root shadows cover only Row, Column, Label, Button, Badge and
Input. Read `docs/BRIDGE_SHADOWS.md` and the owning `include/cui/cui_bridge.h`
record contract. The exact SDK revision must also provide the typed modules
`bindings/python/cui_bridge/shadows.py`, `bindings/node/shadows.cjs` and
`bindings/rust/src/shadows.rs`; these are readable through this helper. Explicit
empty lists suppress defaults; reset restores defaults. The separate
`docs/BRIDGE_PART_SHADOWS.md` API covers bounded targets such as
Checkbox/Radio indicators, Switch track/thumb, legacy Slider track and popup
panels. Retained C SliderModel supports ROOT, TRACK, FILL and both painted
thumb faces. MAIN aliases TRACK and THUMB aliases the Single or end face.
For retained Command, SEARCH addresses the conditional search bar. ROOT
addresses the frame or an action Item row on its own handle. Textarea,
ordinary NumberInput, InputGroup and its Item actions also support
conditional ROOT (MAIN alias). Query each mounted node. The same setter
styles the InputGroup shell and its addon independently. See
`docs/BRIDGE_PART_SHADOWS.md#editing-frames-and-inline-actions`.
Alert, Bubble and GroupBox expose ROOT (MAIN alias). A Bubble shadow
follows its message surface. Query the installed bridge for these targets.
See `docs/BRIDGE_PART_SHADOWS.md#alert-bubble-and-groupbox-frames`.
GroupBox titles inherit surrounding typography and foreground. A definite
retained Row reserves the width of a fixed GroupBox or one with measurable
children before a growing sibling wraps. See
`docs/CONTENT.md#fit-a-groupbox-beside-a-growing-pane`.
Toggle supports ROOT (MAIN alias), including keyed DataTable cells. Linear
Progress uses TRACK (MAIN alias) and conditional FILL, clipped to the track.
See `docs/BRIDGE_PART_SHADOWS.md#toggle-faces-and-linear-progress`.
Use width -1 with `cui_bridge_set_visual_size` to fit a linear Progress bar
to a definite column or Row share. Width 0 restores 160 and height 0 uses
the selected design size. See `docs/PROGRESS.md#fit-a-retained-progress-bar-to-its-pane`.
Retained C choice controls support ROOT and POPUP in supported layouts,
dialog bodies and Item panels. A Settings Select or keyed DataTable Select
uses the same roles. Query before styling the trigger and menu independently. ROOT and MAIN are distinct concepts; this builder Slider target has no
thumb (the separate C-only typed Base route is not mapped). A RadioGroup
with any authored ITEM indicator names all peers until last reset/removal. Query
reports capability, never current presence; unsupported owner paths reject.
Read matching typed modules `bindings/go/cui/part_shadows.go` and
`bindings/rust/src/part_shadows.rs` as well. Other compound/portal parts remain
outside these bounded mappings. Python deferred CSS/preset requests
normalize through the owning App's selected library at mount/update.

Retained DatePicker, DateTimePicker and popup ColorPicker also support
independent ROOT (MAIN alias) and POPUP shadows. Both ColorPicker roles
are conditional and keep their copied styles in inline HSV mode. See
`docs/BRIDGE_PART_SHADOWS.md#calendar-and-color-picker-shadows` and
`bindings/bridge/examples/date_time_appointment.c`.

Use `docs/BUTTON_GROUP.md` for retained Action, Single and Multiple groups.
The C shell's positive `segment_width` also wraps groups in named Notification
slots, including under a GroupBox. Run the schedule example with
`--notification`.

In Python, check `app.supports_button_group_selection()`, then set direct Buttons
with `button_group(key).children(*buttons)` before setting `selection`. Read
the committed snapshot through `on_change` with `app.dispatch()` or consume
`app.poll_events()` yourself. JavaScript and TypeScript use `app.step()` for
callbacks or `step_only()` with `poll_button_group_notification_v1()`.
`current_selection()` reads the latest live value. Go uses
`ButtonGroup(key).Children(...)`, `ButtonGroupSelection` and
`OnButtonGroupChange` with `Dispatch`. For manual delivery use
`PollButtonGroupEvent`. `CurrentButtonGroupSelection` reads the live value.
Rust uses `build_button_group`, `set_button_group_selection` and
`on_button_group_change`. Use `poll_button_group_notification_v1` to consume
the same queue manually. Apply app mutations after dispatch or in `run_with`.

For a retained C Dock with editable panel membership, call
`cui_bridge_dock_enable_live_panels_v1` between steps and use ordinary Item
creation, text and removal operations. Read
`docs/DOCK.md#open-and-close-panels-in-retained-c` for selection fallback and a
runnable example. Live panel authoring currently requires the C bridge.
To reopen the workspace, use `cui_bridge_dock_save_layout_v1` and
`cui_bridge_dock_restore_layout_v1` with the same Item keys. The app stores
the binary packet and recreates its panel contents before restore. See
`docs/DOCK.md#save-a-retained-workspace`.
For guarded tab close, set `cui_bridge_dock_set_panel_closable_v1` and poll
with `CUI_BRIDGE_COLLECTION_DOCK_CLOSE_REQUEST_V2`. Remove the copied Item
handle between steps only after approval. The [Dock guide](docs/DOCK.md#confirm-before-closing-a-retained-tab)
shows a retained C confirmation dialog.
Mount report actions with `cui_bridge_dock_panel_toolbar_create_v1`. Put
ordinary Buttons, toggles, Input, Select, Combobox, Menu and DropdownButton
in that Row and handle their usual notifications. Use
`CUI_BRIDGE_VALUE_MENU_COMMAND_V1` for copied toolbar commands. The split
primary action keeps its own activation. [Toolbar command menus](docs/DOCK.md#add-a-command-menu-to-a-retained-panel-toolbar). [Toolbar editing](docs/DOCK.md#edit-or-filter-from-a-retained-panel-toolbar)
shows how to acknowledge Enter and fit a choice in the 32-pixel strip.
Mount DatePicker or DateTimePicker with SM or XS in the same Row and poll
ordinary date or date/time values. The calendar opens beyond the strip.
Use panel content for a separate numeric date entry.
[Toolbar dates](docs/DOCK.md#pick-a-date-from-a-retained-panel-toolbar).
A toolbar ColorPicker starts with an XS palette and keeps its committed color
when the panel moves or becomes inactive. Poll `CUI_BRIDGE_VALUE_COLOR_RGBA_V1`.
[Toolbar colors](docs/DOCK.md#pick-a-color-from-a-retained-panel-toolbar).
See the [workspace example](docs/DOCK.md#add-actions-to-a-retained-panel-toolbar).
Use `cui_bridge_dock_set_panel_controls_v1` to [place Maximize and Close](docs/DOCK.md#place-the-built-in-panel-controls).
Menu Close uses the same copied request as the icon and shortcut.
Set Dock visual width or height to `-1` to fill that axis. A definite Row
shares width with other growing panes and gives its inner height to a growing
Dock. In a root Column, give a workspace Row height `-1` between fixed-height
toolbars. The Row passes its current height to the Dock when the window resizes.
Above a trailing auto-growing Textarea, a filling Dock with definite width
sizes tab groups and nested splits on the edit frame. The allocation changes
pane bounds and divider ranges while preserving the saved layout. See
[Dock and editor layout](docs/DOCK.md#keep-a-dock-above-a-growing-editor).
See [retained height allocation](docs/RESPONSIVE_LAYOUT.md#fill-the-height-between-a-toolbar-and-a-status-bar).

## Compose and verify

For a copy button in immediate C, include `cui_clipboard.h`, retain a zeroed
`cui_clipboard_state`, and use `cui_clipboard` with a fixed value or `get_value`.
Register the context clipboard with `cui_set_edit_clipboard`. A deferred
writer copies the UTF-8 first and resolves its ticket with
`cui_clipboard_complete` on the UI thread. Retained C uses `CUI_BRIDGE_CLIPBOARD`
and can capture typed native results in the wide collection poll. Its square
trigger reserves the current design size beside a growing document in a
definite Row. Dedicated language builders remain open. See `docs/CLIPBOARD.md`.

CUI's C API composes visible UI every frame; application data and explicit models
persist. Language builders have their own retained authoring facade over this
engine. Follow that binding's event and ownership contract.

- Use stable IDs for interactive elements, including reordered rows. Retain values,
  edit buffers and explicit models for their documented lifetimes.
- Balance successful begin/end calls. Paint borrowed draw data before the next
  frame; keep borrowed inputs alive for the documented interval.
- Use real declared APIs, types and callbacks. Read each chosen component's
  scope, feature status and limitations; 78 catalog families do not imply full
  behavior, binding-option or platform parity.
- Keep portable UI separate from host and renderer code. Build the unchanged
  chosen example first, then implement the requested UI and its interactions.
- Compile with warnings. Test triggering interactions and expected state changes,
  keyboard/focus behavior and responsive bounds where relevant. A screenshot or
  successful compilation alone does not establish interaction correctness.

For repository builds:

```sh
cmake -S . -B build -G Ninja
cmake --build build
python scripts/test_local.py --build-dir build
```

For portable builds set `-DCUI_BUILD_NATIVE=OFF`; binding and standalone-bundle
builds use their own guide commands. On Linux, native automated tests must use
invisible Xvfb through the wrapper, never DISPLAY=:0 or a user's Wayland session.
See `docs/PERFORMANCE.md#hosted-check-scheduling` for which hosted jobs run the offline skill suite.
Linux keeps runtime sockets in a private directory under `/tmp`. Set `TMPDIR`
to a disk-backed directory for large test artifacts.
Browser tests run headless. GPU observations unsupported by the virtual display
remain explicitly deferred. Never auto-launch a native example on the desktop
as an automated check. Report what actually ran and which host/backend it used.

For reusable C typography roles use `cui_typography_resolve` and
`cui_typography_text`. The token carries font family, weight, size, line
height and finite `style.letter_spacing`. Check
`cui_text_capabilities(ui) & CUI_TEXT_CAP_LETTER_SPACING` before using a
nonzero value.
See `docs/TYPOGRAPHY_TOKENS.md` at the matching revision.
The Theme gallery demonstrates the bundled Geist and Geist Mono faces. Map
family IDs in its copied samples to the IDs registered in your own text
provider. See `docs/TYPOGRAPHY.md#try-font-families-in-the-browser`.
Its Noto Sans choices compare the width axis on the same variable font.
Register separate native family IDs with `cui_font_register_style_with_axes`
and `wdth` coordinates of 100 and 75 to reproduce the comparison.
See `docs/TYPOGRAPHY.md#use-a-regular-and-condensed-family-in-c`.
Run `bridge_typography_example --native-width BODY_FONT VARIABLE_FONT` to
switch widths in a retained SDL workspace. See
`docs/TYPOGRAPHY.md#select-faces-and-formatting-in-retained-c` for setup.
The Theme paragraph preview copies the selected wrap mode and line height into
the C example. A line height of 2× at size 24 becomes 48 logical units.
Native Sokol GLCORE and SDL_GPU support tracking with Bidi enabled. Configure
Core and the renderer with the same font. Both use physical glyph coverage for
solid text and color spans at uniform densities through 16× and support linear
glyph gradients there. SDL_GPU samples gradient paint at the drawable pixel
center even when glyph coverage falls back to 1×. See
`docs/LETTER_SPACING.md#configure-the-provider`.

Use `cui_text_paragraph` to choose word wrapping, explicit breaks only or
`CUI_TEXT_WRAP_ANYWHERE` inside a constrained box. Retained C Label accepts
`CUI_BRIDGE_LABEL_WRAP_ANYWHERE_V1` via `cui_bridge_label_configure_layout_v1`.
See `docs/TEXT.md#choose-how-a-paragraph-wraps` for the C example and
cluster, overflow and paint rules. A word that remains too wide after a word
break wraps again at a grapheme or shaped-cluster boundary.
The Canvas gallery uses the enclosing paragraph's base direction when painting
wrapped lines. It checks apparent wrap overflows with bounded whole-run
measurements so kerning can keep words on their current row. Cluster tracking
and contextual caret geometry still require a native shaping provider. See the
Theme example in `docs/TYPOGRAPHY.md`.

Use `cui_set_text_defaults_v2` on an open box so ordinary and rich Labels
and plain typed Kbd hints inherit field-specific typography. Set each
override bit in `fields`. An explicit zero weight or line height resets
that property to regular weight or natural height. In retained C, use
`cui_bridge_set_text_defaults_v2` on a Row or Column and
`cui_bridge_register_font_face_v1` to load a family or variant into an SDL app.
For a native variable font, use `cui_font_register_style_with_axes` in
immediate C or `cui_bridge_register_font_face_with_axes_v1` in retained SDL C.
Each registered instance fixes its axes for measurement and paint. Use the
existing family/weight style key and the font's supported ranges.
See `docs/TYPOGRAPHY.md#register-a-variable-font-once-per-style`.
Use `cui_font_register_weight_variants` or
`cui_font_register_memory_weight_variants` on the native C font provider to
open several named weights with shared axes in one transaction. Set each
weight's numeric `wght` coordinate and pass other axes, such as `wdth`, once.
The memory variant borrows immutable bytes through the lifetime of the faces
and any layouts that retain them. Refresh cached text metrics between frames.
See `docs/TYPOGRAPHY.md#use-a-regular-and-condensed-family-in-c`.
For TTC or OTC files and named variable instances, use
`cui_font_open_face`, `cui_font_open_memory_face` or
`cui_font_register_style_face` in native C, or
`cui_bridge_register_font_face_with_axes_v2` in retained SDL C.
Collection indices start at zero and named instances at one. See
`docs/TYPOGRAPHY.md#select-a-face-from-a-font-collection`.
On Linux, `CUI_BUILD_FONTCONFIG=ON` enables the system-font provider.
Use `cui_system_fonts_match` with an installed family. Opt into substitution
for `sans-serif`, `serif` or `monospace`. Use `cui_system_font_register`
to install the match in a C style slot between frames.
See `docs/TYPOGRAPHY.md#use-an-installed-system-font-on-linux`.
The language builders expose size and foreground. See
`docs/TYPOGRAPHY.md#select-faces-and-formatting-in-retained-c` and
`bindings/bridge/examples/typography.c`.
Notification title and message also inherit box typography. Responsive cards
wrap at their current width. In retained C, apply the same setter directly to
the Notification to override its Row or Column ancestry. See
`docs/NOTIFICATION_COMPOSITION.md#set-the-cards-typography-in-retained-c`.
Input and Textarea fit the Notification slot width, with a positive width
acting as a cap. See `docs/NOTIFICATION_COMPOSITION.md#edit-a-comment-inside-the-card`.
Use `cui_slider_ex` for named sizes and definite widths on the ordinary
Slider. Retained C uses the shared design size and visual width setters.
Both preserve the scalar value and its existing Change path. See
`docs/DESIGN_SIZES.md#size-an-ordinary-slider`.
The shared retained design size setter scales SliderModel track and thumbs as
well. INHERIT restores the custom `rem` in its versioned config. See
`docs/BRIDGE_SLIDER_MODEL.md#values-authoring-and-lifetime`.
A horizontal SliderModel configured with `CUI_BRIDGE_SLIDER_PARENT` shares
the remaining width in a definite retained Row. Zero allocation omits it and
expires drag receipts. See `docs/BRIDGE_SLIDER_MODEL.md#share-width-with-another-pane`.
Choose from nine named C weights, including Thin, Extra Light, Light, Extra
Bold and Black. Use `cui_text_weight_number` for numeric ordering. Register
the corresponding native face for each family, weight and style you use.
See `docs/TYPOGRAPHY.md#choose-a-font-weight`.
Built-in Tabs labels use box typography for drawing, truncation and scroll
range. Named sizes keep their label size. See
`docs/CHOICE.md#share-typography-with-a-tab-strip`.
Dock also uses the scope for built-in titles in groups and single panels.
A scoped single-panel title shortens within its lane while the Close button
and full semantic name stay available. See
`docs/DOCK.md#share-typography-with-panel-titles`.
Register an actual condensed font under a separate family ID. A retained
static Table's built-in cells and caption inherit the enclosing face and
line height. Rows fit one line plus the default insets. Named Table sizes
retain the cell font size. See `docs/TABLE.md#use-a-condensed-face-in-a-retained-table`
and `bindings/bridge/examples/typography.c`.
Set width `-1` with `cui_bridge_set_visual_size` for a retained C Table to
follow a definite Column or share a definite Row. Pair it with a growing track and
`CUI_BRIDGE_TABLE_GRID_PROPORTIONAL_FIT_V1` to fit narrow panes.
An unresolved allocation uses the 480-pixel default. See
`docs/TABLE.md#fit-a-retained-table-to-a-responsive-pane`.

For an aligned, wrapping retained C Label use
`cui_bridge_label_configure_layout_v1`. Width `-1` fills its allocation,
`0` fits, and a positive width fixes the size. Set
`CUI_BRIDGE_LABEL_NO_WRAP_V1` to keep only hard breaks. Fixed and growing
widths can use `CUI_BRIDGE_LABEL_CLIP_V1`. The nearest typography scope still
applies. In a definite Column, ordinary and configured Labels reserve their
wrapped height before a sibling fills the remainder. Fitting and growing
Labels need a definite positive inner width. Pass `NULL` to reset. See `docs/LABEL.md` and
`bindings/bridge/examples/responsive_workspace.c`.
Use `CUI_TEXT_ALIGN_START` or `CUI_TEXT_ALIGN_END` for a paragraph or typography
token. Retained C Label uses `CUI_BRIDGE_LABEL_ALIGN_START_V1` and
`CUI_BRIDGE_LABEL_ALIGN_END_V1`. Soft wraps share the surrounding paragraph's
reading direction. Neutral paragraphs default to LTR. See `docs/TEXT_ALIGNMENT.md`.
With native letter spacing, an intact line keeps its full shaped width for
alignment and gradients even when a narrow pane clips it. Use
`CUI_TEXT_WRAP_NONE` for the same behavior in immediate C paragraphs. See
`docs/LETTER_SPACING.md#shaping-and-negative-values`.
Hosts with just a text measurement callback use whole-run advances for fitting
and placing paragraph lines. Core estimates soft breaks from grapheme widths and
splits a selected row again if its measured width exceeds the pane.
Wrapped rows keep the validated paragraph and original byte offsets. See
`docs/UNICODE_WRAP.md` for the Canvas scope.
Use `cui_text_ellipsis_v2` in immediate C or `CUI_BRIDGE_LABEL_ELLIPSIS_V1`
with a fixed or growing retained C Label for a one-line preview. The marker
sits at the first paragraph's reading end, even across U+2028. The full text
stays in the accessible name. See
`docs/LABEL.md#shorten-a-label-to-one-line`. Use `cui_text_clamp` or
`cui_bridge_label_configure_layout_v2` to keep up to 64 wrapped lines at a
definite width. See `docs/LABEL.md#limit-a-wrapping-label-to-a-few-lines`.
Use `cui_bridge_label_set_text_gradient_v1` for a retained C Label's linear
glyph paint on a renderer that supports linear text paint. Supply two to eight copied
RGBA stops on a normalized axis. A per-line anchor uses the row's full line height.
Pass `NULL` to restore the solid foreground.

Input, Textarea and Editor default to Ctrl/Command+A, Ctrl/Alt+Left/Right word
movement, Home/End and Shift selection. Immediate C can consume a targeted key
before submitting the field. Retained C uses
`cui_bridge_set_suppressed_edit_keys_v1` to replace an exact list of suppressed
key chords on Input, Textarea, Editor, Input Group and NumberInput. Empty
restores defaults. Python, JS/TS and Rust use `supports_edit_shortcuts` and
`suppress_edit_keys`. Go uses `SupportsEditShortcuts` and `SuppressEditKeys`.
Use the provider probe before configuring a field. `docs/INPUT.md` has runnable
examples and the exclusions for composed controls. Retained plain Input,
Input Group, Textarea and Editor have bounded undo and redo. A changed value
from `cui_bridge_set_text` starts a new history. Writing back the same text
keeps history. Password fields have no undo history. Retained SDL connects
Input, Input Group, Textarea, Editor, Command search, Combobox query and
NumberInput to the system clipboard. An empty clipboard preserves text and
selection. Password fields allow paste and block copy and cut. Immediate C
can set a context default with `cui_set_edit_clipboard` from
`cui_platform.h`. Explicit field providers take precedence. The WASM gallery
uses trusted shortcut and direct browser clipboard events on focused public
text fields. See `docs/INPUT.md` for setup and
`docs/NUMERIC.md` for numeric draft validation.
For focused public Input and Textarea, the Linux AccessKit adapter reads the
opt-in Core value and selection, and routes caret and selection changes through
`cui_queue_text_input_selection_v1`. The request uses UTF-8 grapheme boundaries
and the current text-owner generation. The AccessKit-enabled retained SDL
provider reserves the value buffer automatically. AT-SPI SetTextContents uses
`cui_queue_accessibility_text_replace_v1` for undoable whole-value edits through
the normal editor rules. C hosts can use
`cui_queue_accessibility_text_replace_range_v1` for atomic insertion, deletion
or replacement at UTF-8 grapheme boundaries. The optional Linux provider uses
this queue for AT-SPI InsertText and DeleteText on focused plain fields.
Matching Linux providers also handle AT-SPI copy, cut and paste on focused
editable plain Input and Textarea. The C host API
`cui_queue_accessibility_text_clipboard_v1` takes a range or paste offset
in UTF-8 bytes. Use the standard clipboard provider and read the next
snapshot to observe the effect. See `docs/NATIVE_ACCESSIBILITY.md`.
`cui_get_text_input_line_starts_v1` returns Textarea's
resolved visual row starts for native AT-SPI line queries. AT-SPI word queries
use the editor's Unicode segmentation, including across wrapped and long lines.
Styled Input and visible Textarea rows expose native extents and point queries
across shaping runs when the renderer provides a distinct, nonoverlapping
cluster per grapheme. Logical offsets stay stable across visual ordering.
Textarea geometry follows reflow and scroll. See
`docs/NATIVE_ACCESSIBILITY.md#focused-public-text`. The opt-in Linux provider
exposes availability independently of read-only state. See
`docs/NATIVE_ACCESSIBILITY.md#mapping-and-limits`. The gallery uses
the same API for browser caret and selection requests on focused public Input
and Textarea. See `docs/ACCESSIBILITY.md#focused-browser-text-controls`.
In Command and ComboBox,
plain Up/Down navigate results and Command+Up/Down moves the query caret,
including Shift selection. In an open ComboBox, plain Home/End navigate results
and modified Home/End act on the query. `docs/INPUT_SUBMIT.md`
shows how retained C and all five language bindings can opt into Submit with
text at each eligible Enter on Input and InputGroup. Probe the builder's
support and choose callback dispatch or manual polling. Go uses `OnSubmit`
and `CaptureSubmit`; the other bindings use `on_submit` and `capture_submit`.
Editable NumberInput shares horizontal word keys and uses Up/Down to step.
Focused NumberInput also publishes the bounded draft and single selection
through Core's public text snapshot. Linux AT-SPI text edits and the
NumberInput gallery's DOM Set Value follow the numeric draft grammar.
The focused field retains its Textbox role. See
`docs/NUMERIC.md#read-and-edit-the-focused-draft-with-assistive-technology`.
Box typography styles the value and immediate C prefix and suffix together.
Explicit sizes retain their font size. See `docs/NUMERIC.md`. Single-line Input keeps
its caret in place on Up/Down. Textarea
navigates visual rows and keeps a full-width wrap caret and its IME anchor inside
the viewport. A definite retained Column sizes a trailing Textarea at its
current width on resize. See
`docs/TEXTAREA.md#reflow-a-retained-textarea`. Growing single-line Input uses
the current layout width. Set
`width = -1` in a sized parent and query the actual offset with
`cui_input_scroll_x` after a completed frame. The query is C-only. Integrated
single-line Input inherits `cui_set_text_defaults_v2` for typography and
foreground. Wrap it in a box to style its hit tests, caret and painted text
together. Explicit component sizes keep their font size. See
`docs/INPUT.md#use-the-boxs-typography`. Command also inherits this scope
for its query, headings, result rows and empty message. Custom row measure
callbacks receive the resolved font size. Single-line Input Group shares
the same font across the editor and built-in addons. Inferred widths shrink
as needed to leave room for editing. See `docs/COMMAND.md` and `docs/FORMS.md`. Textarea
rewraps in the same frame with an explicit width or with `width = -1` inside
an unclipped column with a fixed or resolvable percentage width. Percentage
widths can use the viewport or a fixed ancestor across nested columns and
rows with zero gap. A grow column whose width cap fits also resolves, as does
a grow clipping ancestor inside a known, unclipped column when padding fits.
Styled Textarea uses `cui_set_text_defaults_v2` for font style, size, line
height and foreground. An explicit design size keeps its font size and
padding. The same scoped metrics drive wrap, paint and IME. During a width
or typography change, pointer selection uses the last painted rows when the
document, wrap mode and font-provider revision match. No-wrap Textarea reuses
plain-text row measurements across width changes. For sibling allocation,
`cui_textarea_reflow_v1` wraps a growing field in the same frame, including
folded lines and atomic inline tokens. Scrollbars use the resolved viewport.
Keep its state and row array available through `cui_end_frame`, handle
changes synchronously and check frame errors after layout. Retained C
applies the path automatically to eligible growing Textareas. Tall
viewports use the shared frame command capacity for visible paint.
Legacy unresolved Textarea and Command custom heights can need a following
redraw. Width zero
rewraps immediately at the 280-pixel default. Input, Textarea and Editor show
their insertion caret only while focused and editable. Reduced motion and
active IME composition keep it steady. Read-only fields can still select and
copy text. SDL3 hides the caret while the window is inactive, preserving the
field and selection. In a deadline-aware C host, use `cui_get_redraw_schedule`
after a frame to separate immediate redraw from the next caret edge. Advance
elapsed time after waking. A manual SDL3 loop can poll, then call
`cui_sdl3_wait_redraw` and sample `cui_sdl3_frame_delta` before submitting.
Input and Textarea preserve the cursor and selection during a finger pan.
A completed tap places the caret on release. See `docs/INPUT.md` and
`docs/TEXTAREA.md`.
The responsive starter passes `.redraw_deadlines = true` to
`cui_sdl3_run_with_options` and uses the same frame delta in the SDL callback.
Older loops can keep using `cui_needs_redraw`.
See `docs/CORE.md#redraw-scheduling`. Ctrl+Left/Right or Option+Left/Right moves by word.
Command+Left/Right goes to the value or visual row edges. Command+Up/Down
goes to the value or document edges in plain text fields. Add Shift to extend
selection. See `docs/INPUT.md` for the shared policy and compound-control keys.
OtpInput also keeps its editable cell caret steady during reduced motion or
IME preedit. Immediate-mode hosts schedule its nonzero `next_wake_seconds`
on the supplied clock. For NumberInput in a definite Column, use
`.width = -1` in immediate C or `cui_bridge_set_visual_size` with `-1, 0`
in retained C. A definite retained Row can also allocate its remaining width.
Step buttons shrink as the editor's width changes. Leave retained width at
zero for automatic width, which the Row reserves before growing its siblings.
Settings manages its own fields. See `docs/NUMERIC.md#fit-numberinput-to-a-form-or-row`.
Large OtpInput fields can need a wider container or horizontal scrolling.
In a definite retained Row the code length and named size reserve space
before growing siblings wrap.
See `docs/DESIGN_SIZES.md` and `docs/OTP.md`.
For retained C Input, `cui_bridge_input_configure_layout_v1` sets width,
height, design size, read-only and alignment. Use
`cui_bridge_input_set_placeholder_v1` for the copied hint. A definite Column
reserves an Input's current height before sizing a filling sibling. The Settings
renderer manages its own fields. Python and JS/TS use `input_layout` and
`placeholder` with `supports_input_layout`. Go uses `InputLayout` and
`Placeholder` with `SupportsInputLayout`. Rust uses `input_layout` and
`placeholder` with `supports_input_layout`. See `docs/INPUT.md` for working examples.
For retained C Textarea sizing, wrapping, read-only and Tab behavior, use
`cui_bridge_textarea_configure_layout_v1` from `include/cui/cui_bridge.h`.
`cui_bridge_set_detail_text` copies the placeholder. Python and JS/TS use
`textarea_layout` and `detail` with the `supports_textarea_layout` probe.
Go uses `TextareaLayout` and `Detail` with the `SupportsTextareaLayout` probe.
Rust uses `textarea_layout` and `detail_text` with `supports_textarea_layout`.
Use Styled C `cui_textarea_reflow_v1` for a field whose width a sibling
allocates. Wrapped and unwrapped rows and visible overlays use the new
width in that frame. The retained bridge applies this path to eligible growing
fields. Fold and inline-token authoring uses the immediate C edit model.
Place an auto-growing editor in a definite Column. It can be grouped in
definite-width Rows or Columns with height `0`. A Row reserves
its tallest child's current height. A responsive pane group uses the
tallest pane side by side and adds the pane heights and gaps when stacked.
For a report with a Row of fixed-height previews, give the Row definite width
and height `0`. Its tallest visible preview reserves height beside a filling
document, including after a resize. Keep each preview's height fixed or use
its default. See `docs/RESPONSIVE_LAYOUT.md#fit-a-preview-row-beside-a-filling-document`.
For same-frame resize from typing in a trailing editor, use a single filling
TextView, Scrollable, VirtualList, DataTable, Tree,
MessageScroller, Sidebar, Settings, Resizable or ordinary Row with visual height `-1`
in an ordinary definite Column. DataTable resolves current data requests, Tree aligns visible Item
reveals, and MessageScroller keeps the tail or reading position within the
new scroll limits. Sidebar keeps its header above the clipped body and moves
the account footer with the rail. Settings fits its page and navigation
in the splitter or compact stack. Resizable fits its divider and a filling
TextView directly in a pane or inside a plain Column. In a filling Row,
use resolvable widths for side-by-side viewports. A DataTable or Tree can
keep its default width beside a TextView that takes the remaining width.
A definite Column can share height across multiple supported filling panes,
such as a TextView and VirtualList, on the edit frame.
See `docs/RESPONSIVE_LAYOUT.md#fit-stacked-panes-above-a-growing-editor`.
A filling responsive group with definite width also fits on the edit frame.
Its filling panes share the height when stacked. See
`docs/RESPONSIVE_LAYOUT.md#stack-a-filling-workspace-above-a-growing-editor`.
Put the editor first for same-frame resize with other panes.
See `docs/TEXT_VIEW.md#keep-a-document-aligned-with-a-growing-reply`
and `docs/TABLE.md#fit-a-retained-datatable-to-a-responsive-pane`.
See `docs/TEXTAREA.md` for examples and provider compatibility.

Combobox filters label substrings using Unicode lowercase. Query edits keep
the committed option until activation. In a modal, Escape closes the Styled
list first and keeps query focus and selection. Typing before Escape in the
same frame updates the query while suggestions close. A custom
Base list can bracket its popup using `cui_begin_focus_scope_v1` with the
query ID as `escape_trigger`. See `docs/CHOICE.md`.

Use `CUI_BRIDGE_VALUE_COMBOBOX_V1` with the retained C value poll to
distinguish aggregate query edits and confirmed selections. Python uses
`poll_combobox_notifications_v1`, JS/TS and Rust use
`poll_combobox_notification_v1`, and Go uses `PollComboBoxNotificationV1`.
Probe with `supports_combobox_notifications` or Go's
`SupportsComboBoxNotifications`. Each typed poll copies the query and drains
the same queue as legacy handlers. Python, JS/TS and Rust use
`on_combobox_change` for both reasons in ordinary post-step dispatch. Go uses
`OnComboBoxChange`. JS/TS probe `supports_combobox_callbacks` for addon
compatibility. Restore ordinary Change with Python `None`, JS/TS `null`,
Go `SetComboBoxChangeHandler(nil)` or Rust `clear_combobox_change_handler`.
See `docs/BRIDGE_VALUE_NOTIFICATIONS.md` for the deployment forms.

For nonmodal Select or flat Menu inside a dialog, set `popup.overlay.modal = false`.
Escape can dismiss the popup while the trigger keeps focus. MenuTree and
DropdownButton dismiss one menu level per plain Escape. See
`docs/CHOICE.md#use-select-inside-a-dialog` and `docs/MENU_EVENTS.md`.
Built-in List, Select, Combobox and flat Menu option rows can inherit
`cui_set_text_defaults_v2` from a surrounding box. Positive row heights stay
fixed. Named sizes keep their font size. Select and Menu triggers,
Combobox queries and multi-selection chips use the scope. Combobox shares
the resolved query font with its caret and hit test. Positive retained Combobox
heights stay fixed. Fixed retained Selects ellipsize at their allocated width. Use the current viewport for responsive popup row counts.
See `docs/CHOICE.md#share-typography-with-built-in-option-labels` for the C code.
Mounted List, Select and Combobox options expose one-based positions and
logical set sizes. Combobox uses the filtered matches. When composing a
Base List, put the total on the enclosing Listbox for Linux AT-SPI.
PageUp and PageDown move the active option through a bounded List, Select
or Combobox without committing a choice. Hidden scrollbars still allow paging.
List, Select and Menu typeahead matches UTF-8 label prefixes. SDL3 provides
printable keys from the keyboard layout when no text-input session is active.
Enter confirms the choice or invokes the command. See `docs/CHOICE.md` for the
custom host contract.

An overflowing Menu level can show a shared scrollbar. Drag to the bottom or
press End on the bar to reveal the last command. See `docs/SCROLLBAR_APPEARANCE.md`.

For retained C Menu and DropdownButton Item activations, request
`CUI_BRIDGE_VALUE_MENU_COMMAND_V1` after probing the capability. Python uses
`poll_menu_command_notifications_v1`, JS/TS and Rust use
`poll_menu_command_notification_v1`, and Go uses
`PollMenuCommandNotificationV1`. Probe `supports_menu_command_notifications`
or Go's `SupportsMenuCommandNotifications`. The typed record is ACTIVATE and
its legacy snapshot is CHANGE. The poll drains the shared queue, so use one
path per side effect. Register `on_menu_command` on the owner in Python, JS/TS
and Rust, or `OnMenuCommand` in Go, to receive the typed record after a step.
Restore legacy Change with Python `None`, JS/TS `null`,
Go `SetMenuCommandHandler(nil)`, or Rust `clear_menu_command_handler`.
Keep the DropdownButton primary action in its ordinary Click handler.
A closing command collapses the trigger in that frame's completed accessibility
snapshot. Use `toggle_semantics` and `toggled` on the immediate C primary
action to expose its pressed state as a Button. The trigger retains popup
semantics, and the Link variant keeps its Link role.
See `docs/DROPDOWN_BUTTON_METADATA.md`.
See `docs/BRIDGE_VALUE_NOTIFICATIONS.md`.

Retained C Command uses `CUI_BRIDGE_VALUE_COMMAND_V1` for query, selection
and Item confirmation. Probe the bit and drain the existing queue. Query
and selection belong to the Command. Confirmation belongs to the Item.
Use the source/index flags to interpret input evidence. Python and JS/TS
expose `command` through the shared interaction poll. Go uses
`InteractionCommandV1` and Rust uses
`InteractionNotificationCategoryV1::Command`. On the palette register
`on_command_change` and `on_command_activate` in Python, JS/TS and Rust or
`OnCommandChange` and `OnCommandActivate` in Go. Probe
`supports_command_notifications` or Go's `SupportsCommandNotifications`.
A confirmation originates on its Item. Restore the corresponding legacy
callback with Python `None`, JS/TS `null`, Go's handler setters with `nil`,
or Rust's `clear_command_change_handler` and `clear_command_activate_handler`. See
`docs/BRIDGE_VALUE_NOTIFICATIONS.md#command-query-selection-and-activation`.
In immediate C, use `cui_command_with_actions_v1` for a host action ID shared
with the keymap. Default rows can look up a focus-scoped binding before the
global fallback. Copy `cui_command_host_activation_v1` during dispatch to process
it after the frame. Use one observation path for the effect. See
`docs/COMMAND.md#connect-a-palette-to-your-apps-actions`.
Use `cui_command_with_actions_v2` when actions can retire their owner.
Its read-only predicate suppresses confirmation after retirement. Keep
borrowed data alive through the call and close afterward. See
`docs/COMMAND.md#retire-an-action-owner`.
For retained C, use `cui_bridge_command_item_set_action_v1` to copy the ID
and optional resolved key. Drain `CUI_BRIDGE_COLLECTION_COMMAND_ACTION_V2`
with the wide poll after step for the captured ID. Language builders keep
the ordinary Item activation. See
`docs/COMMAND.md#dispatch-retained-actions-after-the-step`.
Use `cui_bridge_command_set_presentation_v1` in retained C to hide search,
accept app-filtered results, or remove the frame. The workspace example runs
with `--quick-actions` or `--app-filtered`. Existing language builders keep
the default presentation. See
`docs/COMMAND.md#choose-a-quick-action-or-app-filtered-palette-in-retained-c`.
Use `cui_bridge_command_separator_create_v1` to divide retained C results.
The separator counts toward the 64-row cap and has no activation. Remove it
with `cui_bridge_node_remove`. See `docs/COMMAND.md#divide-retained-command-results`.
Use `cui_bridge_command_set_highlight_v1` to reveal an app-suggested Item or
clear with an empty handle. It is silent. Request `cui_bridge_command_request_focus_v1`
when opening the palette. Focus applies after input and layout for that step.
See `docs/COMMAND.md#set-the-highlight-and-focus-in-retained-c`.
Command publishes the final highlight on its submitted Option after input.
With palette focus, the visible highlight is the active option. An offscreen
result becomes active after reveal. See `docs/COMMAND.md#expose-the-highlighted-result`
for browser and Linux scope. Custom C widgets use the Core active-option
setter and finalized accessor in `docs/ACCESSIBILITY.md#active-options`.
Command fits built-in single-line labels and headings with a grapheme-safe
ellipsis at the current width. Search and accessible option names keep the
full text. See `docs/COMMAND.md#fit-long-result-labels-and-headings`.
Use `cui_command_with_surfaces_v1` for frame, search and action-row fills,
borders and corners. Draw V2 supports phase-specific brushes on all three
parts. Retained C copies styles with `cui_bridge_command_set_part_style_v1`
and search brushes with `cui_bridge_command_set_search_background_v1`.
ROOT and MAIN shadows target the frame and action rows. The language
builders omit these C authoring APIs. See `docs/COMMAND.md#style-the-frame-and-results`.
In retained C, call `cui_bridge_command_slot_create_v1` for Header, Footer or
Empty content. Slot controls keep their own events. Set busy state with
`cui_bridge_command_set_loading_v1` between steps. Existing results stay usable.
A definite palette gives its current content width to a growing direct child
in a slot, including a TextView using width `-1`. With an intrinsic Row sibling,
the slots receive the completed width on a follow-up redraw. Empty uses the
list viewport and its insets. See `docs/COMMAND.md#fit-a-document-inside-a-slot`.
Use `cui_bridge_command_item_content_create_v1` to compose a passive retained
result in C. The Item title and keywords still determine filtering and
accessibility. See `docs/COMMAND.md#compose-a-retained-command-result`.
Opt into retained Command cancel requests with
`cui_bridge_command_set_cancel_requests_v1` and
`CUI_BRIDGE_COLLECTION_COMMAND_CANCEL_V2` in the wide poll. For a composed
Dialog, set `CUI_BRIDGE_DIALOG_NO_ESCAPE_DISMISS_V1` and decide after the
request. See `docs/COMMAND.md#handle-escape-in-a-retained-command-dialog`.

Inside a Dialog or Sheet, a nonmodal Popover claims Escape when its own
trigger has focus. Rejection keeps the event with that Popover. For a
custom layout scope with no Escape handler, use
`cui_begin_focus_scope_v1` with `.pass_escape = true` and pair the successful
begin with `cui_end_focus_scope`. See `docs/CORE.md` and `docs/POPOVER_ANCHORS.md`.

Use `cui_bridge_tree_item_content_create_v1` to attach a passive Row to a
retained C Tree Item. Use the Item title for the accessible name, filter
and typeahead. Events still report the Item. See
`docs/TREE.md#compose-a-retained-c-tree-row`.
Set Tree width to `-1` in Styled C to fit a definite Column. The retained C
visual-size setter also supports a definite Row share. Default labels clip
on one line and use box typography.
Use explicit row heights for larger type or custom multiline content. See
`docs/TREE.md#fit-the-file-tree-to-its-pane`.
Use `cui_bridge_tree_item_move_v1` between steps to move a complete subtree
within the same Tree. Handles, selection and queued events survive the move.
Use Reveal separately to open a collapsed destination.
See `docs/TREE.md#move-a-retained-c-subtree`.

Use `cui_bridge_tree_items_move_v1` between steps for an atomic batch in
original Tree order, including a transfer to another Tree in the same app.
Item handles stay valid. A transfer removes moved members from source
selection and leaves destination selection unchanged. This call is available
in retained C. See `docs/TREE.md#move-selected-subtrees-together-in-retained-c`.

Tree typeahead matches Unicode label prefixes and follows
the normal Tree selection policy. Touch taps select or expand.
Touch pans move overflowing trees and can yield at the scroll boundary. Use manual selection to move focus while
keeping the selected key. See `docs/TREE.md`.

For retained Tree selection and expansion, probe `CUI_BRIDGE_VALUE_TREE_V1`.
For targeted row Focus/Activate and branch buttons, read
`docs/TREE_EVENTS.md`, Targeted accessibility actions. Linux X11 row Click
uses the optional SDL shared provider and the same typed queue.
For icons and passive custom rows in immediate C, use `cui_tree_present` or
`cui_tree_present_events`. Tree owns input and uses the model label for semantics
and typeahead. The callback runs for submitted rows after reduction. The C
file explorer is in `docs/TREE.md`, Compose a file tree row. Retained C and
the language builders use the built-in label.
For a branch with no known children, `cui_tree_rebuild_branches` borrows a
parallel branch-state array. `UNLOADED` exposes a toggle and `LOADING` adds
busy feedback while expanded. Start work after reduction and rebuild on the UI
thread. See `docs/TREE.md#load-children-on-demand`. Retained C uses
`cui_bridge_tree_item_set_branch_state_v1` and
`cui_bridge_tree_item_append_child_v1` between steps. See
`docs/TREE.md#load-a-retained-c-folder`. Language builders still require
authored children for branch controls. `cui_tree_set_filter` copies a bounded
UTF-8 query over loaded labels. The projection keeps source indices and stored
expansion. Retained C calls `cui_bridge_tree_set_filter_v1` between steps,
including after polling an Input Change. The language builders omit it.
See `docs/TREE.md#filter-file-names` and
`docs/TREE.md#filter-a-retained-tree-from-an-input`.
Call `cui_tree_reveal_item` in immediate C before submitting the Tree with
the same options. It aligns a loaded row by key and can open collapsed
ancestors. It leaves selection unchanged and emits no events. Focus still
follows the usual virtualization rules. Retained C queues the next reveal
with `cui_bridge_tree_reveal_item_v1` between steps and applies it against
the current snapshot and filter. The language builders omit keyed reveal.
Author mixed row heights with `cui_tree_rebuild_rows` and a parallel array.
Zero uses the Tree fallback. Keep the array immutable and alive until the
next successful rebuild. Custom Base layouts use `cui_tree_row_metrics` with
the same fallback as the viewport. Retained C uses
`cui_bridge_tree_item_set_row_height_v1` between steps. The language builders
omit per-Item height authoring. See `docs/TREE.md#give-individual-rows-more-room`.
See `docs/TREE.md#reveal-a-row-by-key` and `docs/TREE.md#reveal-a-retained-c-item`.
Styled and retained Tree accept ScrollTo on mounted rows and branch buttons.
The optional Linux AT-SPI provider routes the action without selecting the
target. See `docs/TREE.md#reveal-a-mounted-item-with-assistive-technology`.
In immediate C, initialize caller-owned storage with
`cui_tree_selection_init`, then use `cui_tree_present_multi` or
`cui_tree_reduce_multi` plus `cui_tree_submit_multi`. Invocation toggles a key,
navigation moves focus, and membership survives filter, collapse and rebuild.
Receive typed membership deltas with `on_membership_change`. See
`docs/TREE.md#select-multiple-rows`. Retained C configures or reads a selected
set with `cui_bridge_tree_set_selection_v1` and
`cui_bridge_tree_get_selection_v1`. Poll exact changes with
`CUI_BRIDGE_COLLECTION_TREE_MEMBERSHIP_V2`. The file picker in
`docs/TREE.md#select-files-in-a-retained-c-tree` shows the native launch.
Language builders still use single selection.
Use `cui_tree_present_interactions` or `cui_tree_reduce_interactions` for
optional synchronous row context requests and a copied frame result. Open an
owner-managed menu after Tree submission. Read `docs/TREE_EVENTS.md`, Request
row context actions. Retained C uses `cui_bridge_tree_set_context_requests_v1`
and negotiates `CUI_BRIDGE_COLLECTION_TREE_CONTEXT_V2` on the shared wide poll.
See `docs/BRIDGE_VALUE_NOTIFICATIONS.md#retained-tree-context-requests` for the
C file-actions example. The language builders omit this request.
In immediate C, use `cui_tree_present_with_drop` for a
styled mouse/pen drop preview and typed request, or `cui_tree_reduce_with_drop`
plus `cui_tree_submit_drop_targets` for custom paint. Retain one zero-initialized
workspace per Tree. Touch panning stays enabled unless you opt into row
drag priority. Copy the proposed stable keys and validate and apply them after
rendering. See `docs/TREE_EVENTS.md#request-a-drop-on-a-tree-row`.
For multiple selection, use `cui_tree_present_multi_with_drop` or
`cui_tree_reduce_multi_with_drop`. The captured row moves independently
of membership. For retained C, use `cui_bridge_tree_set_drop_requests_v1`,
negotiate `CUI_BRIDGE_COLLECTION_TREE_DROP_V2` on the wide poll and
validate the proposed source, historical anchor and placement before an
explicit move between steps. See
`docs/BRIDGE_VALUE_NOTIFICATIONS.md#retained-tree-drop-requests`.
To drag across retained Trees, enable drop mode on both, assign a shared
nonzero group with `cui_bridge_tree_set_drop_group_v1`, and poll
`CUI_BRIDGE_COLLECTION_TREE_TRANSFER_V2`. Its copied destination and anchor
can be revalidated for `cui_bridge_tree_items_move_v1` between steps. Touch
requires opt-in on both. See `docs/TREE.md#drag-between-retained-c-trees`.
The foreign builders omit both drag request APIs.
The shared C poll delivers the Tree's final selected Item before expansion
changes in branch order. Historical handles and optional input evidence are
copied. Python and JS/TS expose `tree-change` through the shared interaction
poll. Go probes `InteractionTreeChangeV1` and reads `TreeChange`. Rust probes
`InteractionNotificationCategoryV1::TreeChange` and matches `TreeChangeV1`.
Older providers deliver legacy Change. Immediate `cui_tree_events` reports each
transition and row activation. See `docs/TREE_EVENTS.md` and
`docs/BRIDGE_VALUE_NOTIFICATIONS.md#tree-selection-and-expansion`.

Retained C can enable Tree Item Clicks with
`cui_bridge_tree_set_row_activation_v1`. Request
`CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1` on the same poll for the copied owner
Tree and input evidence. Python and JS/TS use `Tree.row_activation()`
after probing `app.supports_tree_row_activation()`, and read `tree-activation`
from their shared typed poll. Go uses `RowActivation(true)` and
`TreeActivation` after checking `SupportsTreeRowActivation()`. Rust uses
`Builder::row_activation(true)` and matches
`InteractionNotificationV1::TreeActivation` after checking
`supports_tree_row_activation()`. Capture defaults to off. Typed polls and
ordinary Item Click handlers drain the same queue. See
`docs/BRIDGE_VALUE_NOTIFICATIONS.md#tree-row-activation`.

In Python and JS/TS, register `on_tree_change` and `on_tree_activate` on the
Tree. Probe `supports_tree_change_notifications()` and
`supports_tree_row_activation()`. The activation handler enables capture.
Pause future capture with `row_activation(False)` in Python or
`row_activation(false)` in JS/TS. Pass `None` or `null` to restore ordinary
Change or Item Click delivery. See the Tree callback examples in
`docs/BRIDGE_VALUE_NOTIFICATIONS.md#tree-row-activation`.
Go uses `OnTreeChange` and `OnTreeActivate` with owned snapshots. Rust uses
`on_tree_change` and `on_tree_activate` with snapshots borrowed for the call.
Probe the corresponding Tree change and activation capabilities. Use the
binding's clear methods to restore ordinary delivery while preserving capture.
See `docs/BRIDGE_VALUE_NOTIFICATIONS.md#handle-tree-events-in-go-and-rust`.

Immediate and retained C Tree drops support edge scrolling while holding the
pointer at the clipped viewport edge. Honor the frame redraw schedule. Place
custom Base rows inside the clipped Tree box. The language builders omit
drop configuration and decoding. See `docs/TREE_EVENTS.md#request-a-drop-on-a-tree-row`.

Check `interaction_notification_categories_v1` before reading the shared typed
stream. Python uses `poll_interaction_notifications_v1`. JS/TS and Rust use
`poll_interaction_notification_v1`. Go uses `InteractionNotificationCategoriesV1`
and `PollInteractionNotificationV1`. The poll includes supported ButtonGroup
selections and invokes no callbacks. See the runnable examples in
`docs/BRIDGE_VALUE_NOTIFICATIONS.md`.

Python, JavaScript and TypeScript Checkbox, Switch and Toggle use
`on_boolean_change` for frozen applied values during post-step dispatch.
Probe `app.supports_boolean_change_callbacks()` and pass `None` or `null` to
restore ordinary Change. Retained C and all five languages have the initial
V1 manual boolean poll. Settings reset notifications can have no captured
frame. Immediate C retains the controlled request APIs.
Go uses `OnBooleanChange` and `SetBooleanChangeHandler(nil)`, with
`app.SupportsBooleanChangeCallbacks()` for dynamic providers. Rust uses
`on_boolean_change` with a borrowed typed snapshot. Clone it to retain it.
Use `supports_boolean_change_callbacks` to probe the provider and
`clear_boolean_change_handler` to restore ordinary Change. Apply UI changes
after dispatch. See `docs/BRIDGE_NOTIFICATIONS.md` and `docs/BRIDGE_NOTIFICATIONS_GO_RUST.md` for
the workspace preferences examples.

Slider, NumberInput, Rating and Pagination in Python and JS/TS use
`on_scalar_change` for a frozen `ScalarChangeNotificationV1` after step.
Use `supports_scalar_change_callbacks()` to probe the provider. Pass `None`
in Python or `null` in JS/TS to resume ordinary Change. Go uses
`SupportsScalarChangeCallbacks`, `OnScalarChange` and
`SetScalarChangeHandler(nil)` to restore ordinary Change. Rust uses
`supports_scalar_change_callbacks`, `on_scalar_change` and
`clear_scalar_change_handler`. Its callbacks borrow the snapshot. Clone to
retain it and update the UI after dispatch. See the order previews in the
`docs/BRIDGE_VALUE_NOTIFICATIONS_*.md` guides. SliderModel uses its request
and receipt API.

Input, Textarea, Editor and InputGroup use `on_text_change` in Python and
JS/TS for frozen `TextChangeNotificationV1` snapshots after step. Probe
`supports_text_change_callbacks()`. Pass `None` in Python or `null` in
JS/TS to restore ordinary Change. Settings Input resets can report the same
text with no frame. Go uses `SupportsTextChangeCallbacks`, `OnTextChange`
and `SetTextChangeHandler(nil)` for the same owned snapshots. In Rust, use
`on_text_change` and `event.text()`, clone the snapshot to keep it, and clear
the handler with `clear_text_change_handler`. Retained C uses manual TEXT polling.
Input and InputGroup also have independent per-Enter Submit. See the
release drafts in `docs/BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md`,
`docs/BRIDGE_VALUE_NOTIFICATIONS_JS.md`, `docs/BRIDGE_VALUE_NOTIFICATIONS_GO.md`
and `docs/BRIDGE_VALUE_NOTIFICATIONS_RUST.md`.

Retained C password Input and InputGroup opt in with
`cui_bridge_input_enable_password_v1` before the first value write or
submission. Poll redacted Change with `CUI_BRIDGE_COLLECTION_PASSWORD_CHANGE_V2`.
Submit omits text. Use `cui_bridge_input_copy_password_v1` for deliberate
owner reads. Foreign language builders and Settings fields remain plain.
See `docs/INPUT.md#mask-a-retained-c-password-field`.

For retained RadioGroup, Tabs, Select, List and Stepper, Python, JavaScript,
TypeScript and Rust use `on_selection_change` for applied Item snapshots after step.
Probe `supports_selection_change_callbacks()`. In Go, use `OnSelectionChange`
and probe `SupportsSelectionChangeCallbacks`. To restore ordinary Change, pass
`None` in Python, `null` in JavaScript/TypeScript or `nil` in Go. In Rust, call
`clear_selection_change_handler`. Preserve the copied selected handle when the
live Item is unavailable. Retained C uses manual SELECTION polling. See the
deployment reviews in
`docs/BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md`, `docs/BRIDGE_VALUE_NOTIFICATIONS_JS.md`
`docs/BRIDGE_VALUE_NOTIFICATIONS_GO.md` and `docs/BRIDGE_VALUE_NOTIFICATIONS_RUST.md`.

Python, JavaScript and TypeScript dispatch applied Calendar/DatePicker dates
with `on_date_change`, default TimeField times with `on_time_value_change`, and
ColorPicker RGBA with `on_color_change`. Probe Python's shared interaction
categories or use `picker_callback_categories_v1` in JS/TS. Pass `None` or
`null` respectively to restore ordinary Change. Configured localized TimeField
uses `on_time_change` in Python and `on_localized_change` in JS/TS.
Go uses `OnDateChange`, `OnTimeValueChange` and `OnColorChange`. Rust uses
the same snake-case names as Python and JS/TS with borrowed typed snapshots.
Go and Rust can probe their shared interaction categories. Clear a default
time handler before configuring its field for localized time in either binding.
See `docs/BRIDGE_VALUE_NOTIFICATIONS.md` for the launch settings forms.

Set box text defaults around a localized C TimeField to share its face and
line height. Use `CUI_DESIGN_INHERIT` to inherit the font size. This also works
on the parent of a configured retained C TimeField. See
`docs/TIME_FIELD_LOCALIZED.md#share-typography-with-a-schedule`.
Put a TimeField beside a growing TextView in a definite retained Row using
`docs/TIME_FIELD_LOCALIZED.md#place-a-timefield-beside-a-growing-document`.
Configured fields account for locale, precision and inherited typography on
the same frame as the document reflows.

Set box text defaults around a Styled Calendar or DatePicker to style the
calendar's labels. In retained C set the same typography on the containing
Row or Column. Cell size still controls the date grid. See
`docs/CALENDAR_PRESENTATION.md#share-typography-with-a-calendar-or-picker-popup`.
Styled DateTimePicker also measures and paints the Time caption, segments
and preset rows with this scope. See
`docs/DATE_TIME_PICKER.md#share-typography-across-the-calendar-and-time-controls`.
Place a calendar control beside a growing retained TextView using
`docs/CALENDAR_PRESENTATION.md#reserve-room-beside-a-reading-pane`.
A cleanable DatePicker or DateTimePicker reserves the Clear button's width
in ordinary Rows and fitting Columns, including while its value is empty.
In a definite Column beside a filling viewport, it reserves height for the
trigger and visible Clear. Numeric date entry adds its field and wrapped
validation message. See
`docs/CALENDAR_PRESENTATION.md#place-date-controls-beside-a-filling-viewport`.
Give Styled DatePicker and DateTimePicker a meaningful accessible name. It
labels the mounted dialog as well as the trigger's purpose. The trigger
publishes the Dialog popup marker automatically. See
`docs/ACCESSIBILITY.md#dialog-triggers`.

For immediate C DatePicker popup open/close reasons and callback order, use
`cui_date_picker_present_events` or `cui_base_date_picker_present_events` with
`docs/PICKER_EVENTS.md#datepicker-popup-events`. Use the corresponding
`_present_events` facade for presets, clear and civil date/time. The shared
popup handler delivers after the typed value handler. Escape returns the
month or year chooser to days before a later press can close the popup.
Consumed, repeated or IME-owned Escape leaves the current chooser in place. Retained C enables
popup capture with `cui_bridge_date_picker_set_popup_events_v1` and polls with
`CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1`. Use
`cui_bridge_date_picker_set_range_v1` and `cui_bridge_date_picker_get_range_v1`
for inclusive retained C ranges. Poll with `CUI_BRIDGE_VALUE_DATE_RANGE_V1`
for copied endpoints. See the runnable appointment example and range contract
in `docs/BRIDGE_VALUE_NOTIFICATIONS.md#pick-a-date-range-in-retained-c`.
Use `cui_bridge_date_picker_set_actions_v1` for copied date or range presets,
optional Clear and scoped Delete. A clear reports zero dates and empty text.
See `docs/DATE_PICKER_ACTIONS.md#add-presets-and-clear-to-a-retained-datepicker-in-c`
for a runnable C example. The language builders omit retained action configuration.
Use `cui_date_picker_present_scrollable_v1` or
`cui_date_picker_actions_present_scrollable_v1` for short date-only popups.
Retained C uses the responsive popup and supports
`cui_bridge_set_scrollbar_style_v1`. See
`docs/PICKERS.md#keep-date-pickers-usable-in-short-windows`.
Use `cui_bridge_date_picker_set_entry_v1` for an optional localized single-date
or complete range editor in retained C. Enter commits on the usual DATE or
DATE_RANGE path. Guide and example in
`docs/DATE_LOCALE_YEAR.md#pair-a-retained-datepicker-with-a-text-field`.
Use `cui_bridge_set_date_availability_v1` on retained C Calendar, DatePicker
and DateTime for copied inclusive bounds and blackout spans. It validates
selected range endpoints, typed input, owner writes and presets. Query an
eligible date with `cui_bridge_date_is_available_v1`. See
`docs/DATE_LOCALE_YEAR.md#restrict-dates-in-retained-c` for the example and
selection replacement rules. Language builders omit the setter and query.
Use `CUI_BRIDGE_DATE_TIME_PICKER` for one retained civil date and time.
Configure precision and presets with `cui_bridge_date_time_picker_configure_v1`.
Poll for `CUI_BRIDGE_VALUE_DATE_TIME_V1`. See
`docs/DATE_TIME_PICKER.md#schedule-an-appointment-in-retained-c` for the runnable
example. Short popups scroll and use `cui_bridge_set_scrollbar_style_v1`.
DateTime authoring and typed decoding are C-only.
Language builders report single-date value changes.

For retained C Calendar, DatePicker, default TimeField and ColorPicker changes,
negotiate `CUI_BRIDGE_VALUE_DATE_V1`, `CUI_BRIDGE_VALUE_TIME_V1` and
`CUI_BRIDGE_VALUE_COLOR_RGBA_V1` on the ordinary FIFO. All five language
builders can probe and read the date, time and RGBA variants in their shared
interaction poll. Configured localized TimeField keeps its separate typed
queue. See
`docs/BRIDGE_VALUE_NOTIFICATIONS.md#typed-picker-changes`.

For validated color text, read `docs/COLOR_ENTRY.md` and
`include/cui/cui_color_entry.h`. ColorEntry is an additive inline byte-RGBA field
with an address-stable owned draft/editor and explicit preview/commit state.
Its coalesced commit observer runs after submission; update a separate owner
model and synchronize on the next submission. It does not add popup focus/actions, tabs, native screen sampling or handwritten
foreign builders. For a separate precision-preserving float-HSLA owner/entry, read
`docs/COLOR_HSLA_ENTRY.md`, `include/cui/cui_color_hsla.h` and
`include/cui/cui_color_hsla_entry.h`. Derived hex display never updates float state;
explicit hex commit reparses/truncates and can quantize an unchanged display.
SELECT reports a close request and owns no popup.

For a palette popup in immediate C, use `cui_color_picker_popup` with a
stable `cui_color_picker_popup_state` and a live viewport. Initialize and
destroy its `.entry` with the HSLA entry functions. Set `.hsla_tab = true` for
live normalized channel sliders. Use a copied result or synchronous callback
per interaction. Channel changes leave the popup open. Retained C enables the
popup with `cui_bridge_color_picker_set_popup_v1` and a copied RGBA palette.
In the palette, Tab, arrows and Home/End move focus. Enter or Space confirms.
Poll RGBA Change for live updates and opt in to COLOR_PICKER_POPUP for lifecycle
and Commit. Language builders cover the inline picker.
See `docs/COLOR_PICKER_POPUP.md#add-a-palette-popup-in-retained-c`.

Questionnaire typed observation is an optional persistent C attachment, separate from pure snapshot copy-out. Consult `docs/QUESTIONNAIRE_OBSERVER.md` for matching-header/library rebuild, caller-owned observer/handler/frame arenas, BUSY detach pinning, frozen Completed/Submit payloads and capacity/depth failures. Typed handlers are observational; input metadata is UNKNOWN. Language builders do not expose this observer facade.

For retained C Questionnaire, negotiate `CUI_BRIDGE_COLLECTION_QUESTIONNAIRE_V2`
and drain `cui_bridge_poll_collection_notification_v2`. CHANGE copies question
handles and choice bits, COMMIT signals completion and SUBMIT signals a
successful submission. The same record retains legacy JSON and is consumed
once. Language builders use the legacy event. See
`docs/QUESTIONNAIRE.md#read-typed-events-in-retained-c`.

For localized/custom Questionnaire progress, read `docs/QUESTIONNAIRE_PROGRESS.md`
and `include/cui/cui_questionnaire_progress.h`. Masks preserve explicit empty/zero
values; strings survive frame consumption and child callbacks are borrowed/pure.
Numeric progress stays model-derived. This is C-only bounded presentation, not a
family typography cascade or language-builder facade.

For independent Questionnaire Title/Description/ChoiceDescription and decorative
Error content, read `docs/QUESTIONNAIRE_PRESENTATION.md` and the matching
`include/cui/cui_questionnaire_presentation.h`. Zero preserves extracted legacy
text/Error paint; token typography is explicit, shared scale tiers are CUI
extensions. Schema text needs Item gating; Error retains one localized Alert.
No root style cascade, binding facade or custom action content is implied.

For bounded Questionnaire geometry, read `docs/QUESTIONNAIRE_GEOMETRY.md` and
`include/cui/cui_questionnaire_geometry.h`. Pass numeric/box/text options explicitly
to each part; root never publishes these opt-ins. Shared size beats custom scalar,
then masks override. NULL/zero keeps the legacy tree. Extended child snapshots are
pure borrowed submission values; new callbacks win over old. Minimum blank area
belongs to the same interactive card. Input asymmetric padding/editor styles,
Button/trailing actions and language-builder geometry remain separate gaps.

DropdownButton's primary label and its built-in leading and trailing text use
box typography. Named sizes keep their own font size. In an ordinary retained
Row, the styled label width is reserved before growing siblings wrap. See
`docs/CHOICE.md` section `Share typography across the split action`.
For built-in nested menu labels and shortcuts, set text defaults on the
trigger's containing box. Automatic rows fit the line and named menu sizes
keep their font size. Pagination jump menus measure page labels in the same
scope. See `docs/CHOICE.md#share-typography-across-a-nested-menu`.

For bounded DropdownButton paint, read `docs/DROPDOWN_BUTTON_STYLES.md` and
`include/cui/cui_dropdown_button_styles.h`. NULL/zero retains the legacy path;
explicit BUTTON policy enables source state ordering with CUI palette tokens.
Independent action/trigger callbacks are borrowed and pure; instance values replay
after selected/disabled. Container has no foreground cascade. Custom XS shadows
require both explicit intent and the host-enable gate. For independent accessible names and signed tab ordering, read
`docs/DROPDOWN_BUTTON_METADATA.md` and its authoritative sibling header. Names
are UTF-8, explicitly empty when masked, and borrowed immutable through submission.
Metadata is visible before existing synchronous callbacks. The gallery has opt-in
name/order/skip-tab/checked-value selectors and a compilable C snippet. Checked/value follows
the existing Button convention; optional toggled presence/pressed-button adapter
mapping and language-builder facades remain gaps. Use matching rebuilt source,
standalone distribution headers or packaged SDKs; do not mix revisions.

Growing Input and InputGroup fit long values into the known viewport on the
resize frame. For retained C InputGroup, set
`cui_bridge_set_visual_size(app, group, -1, 0)` to fill a definite Column or
share a definite Row. Inline action widths contract with the field. Omission
at a width of two logical units or less keeps the draft for later.
See `docs/FORMS.md#fit-a-retained-inputgroup-to-a-pane` and `docs/INPUT.md`.

For bounded Tabs, retain scroll state and set `bar_extent`. The gallery and
SDL3 support Shift-wheel for horizontal scrolling. See
`docs/TABS_SCROLL_CHAINING.md` for input ownership and host limitations.
A visible scrollbar follows the current viewport from the first overflowing
frame, including during resize. Input targets the preceding frame's hit map.
Set `reveal_selected` to scroll newly selected tabs into view, including
keyboard and touch selection from the optional overflow menu.
On Linux with the optional accessibility provider, AT-SPI ScrollTo reveals a
mounted tab in a bounded strip while preserving selection and focus. See
`docs/CHOICE.md`.
Use the SDL window interface for TitleBar. Decorated Cocoa windows report
native traffic lights, and borderless windows use client controls. Read
`docs/CHROME.md` for available actions.
StatusBar and TitleBar labels accept box typography in immediate and retained
C. Scoped status labels reflow within the current bar, and scoped title labels
fit the clipped title lane. See `docs/CHROME.md#share-typography-with-window-and-status-chrome`.
A retained StatusBar reserves its current wrapped height before a definite
Column allocates space to a growing viewport. It can sit inside a
content-sized footer Column with a definite width, caption and padding. See
`docs/CHROME.md#use-a-statusbar-below-a-growing-viewport`.
A retained TitleBar reserves its 34-pixel height in the same Column. Give a
header Column containing the title and a wrapping subtitle a definite width.
See `docs/CHROME.md#place-a-titlebar-above-a-filling-document`.
A retained Empty can fill a Column or share a definite Row at width `-1`.
Its copied title and description determine its height with the current
typography. See `docs/EMPTY.md#fit-a-retained-empty-state-beside-workspace-content`.
A retained Alert also reserves its current wrapped height before or after a
filling viewport in a definite Column. Set the title with `cui_bridge_set_text`
and the message with `cui_bridge_set_detail_text`. A padded content-sized
Column can hold the Alert and contribute its height on the current frame.
See `docs/ALERT_BUBBLE_GUIDE.md#keep-a-document-filling-the-space-beside-an-alert`.
DataTable wheel steps match Scrollable at 48 logical pixels. Custom hosts
that send pixel deltas must set `scroll_precise`. See `docs/TABLE.md`.
Use `cui_scrollable_end_ex` to accept wheel events deferred by children.
One target considers each event once, including when it reaches an edge.
See `docs/SCROLL.md` for the route and handoff rules.
Linux AT-SPI can adjust an enabled Scrollable bar in logical pixels and reveal
a mounted child even when the bar is hidden. Custom C hosts can queue
`cui_queue_accessibility_scroll_into_view_v1` between frames. Allow the host
to render the resulting invalidation. See
`docs/SCROLL.md#reveal-a-child-with-assistive-technology`.

For a responsive retained C DataTable, pass width `-1` with
`cui_bridge_set_visual_size` to fit a definite Column or share a definite Row.
Height `-1` fills a definite Row or shares a definite Column's remaining
height, including headings and the summary. A positive height sizes the body
alone. Width `0` keeps the 480-pixel default beside a growing TextView when
there is room. Both panes fit the edit frame if their filling Row sits above
an auto-growing Textarea. A collapsed grid keeps selection and offsets and
stops active drags.
Authored column widths and pins stay applied. A keyed refresh restores the
visible row using the last viewport. See
`docs/TABLE.md#fit-a-retained-datatable-to-a-responsive-pane`.

A DataTable inherits scoped size, face, tracking and line height for built-in
text and uses its own selection and status colors. Retained C grows rows,
headings and automatic summary height while preserving the visible row.
Set `cui_bridge_set_design_size` on a retained DataTable for minimum row
and heading height and default text size. It preserves keyed selection and
the logical scroll anchor. Immediate C uses caller-selected dimensions.
See `docs/TABLE.md#set-the-retained-datatable-row-size`.

DescriptionList fills a definite parent width by default. A default horizontal
label takes half its allocated cell width, up to 120 logical pixels, including
beside a fixed sibling. Built-in text inherits the pane's typography.
In retained C, call `cui_bridge_set_visual_size(app, details, -1, 0)` to
fill a Column or share a definite Row with intrinsic height.
See `docs/DESCRIPTION_LIST.md#fit-project-details-to-a-pane`.
In a definite Column, put retained details before or after a filling
viewport. Wrapped rows reserve their height on the current frame, including
inside a definite Row beside an action. See
`docs/DESCRIPTION_LIST.md#reserve-details-height-beside-a-filling-viewport`.

Stepper captions and status labels share box typography in immediate and
retained C. Inherit uses the scope's font size. A named size chooses the
caption size, and line height and face style still come from the scope.
See `docs/STEPPER_NAVIGATION.md#share-typography-with-step-captions`.

After binding an immediate C DataTable, copy physical column insets with
`cui_table_set_column_padding`. A zero record is flush and NULL restores the
default. Overrides follow keys through moves and rebinds. See
`docs/TABLE.md#set-padding-on-one-datatable-column`. Retained C copies the same
insets by source index with `cui_bridge_data_table_set_column_padding_v1`.
Same-count keyed refreshes preserve them. See the runnable inbox in
`docs/BRIDGE_COMPONENTS.md#set-padding-on-a-retained-datatable-column`.
Language wrappers remain open.
Use `cui_bridge_data_table_cell_select_create_v1` for a retained C Select
at a keyed body cell. Add ordinary Item options and read the copied
SELECTION Change on the existing queue. The popup closes when its trigger
is hidden. See the `--select` inbox in
`docs/BRIDGE_COMPONENTS.md#choose-a-value-in-a-keyed-datatable-cell`.
DataTable accessibility Focus reveals a mounted cell or header. On Linux,
AT-SPI ScrollTo reveals mounted cells or headers within scrolling viewports
without focusing them, including with hidden scrollbars. Activate the stable
target ID for cell and row actions or eligible column sort and selection.
The Linux AccessKit adapter exposes sorted heading descriptions and sends
polite AT-SPI announcements for published sort changes.
Use `docs/TABLE_EVENTS.md` for ordered C callbacks and retained event limits.
Immediate C DataTable V2 can observe a final visible-range Change and dense
load-more Request. Both payloads copy by value. Queue I/O elsewhere and choose
one path per side effect. Retained apps still poll their copied page requests.
Retained C enables `cui_bridge_data_table_set_interactions_v1` and requests
its typed payload in the shared queue. Follow the C inbox in
`docs/BRIDGE_COMPONENTS.md`. Python, JS/TS and Rust use
`on_data_table_interaction`. Go uses `OnDataTableInteraction`. All five
bindings support manual capture and the shared typed poll. Read each binding's
`BRIDGE_VALUE_NOTIFICATIONS` guide for its runnable DataTable inbox.
For retained column resize and reorder, configure layouts in source order.
Python, JS/TS and Rust use `configure_table_columns`, `table_column_layout`
and optional `on_data_table_column_event`. Go uses `ConfigureTableColumns`,
`TableColumnLayout` and `OnDataTableColumnEvent`. Source keys survive moves
and same-column-count keyed refreshes. See the column guide in
`docs/BRIDGE_COMPONENTS.md` for the C API and runnable binding examples.
For retained C multi-selection, configure a bound DataTable's selection
capacity and read or replace its set by source keys. Observe copied before
and after sets with the collection poll. Python, JS/TS and Rust use
`configure_table_multi_selection`, `table_selection_set`,
`replace_table_selection_set` and `on_data_table_selection_set`. Go uses
`ConfigureTableMultiSelection`, `DataTableSelectionSet`,
`ReplaceDataTableSelectionSet` and `OnDataTableSelectionSet`. The binding
notification guides include runnable multi-selection inboxes.
Reuse the bound model between frames so only virtual cells are composed in
long inboxes. See the measured SDL workload in `docs/PERFORMANCE.md`.
For live DataTable updates in C, capture with `cui_table_capture_row_anchor`
before changing the borrowed rows. After a successful bind, assign the result
of `cui_table_restore_row_anchor` to `state.scroll_y`. Pass the corresponding
table options, including the effective scrollbar style. Selection stays keyed.
See the **Live updates** gallery example and `docs/TABLE.md`. The retained C
bridge offers `cui_bridge_data_table_set_keyed` for copied matrices up to 32 rows.
For larger C matrices, query `cui_bridge_data_table_max_row_capacity_v1` and
use `cui_bridge_data_table_set_keyed_capacity_v1` with an explicit row capacity.
In retained C, configure load-more and use `cui_bridge_data_table_claim_page_v1`
after stepping. Return to the UI thread with the ID and pass only new rows to
`cui_bridge_data_table_append_page_v1` or cancel the claim. The app owns I/O and
the service cursor. See `docs/BRIDGE_COMPONENTS.md#load-another-datatable-page`.
The current provider supports up to 10,000 rows within an app-wide 32 MiB
retained budget. Python exposes the same opt-in through
`table_data(headers, rows, row_keys=keys, row_capacity=capacity)`; query
`app.data_table_max_row_capacity()` first. See `docs/BRIDGE_COMPONENTS.md`
and `docs/BINDING_BUILDERS.md`. For ordinary Python tables, use `table_data(headers, rows,
row_keys=keys)` after checking `app.supports_keyed_data_table()`. The runnable
inbox in `bindings/bridge/examples/data_table_live.py` defaults to headless.
JavaScript and TypeScript use `table_data(headers, rows, rowKeys)` with the same
keyed capability query. For larger snapshots, query
`app.data_table_max_row_capacity()` and pass `{rowCapacity}` as the fourth
argument. See `docs/BINDING_BUILDERS.md`. Go uses `TableDataKeyed` and
`SetTableKeyed`, with `SupportsKeyedDataTable` for provider checks.
For larger snapshots query `app.DataTableMaxRowCapacity()` and use
`TableDataKeyedCapacity` and `SetTableKeyedCapacity`. A zero limit means the
provider lacks the opt-in API. See `docs/GO_BUILDERS.md` and
`bindings/go/examples/data_table_live/main.go`. In Rust, use
`Builder::data_table_keyed` or `App::data_table_keyed` after checking
`app.supports_keyed_data_table()`. For larger snapshots, query
`app.data_table_max_row_capacity()` and use `data_table_keyed_capacity` on
the app or builder. The query returns `None` when the provider lacks it.
See `docs/RUST_BUILDERS.md` and
`bindings/rust/examples/data_table_live.rs`.
For a known logical count with a bounded borrowed window, immediate C can use
`cui_table_bind_window_v1`. Fetch missing positions using the reported viewport.
Prioritize `cui_table_window_focus_index_v1` after a keyboard seek.
Delivery restores focus without selecting or activating a row. See
`docs/TABLE.md#show-a-bounded-window-of-remote-rows` and the DataTable
gallery's **Indexed inbox** for copyable C.
Retained C uses `cui_bridge_data_table_set_window_source_v1`, then claims missing
rows after a successful step and completes a copied range on the UI thread.
See `docs/BRIDGE_COMPONENTS.md#load-a-retained-datatable-row-window` for the
offline inbox and cancellation rules. Language builders use dense data.
For paging, use `result.load_more` with an app-owned in-flight flag and keep
the current rows interactive. See **Paged inbox** and the paging guide in
`docs/TABLE.md`. Retained C owners configure the threshold with
`cui_bridge_data_table_configure_load_more_v1` and poll a copied record via
`cui_bridge_data_table_poll_load_more_v1`. See the paging inbox in
`docs/BRIDGE_COMPONENTS.md`. Python and JS/TS use `configure_load_more` and
`poll_load_more` after checking `app.supports_data_table_paging()`. JS/TS
demand has a `bigint` frame sequence. See offline inboxes and loop options in
`docs/BINDING_BUILDERS.md`. Go uses `LoadMore`, `ConfigureLoadMore` and
`PollLoadMore` after checking `SupportsDataTablePaging`. See the inbox and
owner-thread `RunWith` hook in `docs/GO_BUILDERS.md`. Rust uses
`data_table_load_more` and `poll_data_table_load_more` with the same capability
query. See the headless and native inbox in `docs/RUST_BUILDERS.md`.
For variable-height VirtualList updates in C, capture an anchor before
rebuilding keys or changing heights and restore it before the next draw.
Retain the within-row offset for surviving keys. Clear it if a removed item's
replacement should begin at the viewport edge. The retained C, Python, JS/TS,
Go and Rust APIs copy a complete projection of up to 64 Items. Probe live-row
support for anchoring and axis support for horizontal layout. Explicit scroll
wins. Earlier providers may support only vertical or uniform rows. See the
runnable inbox and clip timeline in `docs/VIRTUAL_LIST.md`.
For Resizable composition, read `docs/RESIZABLE.md`. Keep caller state/slots alive
through frame completion and ensure the container fits the panels' combined
min/max range. A pane at its constraint cannot move farther in that direction.
Group padding reduces the available extent; reserve each pane's inner room in
its minimum size when supplying panel padding. The divider stays on the seam.
Leave `extent` at zero for a horizontal split in a definite Column. Growing
content receives the current pane width during submission. In a vertical
split, leave `cross_size` at zero to use that width. In retained C,
`cui_bridge_set_visual_size(app, split, -1, -1)` fills the allocated width and
height between fixed siblings in a Column or inside a height-filling Row.
A zero allocation on either axis ends a drag and keeps the pane sizes.
Use height `-1` on a TextView inside a Resizable Item to fill the space
below its wrapped title and fixed siblings.

In immediate C use `cui_text_view_with_link_events` for link activation. Copy
the borrowed URI with `cui_component_event_copy_utf8` before returning. The
observer runs after any legacy hook and its consumption. Selection and Fit
reveal keep their own APIs. See `docs/TEXT_VIEW.md`. The bridge and language
builders omit this observer. Use box text defaults for a TextView reading pane.
Mixed text and image links use one focus stop per visible line and include
the image alt text in the accessible name.
List markers follow the first text row if an inline image enlarges that row.
For shared pointer selection, call `cui_text_view_selection_update` before
submitting any member. The drag's starting glyph follows reflow in its source
view. Between stacked prose panes, both endpoints use logical byte edges if
either endpoint has directional shaping. Table endpoints and side-by-side
panes use the spatial row band. A finger tap changes selection on release.
Touch panning preserves the selection in ordinary and shared TextViews. See
`docs/TEXT_VIEW.md#document-format-and-interaction`.
An overflowing TextView is a Tab stop even with hidden bars. Up, Down and
Page Up/Down preserve selection. Control or Command with Home/End scrolls
selectable views to either end. Scroll keys use the resized viewport's range
and consume events only when they move the document.
Queued wheel and keyboard scrolling routed to the document use arrival order
in ordinary frames. Explicit reveal and selection drag retain their precedence.
See `docs/TEXT_VIEW.md#scroll-a-document-with-the-keyboard`.
TextView honors Unicode line and paragraph separators in rendered text.
Triple-click selects the logical line. Copying across lines preserves the
separator bytes.
For a live source preview, use `cui_text_view_set_format` in C or
`cui_bridge_set_text_view_format` in retained C. Mappable Markdown/plain
selections follow the source range. HTML and projected selections clear.
Format changes reparse unchanged bytes and leave the old document on failure.
See `docs/TEXT_VIEW.md` section `Switch format while the view is open`.
Styled and retained C support letter spacing with a tracking-capable native
provider. The styled view uses shaped geometry for pointer hits and selection
highlights within a painted span. A drag between prose blocks in one TextView
uses logical UTF-8 edges when either endpoint has right-to-left,
mixed-direction, or paragraph-context geometry. This includes line gutters,
inline styles, wrapping, and reordered number groups. Drags across table
cells use the visual row band. Native
`CUI_TEXT_CAP_COLOR_SPANS` hosts preserve direction across wraps and compatible
formatting spans. A span can split into several visual fragments with its
original font. Split links have separate hit regions for each visible piece.
Incompatible clusters and paragraphs that exceed the work budget fall back
to per-span layout. U+2028 keeps paragraph direction. Hard paragraph breaks
reset it. Shaping across style boundaries remains open.
`CUI_TEXT_VIEW_GLYPH_RTL` identifies cells whose first byte is on the right.
Native hosts that advertise `CUI_TEXT_CAP_COLOR_SPANS` preserve shaping in
TextView through syntax foreground changes and streaming fades. Each cell uses
its first rendered byte. Canvas still splits paint. Immediate C exposes the
highlighter and streaming controls. Retained builders expose document text
and format.
The Pages gallery defaults to Canvas fonts. The opt-in shaped WASM profile
supports tracked text, weights available from the supplied variable fonts and
optional italic faces. In TextView, **Bilingual Markdown** demonstrates
Arabic word selection and letter spacing with distinct body and code faces.
Use **Try shaped text** in Theme or TextView. To build the same selector
locally, use `--optional-shaped-text` alongside the WASI SDK and font options.
The shaped profile accepts the same pinned WASI regex archive as the
standard gallery. It reuses bounded text tiles across resize when the scale,
text paint and clip over the glyphs stay the same. See
`docs/TYPOGRAPHY_ROADMAP.md#shared-shaper-in-wasm` for the local build and
`docs/PERFORMANCE.md#shaped-text-in-the-wasm-gallery` for frame timings.
See `docs/TEXT_VIEW.md`.
A definite containing column gives same-frame wrapping during resize. For
immediate C, a definite zero inner width omits a growing view and keeps its
document and local selected range for reopening. For
retained C, pass width -1 and a viewport height to `cui_bridge_set_visual_size`.
Use `cui_bridge_text_view_set_reflow_policy_v1` for a scrollable retained C
TextView. Choose `CUI_BRIDGE_TEXT_VIEW_REFLOW_KEEP_LINE_V1` to preserve
the reading position at a fixed height or `CUI_BRIDGE_TEXT_VIEW_REFLOW_KEEP_OFFSET_V1`
to keep the pixel offset. The default anchors only with a height of `-1`.
An anchored retained view can reopen at another width after a zero-sized
pane and keep its reading line. Replacing the source or collapsing during
a drag falls back to the pixel offset within the new scroll limits.
Both the immediate `cui_text_view_with_scroll_anchor_v1` and the retained
line policy keep the reading line through font and line-height changes.
Use `cui_text_view_with_code_family_v1` or
`cui_bridge_text_view_set_code_family_v1` for inline and block code in a
registered monospace family. Zero uses the provider's default monospace
face. Wrapping and hit testing keep Unicode graphemes together within
formatting spans. Bold or italic changes inside a word move with the word when
it wraps. Arrow selection steps by grapheme. Selection backgrounds
preserve text shaping. Pointer input uses the last displayed layout during reflow.
A standalone drag keeps the same starting glyph across width or font changes.
See `docs/TEXT_VIEW.md#fill-a-retained-reading-pane`.

Use `cui_resizable_observe` in immediate C for copied divider changes and commits.
The handler is borrowed for submission. Save pane sizes on commit with
`cui_resizable_save`. Retained and foreign builders omit this observer.
If a host consumes the matching release, the divider keeps its last applied
size and ends the drag without a commit.
Separator values describe divider position. For custom Base groups with
several handles, use `cui_base_resize_handle_refresh_semantics` after reducing
input for all handles that could change an earlier divider's position or limits.
Immediate C dividers also accept logical-pixel Set Value requests with the
optional Linux AccessKit numeric host. See `docs/RESIZABLE.md`.
Repeated drag and keyboard resizing have focused WASM and private X11 SDL
software coverage, including a padded workspace with focused editing across
host resize. Physical devices and hardware rendering remain open.
The gallery nested editor/console mode uses distinct
caller-owned states/IDs and supplies current outer pane width to the inner group;
copy its compilable C example. See `docs/RESIZABLE_BROWSER_REAUDIT.md`.

In immediate C, call `cui_set_text_defaults` inside a box to share a font size
and solid color with nested Icon and Label components. Spinner uses the scoped
color as its fallback. Explicit component options override the scope. See
`docs/TYPOGRAPHY.md` for a composable example. Retained Row and Column expose
the same defaults through the optional bridge setter and all five language
builders. Probe support when loading an older provider.

Native C hosts with bidi can use `cui_font_set_missing_glyph_policy` to opt into
the primary font's missing-glyph placeholder after registered fallback attempts.
Use the same font for layout and paint. When changing the policy between frames,
call `cui_text_metrics_changed` on each affected context. See `docs/TEXT.md`.
Retained SDL apps with bidi can opt in using `font_placeholders` in Python,
JavaScript, TypeScript and Rust or `SetFontPlaceholders` in Go. Probe support
first. The bridge updates metrics itself. See `docs/BINDING_BUILDERS.md`.

For Spinner, read `docs/SPINNER.md`. Immediate C `cui_spinner_ex` supports
decorative custom painting and finite easing turns, including reduced ease(0).
Retained C and Python, JS/TS, Go and Rust offer an opt-in rotating catalog icon
with copied size, color, easing and motion samples. Probe Spinner V1 for older
providers. Ordinary Spinner builders keep the legacy eight-dot ring. Schedule
only successful samples. Probe shared artwork separately before binding a
same-app Icon resource to a mounted rotating Spinner. The guide names the C,
Python, JS/TS, Go and Rust accessors and their ownership rules. Use immediate C
for custom callbacks. Retained C can apply `cui_bridge_set_design_size`
to Icon or Spinner. Icon uses the same copied sizing options; Spinner
keeps its phase and restores its stored sizing with Inherit. See
`docs/DESIGN_SIZES.md#retained-c-controls`.

Content-sized Kbd and Spinner can share a definite retained Row with a
growing TextView or Command, directly or in a fitting tools Column.
Plain Kbd follows the current text scope. Kbd Fill needs definite parent
width. Spinner reserves its current indicator size. See
`docs/RESPONSIVE_LAYOUT.md`.

A retained GroupBox at width `-1` fills a definite Column or allocated Row
share. A growing TextView sees the new width after theme padding during the
same step. See `docs/CONTENT.md#give-a-groupbox-the-remaining-width`.
Place a GroupBox with measurable children above or below a filling viewport
in a definite Column to reserve its current height. Give the card a definite
width when its children include a growing editing Row. See
`docs/CONTENT.md#reserve-groupbox-height-above-or-below-a-growing-pane`.

For Badge, read `docs/BADGE.md`. The copyable Support inbox recipe puts
counts on icon buttons and nested status markers on photos. Keep counts and
child actions in app state. Each badge uses a stable ID and leaves interaction
to its child. Retained builders author configured Badge V1 around child nodes.
Standalone Badge and Tag labels inherit box typography via
`cui_set_text_defaults_v2` or `cui_bridge_set_text_defaults_v2`. Explicit sizes
choose the font size. Badge markers use their own indicator sizing and both
components retain their own label colors. Standalone variants contribute their
current text and insets when a definite retained Row sizes growing siblings.
See `docs/BADGE.md`, `docs/STATUS_COMPONENTS.md` and `docs/RESPONSIVE_LAYOUT.md`.
For Shimmer, supply elapsed time from a double-precision monotonic clock.
Add the start time to a positive plan deadline to schedule a host wake.
Marker text and standalone Shimmer share the enclosing box's typography.
Their shimmer clips to the current text box and ancestor clips. A definite
retained Row reserves the Marker or Shimmer width before wrapping a growing
document. A definite Column reserves their current height. See
`docs/STATUS_COMPONENTS.md` section `Keep a status caption beside a growing document`.
Built-in Checkbox, Switch, Toggle and standalone Radio labels contribute their
current widths to the same retained Row layout. A standalone Radio includes
its copied Base paint geometry and label metrics. See `docs/CONTROLS.md`.
Ordinary Select, Menu and DropdownButton triggers reserve their intrinsic width
in definite retained Rows. A Combobox contributes its fixed or default query
width. Managed slots keep their own width policy. See `docs/CHOICE.md` and
`docs/RESPONSIVE_LAYOUT.md`.

For hidden native windows, read `docs/BINDING_BUILDERS.md` section `Native window
visibility` and the chosen Go/Rust guide. C SDL3 uses
`cui_sdl3_create_with_options` with `initially_hidden`; Python uses
`initially_hidden=True`, JS/TS `initiallyHidden:true`, Go `Options.InitiallyHidden`,
Rust `sdl_with_window_options`/`WindowOptions`. Defaults stay visible. Hidden is
passed to the constructor; never substitute show-then-hide. Visibility controls
belong on the owning UI thread outside active Core stepping; native after-frame
callbacks are supported. Headless hidden/control requests fail unavailable.
Sokol/SDL_GPU renderer hosts own creation policy. Linux private-Xvfb proof covers
all five runtimes (TS compiled/executed), not other OS/window systems or hardware.

To confirm an SDL_Renderer window close in C, enable
`cui_bridge_set_window_close_guard_v1`, read the copied request after stepping,
and resolve its ID after the Dialog closes. Duplicate attempts coalesce.
Direct SDL adapter calls are available. See
`docs/ROOT.md#confirm-before-closing-a-native-window` for owner-thread rules
and the runnable workspace. Foreign builders omit the guard.

For compound C shadow targeting, read `docs/COMPOUND_SHADOW_PARTS.md` and the
component's authoritative header. Bubble, Message/MessageScroller, Notification
and Attachment have typed part-ID getters. A valid identity is not a presence
check: submit first, then check the current-frame shadow setter before end_frame.
Notification logical keys and stack scopes are not card paint IDs; custom callback
namespaces may have no box. For a responsive toast and keyboard/touch Close
before hover, use C `cui_notifications_responsive` or set
`responsive_notifications` in `cui_root_render_with_options` for a Root-owned
submission. Honor the returned wake deadline. See `docs/ROOT.md#responsive-notifications`
and `docs/STATUS_COMPONENTS.md#notification`. Retained Python, Node, TypeScript,
Go and Rust can opt in per app using an optional bridge setter. Probe support
before configuring a shared provider. For a retained action, probe the optional
`cui_bridge_notification_action_create_v1` capability, then attach one ordinary
Button to the card. Its click leaves the card open. Retained cards are persistent
by default. With a compatible provider, configure the optional five-second
auto-hide before opening. Expiry delivers the existing queued Close. See
`docs/BINDING_BUILDERS.md#notification-cards`.
Scroller row IDs follow retained keys, not stable indices. Language-builder
MAIN/ROOT/subpart shadow targets remain pending.

For rich retained C messages, use `cui_bridge_message_slot_create_v1` to mount
Avatar, Header, Body and Footer Columns and `cui_bridge_message_set_style_v1`
to set alignment, Bubble appearance and body width. Children keep their own
events. Scope a Message's built-in text with box typography. In immediate C,
pass the current pane width so body wrapping moves the footer in the same
frame. In retained C, pass width `-1` to `cui_bridge_set_visual_size` on a
standalone Message or MessageScroller to fill a definite Column or Row share.
See `docs/MESSAGE.md#fit-a-conversation-beside-a-reading-pane`.
Retained C Tree and MessageScroller also accept visual height `-1` under a
definite Row or Column. Set fixed sibling heights for same-step allocation.
A zero allocation preserves Tree selection and the conversation's following
policy. A single filling Tree or MessageScroller above an auto-growing
Textarea also updates as the editor changes height. See
`docs/TREE.md#fit-the-file-tree-to-its-pane` and the conversation guide above.
Mounted retained messages reflow and keep the tail or current reading row in
the same frame. Unmounted rows keep their cached heights or estimates.
MessageScroller accepts Message and legacy Item rows up to 64 combined.
A vertical touch pan cancels a pending tap on a message action. At a conversation
edge, a subsequent wheel or touch delta can scroll the enclosing pane in the
same frame. Use `cui_scrollable_end_ex` for the immediate C parent.
Styled immediate and retained C support ScrollTo for mounted semantic messages
and their controls, including with hidden scrollbars. In retained C, give the
row its own accessible name with `CUI_BRIDGE_MESSAGE_LIST_ITEM_V1`.
See `docs/MESSAGE.md#reveal-a-mounted-message-with-assistive-technology`.
Language builders expose text content. See the runnable conversation in
`docs/MESSAGE.md#compose-a-conversation-in-retained-c`.
Style Jump to latest with `cui_message_scroller_with_jump_style` or
`cui_bridge_message_scroller_configure_jump_v1`. Use the shared Button phase
and Draw V2 fill conventions. Keep visible text and accessible name separate.
See `docs/MESSAGE.md#style-the-built-in-jump-button`.
For history edits, call
`cui_bridge_message_scroller_enable_anchor_edits_v1` before first submission.
Retained C can insert, remove, move and navigate by row handle. For a page
or trim, use `cui_bridge_message_scroller_splice_rows_v1` with a half-open
range of handles. Equal handles insert and a zero handle names the end. In
immediate C, align application order with `cui_message_scroller_move_before`
or `cui_message_scroller_splice` between frames. See
`docs/MESSAGE.md#preserve-the-readers-position-when-editing-history`.
For a retained C following indicator, enable
`cui_bridge_message_scroller_set_scroll_notifications_v1` and drain the shared
wide poll with `CUI_BRIDGE_COLLECTION_MESSAGE_SCROLL_V2`. Offset and following
are independent. See `docs/MESSAGE_EVENTS.md` for the payload and legacy view.

For grapheme-safe one-line Attachment labels, use `cui_attachment_with_metadata`
or `cui_attachment_events_with_metadata` in immediate C. Fitted text inherits
box typography. Child font sizes and named sizes take priority over the scoped
font size. The percentage and Retry link share the description face.
Without inherited weight, fitted metadata uses medium titles and regular
descriptions. The semantic tree keeps the full
labels. Stacked cards place custom actions at the current card bounds starting
on the first paint. Retained C can use `cui_bridge_attachment_configure_v1` and
`cui_bridge_attachment_set_preview_rgba_v1` for fitted labels, axis, status
refinements and copied decoded pixels. Probe the capabilities separately.
The bridge allocates presentation state only for live Attachment nodes.
Check the node creation result before configuring the Attachment.
In a definite retained Row, a growing TextView shares the width with an
Attachment or a fitting Column containing one. Use default or explicit card
widths. The row reserves any Remove overhang before wrapping the document. See
`docs/MEDIA.md#place-a-file-card-beside-a-growing-document`.
Python, JS/TS, Go and Rust provide typed options and independent probes for
presentation and previews. Retained progress uses a fraction. See
`docs/MEDIA.md#fit-file-names-and-descriptions` and
`docs/BRIDGE_COMPONENTS.md#show-an-attachment-preview-in-a-language-builder`
for calls and runnable examples. Retained C can opt into built-in Open, Remove
and Retry with `cui_bridge_attachment_set_actions_v1`. Request
`CUI_BRIDGE_VALUE_ATTACHMENT_ACTION_V1` when polling. The actions request app
work and never change transfer status. Python, JS/TS, Go and Rust support the
independent actions through optional builders and manual component notification
polls. Python, JS/TS and Rust use `on_attachment_action` for callbacks
after step. Rust borrows the snapshot and allows cloning. In JS/TS probe
`app.supports_attachment_action_callbacks()` to check the addon and bridge.
Go uses `OnAttachmentAction` and probes `SupportsAttachmentActions` for
either delivery path. Set the action mask separately. Clear the handler
with Python `None`, JS/TS `null`, Go `SetAttachmentActionHandler(nil)`
or Rust `App::clear_attachment_action_handler`.
Manual polling and dispatch share one queue. For immediate C
slot composition, read `docs/MEDIA.md#compose-a-file-card-with-custom-slots` and
`web/attachment_slots_example.h`. In retained C use
`cui_bridge_attachment_slot_create_v1` for preview fallback, overlay, metadata
or an action row. Children keep their own events and are removed with the slot.
In Python and JS/TS compose `attachment_slot(key, role, preferred_width)` as
a direct child of an Attachment and probe `supports_attachment_slots()` for
older providers. Go uses `AttachmentSlot` and `SupportsAttachmentSlots`.
Rust uses `App::create_attachment_slot` with an `AttachmentSlot` variant and
checks `App::supports_attachment_slots`. See
`docs/BRIDGE_COMPONENTS.md#compose-a-retained-attachment-from-c`,
`docs/BRIDGE_COMPONENTS.md#compose-a-retained-attachment-in-a-language-builder` and
`docs/ATTACHMENT_EVENTS.md#retained-actions-from-language-builders`.
Use `cui_root_sheet_open_composed_v2` in styled C to mount a Root-managed Sheet
with fixed Header and Footer callbacks and an explicit input policy. The V1
entry point still accepts its original descriptor. Keep descriptor storage
live through the Root frame that observes close. The Sheet gallery demonstrates
the trapped-focus inspector. See
`docs/ROOT.md#mount-a-composed-sheet`.
Sheet resize preserves the last applied thickness when it loses pointer
capture. A consumed release ends the drag without using its coordinates.
A fixed effective range cancels resizing and preserves the saved thickness for
when the range opens again.
The opt-in Linux numeric adapter also delivers Set Value to the resize handle
of a Styled, Root-managed or retained C Sheet. The value is a width or height
in logical pixels. The gallery also routes its accessible HTML range to the
same CUI action. Custom Base layouts support the pointer and resize keys.
See `docs/SURFACES.md#resize-a-sheet-with-assistive-technology`.
Linux AT-SPI ScrollTo reveals mounted controls in a Styled Sheet or a composed
Dialog or AlertDialog Body without moving focus, including with hidden bars.
The C action uses the measured scrolling Body and leaves the header and
footer fixed. See `docs/ACCESSIBILITY_ACTIONS.md#scroll-into-view`.
Use `cui_root_sheet_replace_composed_v2` from Root's next application-content
pass to replace a mounted Sheet with a separate closed Sheet. This preserves
the original opener and synchronously completes the old Sheet's close.
See `docs/ROOT.md#replace-a-mounted-sheet`.
Use `cui_root_dialog_open_composed_v1` for Root-managed six-slot Dialogs and
AlertDialogs in styled C. Keep the borrowed descriptor and layout until Root
observes closure and the frame ends. See
`docs/ROOT.md#mount-a-composed-dialog-or-alertdialog`.
In an embedded TextView, Escape first clears a focused document's selection.
After that frame, another Escape reaches the enclosing surface. To group shared
views inside a surface, pass Escape through the application's structural scope.
See `docs/TEXT_VIEW.md#escape-inside-a-surface`.
Composed Dialog and AlertDialog use box typography for built-in title and
description. Explicit slot size and foreground win. See
`docs/DIALOG_COMPOSITION.md#share-typography-with-a-composed-dialog`.
Styled Sheet and the simpler Styled surface entry points wrap the built-in
title and description at the current width under a box typography scope.
Retained C Sheet inherits the scope from a Row or Column. A custom header
lays out its own content. See
`docs/SURFACES.md#reflow-a-sheet-heading-with-scoped-typography`.
Use `cui_responsive_fits` with the current inner width to choose `horizontal_labels`
in immediate C Form. Keep the field IDs and editors across resize. Built-in
labels, markers, help and errors use scoped typography and keep theme role
colors. Retained C Form inherits the scope from a Row or Column. See
`docs/FORMS.md#reflow-a-form-and-share-its-typography`.
For a responsive retained C Form, set visual width `-1` to fill a definite
Column or share a Row. Set `label_width` and `inline_min_width` with
`cui_bridge_form_configure_layout_v1`. The threshold uses the padded pane's
inner width. Use input width `-1` to fill each field lane. Pass NULL to
restore stacked labels. See `docs/FORMS.md#fit-a-retained-form-to-its-pane`.
A retained Form with measurable fields can reserve its current height above
or below a filling viewport in a definite Column. A growing Textarea above
the viewport updates its reservation during the edit. A later edit that
changes the reserved height requests another frame. See
`docs/FORMS.md#reserve-form-height-beside-a-growing-viewport`.
For retained C, use `cui_bridge_dialog_configure_v1`,
`cui_bridge_dialog_slot_create_v1` and `cui_bridge_dialog_set_action_v1` between
steps. A typed Footer Button queues a click and, by default, an owner CLOSE.
Put a ButtonGroup directly in the Footer and leave it in Action mode to
mark its joined Buttons with the same roles. Set a positive `segment_width`
with `cui_bridge_button_group_set_shell_v1` to wrap its segments in the
current Footer width. Use `CUI_BRIDGE_SIZE_INHERIT` on a Button to apply the
Footer's scoped font size. See
`docs/DIALOG_COMPOSITION.md#join-named-footer-actions-in-a-buttongroup`.
Retained Select, Combobox, Menu, DropdownButton, DatePicker, DateTimePicker
and palette ColorPicker keep their own events in a surface. Closing the
parent dismisses their popups and nested Popover, HoverCard and Tooltip
panels silently, preserving child values. An animated Sheet withdraws
these panels when exit begins. See
`docs/DIALOG_COMPOSITION.md#place-a-choice-or-menu-in-the-footer`.
Closing a retained surface also retires nested Dialog, AlertDialog, Sheet
and Popover models, including a Dialog mounted in a Command slot. Closing
a Sheet retires active choice popups in live Settings descriptions and
Dock toolbars. Use the ancestor's Close for the result.
See `docs/DIALOG_COMPOSITION.md#close-a-hierarchy-of-retained-surfaces`.
For retained C Dock toolbar editing, mount an InputGroup with inline Item
addons or a NumberInput in the toolbar Row. Poll ordinary Submit, addon
activation and scalar Change. Use small sizes and leave room for siblings.
See `docs/DOCK.md#add-a-filter-and-numeric-limit-to-a-retained-panel-toolbar`.
Use `cui_bridge_node_remove` for structural teardown. The next completed
layout returns focus from a removed surface to its eligible surviving opener.
Removing a whole hierarchy uses the outermost removed scope that owned focus.
Removal generates no Close. See
`docs/DIALOG_COMPOSITION.md#restore-focus-after-removing-a-retained-surface`.
For retained C validation, opt into `CUI_BRIDGE_DIALOG_DISMISS_REQUESTS_V1`.
Drain `CUI_BRIDGE_COLLECTION_DIALOG_DISMISS_V2` through
`cui_bridge_poll_collection_notification_v2` after the step. Polling or ignoring
its typed REQUEST leaves the dialog open. Use `cui_bridge_dialog_close_v1` with
a result to schedule a completed Close. The five language builders expose
the existing completed Close and omit the guard and explicit result setter.
See `docs/DIALOG_COMPOSITION.md#guard-dismissal-in-retained-c`.
Use `cui_dialog_refinement_v2` for composed modal backdrops in immediate C.
Use `cui_bridge_dialog_set_backdrop_v1` for copied retained C backdrop color.
Use `cui_bridge_dialog_set_style_v1` for copied retained C panel and slot
refinements and the existing `POPUP` target for panel shadows. Query support
on a configured owner, including while closed. The five language builders
omit a dedicated modal refinement setter.
In the language builders, use an ordinary Button to validate before `set_open(false)`. See
`docs/DIALOG_COMPOSITION.md#compose-a-retained-c-dialog`. For Python or JS/TS,
use `dialog_options`, `dialog_slot`, `dialog_action` and the capability probe
`supports_dialog_composition`. Go uses `DialogOptions`, `DialogSlot` and
`DialogAction`. Rust uses `dialog_options`, `create_dialog_slot` and
`DialogAction`. See `docs/DIALOG_COMPOSITION.md#compose-a-dialog-in-a-language-builder`.
Retained C can opt into `CUI_BRIDGE_VALUE_DIALOG_ACTION_V1` when polling named
Footer Button activations. Read the copied role and owner, check input evidence
flags, and handle the separate Surface CLOSE for the result. Python probes
`app.supports_dialog_action_notifications()` and uses
`app.poll_dialog_action_notifications_v1()` in a manual frame loop. JS/TS
use the same probe with `step_only()` and `poll_dialog_action_notification_v1()`.
Go uses `SupportsDialogActionNotifications` and `PollDialogActionNotificationV1`
after `Step`. Rust uses `supports_dialog_action_notifications` and
`poll_dialog_action_notification_v1` after `step`. Choose one shared queue path
per side effect. See the language examples in `docs/DIALOG_COMPOSITION.md`.
Retained C can also request `CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1` for known built-in
Dialog or AlertDialog dismissal causes. Check capability support and the source
and index flags independently. In Python, probe
`app.supports_dialog_close_notifications()`, then use
`app.poll_dialog_notifications_v1()` for typed closes and named Footer actions.
JavaScript and TypeScript use the same probe and
`app.poll_dialog_notification_v1()` after `app.step_only()`. Go uses
`SupportsDialogCloseNotifications` and `PollDialogNotificationV1` after `Step`.
Rust uses `supports_dialog_close_notifications` and
`poll_dialog_notification_v1` after `step`. See `docs/DIALOG_COMPOSITION.md`
for runnable examples.
In Python or JS/TS, register `on_dialog_action` on a named Footer Button and
`on_close_notification` on Dialog or AlertDialog. Each record selects one
callback after step. The close handler gets a typed cause when known and a
surface result otherwise. Pass `None` or `null` to restore ordinary Click or
Close delivery. Go uses `OnDialogAction` and `OnCloseNotification` with
`Dispatch` or `Run`. Its error-returning live setters accept nil to restore
legacy delivery. Rust uses `on_dialog_action` and `on_close_notification` with
borrowed snapshots and `clear_dialog_action_handler` or
`clear_close_notification_handler` to restore legacy delivery. Apply Rust UI
mutations after dispatch or in the `run_with` after-frame hook. See
`docs/DIALOG_COMPOSITION.md` for runnable callback examples.

For Notification events in C, pass borrowed handlers to
`cui_notifications_with_events` or `cui_root_render_with_notification_events`.
Copy records by assignment. Built-in activation can carry a Core snapshot.
Completed close reports removal after exit with a timeout or explicit cause.
A drawing-free manager uses `cui_notification_update_observe`. In retained C,
select `CUI_BRIDGE_COLLECTION_NOTIFICATION_ACTIVATION_V2` and
`CUI_BRIDGE_COLLECTION_NOTIFICATION_CLOSE_V2` in the wide collection poll for
copied built-in activations and completed explicit or timeout causes. Enable
Close-control activation with `cui_bridge_notification_set_close_activation_v1`.
Ordinary child events and the original Click and Close views remain available.
The five language builders keep those ordinary views. See
`docs/NOTIFICATION_COMPOSITION.md#observe-activation-and-completed-close-in-retained-c`.

Use `cui_bridge_set_severity_v1` for a retained C Alert or Bubble.
Info, success, warning and error use theme colors. Neutral selects a
quiet surface and Default restores the component's original paint.
The setter emits no event. See
`docs/ALERT_BUBBLE_GUIDE.md#choose-severity-in-retained-c`.
Use box text defaults for the face, font size and line height of built-in
Alert and Bubble text. Severity supplies its foreground. See
`docs/ALERT_BUBBLE_GUIDE.md#share-typography-with-status-messages`.

For retained Notification composition in C, probe
`cui_bridge_notification_slot_create_v1` on shared providers. Mount the Body
and Actions columns for ordinary inline controls. Use the single Button or
the Actions column for the action position. Card widths follow the current
viewport on resize while stack motion continues. Child events retain their own
targets. In retained C, probe `cui_bridge_notification_slot_supports_kind_v1`
before adding Alert, GroupBox, Collapsible, Rating, Menu, DropdownButton,
Select, Combobox, Radio or RadioGroup with a shared provider. Popup Items
are leaves. RadioGroup Items can carry passive decorations using
`cui_bridge_radio_item_set_content_v1`. Name the group with
`cui_bridge_set_text` and poll `CUI_BRIDGE_VALUE_SELECTION_V1` for the selected
Item handle. Standalone Radio uses its ordinary Change event.
See `docs/NOTIFICATION_COMPOSITION.md#choose-report-visibility-in-retained-c`.
Probe the same capability for `CUI_BRIDGE_INPUT_GROUP`. In a card it fills
the slot, with a positive visual width as a cap. Item clicks target the addon.
Enter can deliver the group's usual copied Submit text. The edit survives
card closure. See `docs/NOTIFICATION_COMPOSITION.md#edit-a-title-in-retained-c`.
NumberInput also fits either slot. A positive visual width caps the field,
and reopening preserves its draft and latest value. Poll the ordinary scalar
Change. Get Decrement (1) or Increment (2) bounds after the step with
`cui_bridge_numeric_part_bounds`. See
`docs/NOTIFICATION_COMPOSITION.md#set-an-export-quantity-in-retained-c`.
The slot-kind query also admits TextView in retained C. Give it a viewport
height and width -1 to fit the card. Poll its ordinary Change event for
selection. Dismissal preserves the document, selection and scroll. See
`docs/NOTIFICATION_COMPOSITION.md#show-a-markdown-checklist-in-retained-c`.
Retained C also admits `CUI_BRIDGE_SLIDER_MODEL` in either slot. Probe the
kind, enable the typed request queue and use its factory. Use horizontal
parent-fill or a fixed length. Poll proposals after step and accept a complete
pair while the card is active. See
`docs/NOTIFICATION_COMPOSITION.md#edit-an-interval-in-retained-c`.
The nonmodal lists fit their controls. A DropdownButton fills the slot with two
independent halves. Its primary half emits Click. Poll
`CUI_BRIDGE_VALUE_MENU_COMMAND_V1` after step for Menu and DropdownButton commands.
The same capability query admits `CUI_BRIDGE_DATE_PICKER` and
`CUI_BRIDGE_DATE_TIME_PICKER` in retained C. The localized trigger fits its
slot. The nonmodal Calendar preserves outside focus and leaves Close and Clear
reachable. The card's exit retains the last applied value and retires the popup
and any unfinished time digits. Poll the ordinary typed date or date/time
and optional popup records after stepping. For runnable C see
`docs/NOTIFICATION_COMPOSITION.md#schedule-a-review-in-retained-c`.
Retained C accepts `CUI_BRIDGE_COLOR_PICKER` in both slots. Add the normal
popup configuration for a compact palette. Outside presses preserve the
receiving control's input and focus. Poll the normal RGBA and optional
popup records after step. Card exit keeps the applied color and retires the
draft. See `docs/NOTIFICATION_COMPOSITION.md#choose-an-accent-in-retained-c`.
Python, JavaScript and TypeScript probe
`app.supports_notification_slots()` and attach `notification_slot(key, role)`
with `notice.children(...)` before mounting. Go uses
`app.SupportsNotificationSlots()` and `cui.NotificationSlot(key, role)` in
`notice.Children(...)`. Rust uses `app.supports_notification_slots()` and
`app.create_notification_slot(notice, NotificationSlot::Body, key)` or
`build_notification_slot` for a fluent Column.
In Python, JavaScript and TypeScript, call
`app.supports_notification_slot_kind(widget.kind)` before adding optional
descendants. The builders use the same check before mount. Older shared
providers with the slot factory retain the original kinds.
Go uses `app.SupportsNotificationSlotChild(widget)` for the same check.
Rust calls `app.supports_notification_slot_kind(kind)` with an ordinary
`Kind` before creating the native child. Specialized factories keep their
own parent and admission checks.
See `docs/NOTIFICATION_COMPOSITION.md` for supported kinds and runnable examples.
For retained card shadows, query Notification `MAIN` for the conditional
`CARD` target in C or any of the five builders. This query works while closed
and detects an older part-shadow provider. Set a copied style or preset.
Empty suppresses the default and reset restores it. See
`docs/BRIDGE_PART_SHADOWS.md` for the typed roles and mounting rules.
Retained C sets card fill, border color and width, and four corners via
`cui_bridge_notification_set_card_style_v1`. In Python, JavaScript and
TypeScript check `app.supports_notification_card_style()` and use
`card.set_card_style(style)`. Go uses `app.SupportsNotificationCardStyle()`
and `card.SetNotificationCardStyle(&style)`. Rust uses
`app.supports_notification_card_style()` and
`app.set_notification_card_style(card, Some(&style))`. All copy the style.
Omitted fields use the theme. Passing no style resets the surface
independently of the shadow. Retained C also uses
`cui_bridge_notification_set_close_style_v1` for the Close fill phases, icon,
focus, corners and cursor. These Notification appearance APIs work beneath
Row/Column or Root View. See `docs/NOTIFICATION_COMPOSITION.md`.
Python, JavaScript and TypeScript probe `app.supports_notification_close_style()`
and set or reset the independent Close override with `card.set_close_style(...)`
and `None` or `null`. Go uses `app.SupportsNotificationCloseStyle()`
and `card.SetNotificationCloseStyle(&style)`. Rust uses
`app.supports_notification_close_style()` and
`app.set_notification_close_style(card, Some(&style))`.

For a pinned navigation header/footer with body-only scrolling, use
`cui_sidebar` with a persistent measurement cache. Tab and accessibility focus
reveal mounted controls using the previous completed geometry. A targeted
accessibility Activate invokes the mounted Item by ID and preserves focus.
On Linux, AT-SPI ScrollTo with the optional provider reveals a mounted body
row while preserving focus, selection and pinned controls.
Pass a `scrollbar_style` to configure the lane. In retained C, check
`cui_bridge_scrollbar_style_supported_v1` and copy a per-node override with
`cui_bridge_set_scrollbar_style_v1`. A null record restores the theme. See
`docs/SCROLLBAR_APPEARANCE.md` for supported kinds. See `docs/SIDEBAR.md` for scroll,
focus and virtualization behavior. In retained C, create pinned Columns with
`cui_bridge_sidebar_slot_create_v1`. Match pinned control records after
stepping. Expanded slots accept Input, Select, Combobox and DropdownButton. Footer popups
prefer to open upward. Switching rail modes retains pinned node
handles and closes omitted popups. See the
`bindings/bridge/examples/sidebar_workspace.c` workspace and its build commands
in `docs/SIDEBAR.md`. For the verified Linux AT-SPI actions and limits of the
pinned adapter, see `docs/NATIVE_ACCESSIBILITY.md#sidebar-actions`.

In retained C, use `cui_bridge_tabs_set_layout_v1` for a bounded horizontal
or vertical strip. Set flags for manual activation and the All tabs menu.
Use `cui_bridge_list_set_visible_rows_v1` for a bounded List. Both take
per-node scrollbar styles and use the existing post-step selection queue.
See `docs/CHOICE.md#bounded-tabs-and-list-in-retained-c` for the runnable
Project Workspace example. The language builders expose the unbounded layouts.
Use `cui_bridge_set_design_size` for retained Tabs, List, Menu, DropdownButton,
Select, ComboBox and both Badge kinds in C. Use `CUI_BRIDGE_SIZE_INHERIT` to reset.
The setter also covers retained boolean controls, RadioGroup, text and numeric
fields, InputGroup, Form, Settings, Toolbar, Tag, DescriptionList, linear
Progress, ButtonGroup and Rating. Set box text defaults to style built-in
Toolbar commands and retained passive Item labels. A named Toolbar size
sets the label size. The default bar fits taller controls under the scope.
See `docs/TOOLBAR.md#share-typography-with-an-editing-toolbar`.
Use `cui_bridge_set_control_cursor_v1` on Rating marks and Clear or on a
ButtonGroup. An explicit cursor on a segment overrides the group's setting. Size built-in Settings fields through
the Settings owner. See `docs/DESIGN_SIZES.md` for precedence and runnable C.
For a retained C Settings dropdown, add a Select field with leaf Item options.
Set the default with `cui_bridge_set_selected` before the first frame. Reset
restores that handle. Enable typed SELECTION polling for the field.
See `docs/SETTINGS.md#add-a-dropdown-to-retained-settings`.
Set box text defaults for Settings content headings and plain descriptions.
Explicit design sizes still choose the base size. The page viewport and
scrollbar resize to fit the current wrapped heading and description. Virtual
groups remeasure when typography or font metrics change. See
`docs/SETTINGS.md#set-typography-for-the-preferences-pane`.
Use `cui_bridge_settings_description_create_v1` for a fitted Markdown TextView
or passive retained content beside a field. Set plain detail for search
and fallback. See `docs/SETTINGS.md#add-a-rich-description-in-retained-c`.
Use `cui_bridge_settings_live_description_create_v1` for a retained C Button,
Boolean control, Input, Select, Combobox, Menu or DropdownButton beside a standard field. Poll
each child's ordinary event after stepping. Set the field's plain detail before the first
step for search and fallback. See
`docs/SETTINGS.md#compose-an-editable-preview-in-a-retained-description`.
Live descriptions also mount ordinary NumberInput and Textarea nodes in C.
Poll scalar and text Change records using the child handles. Column layouts
fit the current description width. Settings reset preserves each draft.
See `docs/SETTINGS.md#edit-a-template-in-a-live-description`.
Poll with `CUI_BRIDGE_VALUE_MENU_COMMAND_V1` for a description command. A split
button's primary Click is separate. Pane movement retires a stale menu.
See `docs/SETTINGS.md#add-commands-to-a-live-description`.
Live descriptions can also mount DatePicker, DateTimePicker and palette
ColorPicker. Poll their ordinary typed values. The pane retires an open
picker silently if its field moves out of view or becomes disabled.
See `docs/SETTINGS.md#choose-publishing-defaults-in-a-live-description`.
For an immediate C Settings item, `cui_settings_with_content` can mount a TextView
description before its built-in field. Supply plain description text for search
and fallback. See `docs/SETTINGS.md#compose-an-item-description`.
C and Linux AT-SPI ScrollTo reveal mounted Command results and Settings
controls, including Settings virtual overscan and its workspace navigation.
Command keeps the query and result highlight during scroll. See
`docs/ACCESSIBILITY_ACTIONS.md#scroll-into-view`.
For long immediate C Settings pages, allocate a `cui_settings_virtual` workspace
and submit with `cui_settings_virtualized`. Search and reset cover all matching
groups. Use the returned mounted count to check the viewport. See
`docs/SETTINGS.md#virtualize-a-long-settings-page`.
For retained C, enable the group viewport with
`cui_bridge_settings_set_virtualization_v1` and reveal a group by handle with
`cui_bridge_settings_jump_to_group_v1`. The language builders still submit all
groups. See `docs/SETTINGS.md#virtualize-a-retained-c-settings-page`.
For retained Table, use the same size setter and
`cui_bridge_table_set_row_style_v1` for copied header, body and alternate
backgrounds. Use `cui_bridge_table_configure_columns_v1` for copied fixed or
growing column widths and independent heading and body alignment.
Use `cui_table_resolve_grid_v1` or the retained `cui_bridge_table_configure_grid_v1`
for proportional tracks and optional minimum-preserving overflow. See
`docs/TABLE.md#resolve-a-shared-column-grid`. For wider retained content, choose
horizontal scrolling with `cui_bridge_scrollable_set_axes_v1` and supply an
explicit extent with `cui_bridge_set_scroll_extent`. See
`docs/SCROLL.md#choose-scroll-axes-in-retained-c` and
`docs/TABLE.md#style-a-retained-table-in-c` (runnable C review queue).
Use `cui_table_begin_cell_spanning_v1` with a resolved width and one-based start
column, or `cui_bridge_table_set_cell_span_v1` on a retained cell Item.
See `docs/TABLE.md#span-adjacent-columns` for the immediate example.
Use `cui_table_begin_cell_styled_v1` or `cui_bridge_table_set_cell_style_v1`
for per-cell paint and physical insets. The span and column layout stay intact.
Use `cui_bridge_table_cell_content_create_v1` for a passive Row inside a retained
heading or body cell. The Item text supplies its accessible name and default
label. See `docs/TABLE.md#compose-a-heading-or-body-cell`.
For interactive children use `cui_bridge_table_cell_live_content_create_v1`.
Create supported in-flow controls in the Row and poll each child's normal
events. A cell accepts one slot. See `docs/TABLE.md#put-live-controls-in-a-cell`.
Retained C also accepts Select, Combobox, Menu and DropdownButton with Item
children. Poll ordinary selection, query or command records. Moving a cell's
Scrollable retires open menus. See `docs/TABLE.md#put-a-choice-menu-in-a-retained-table-cell`.
Use the same live slot for DatePicker, DateTimePicker and palette ColorPicker.
Poll ordinary typed value and optional popup records. For an example, see
`docs/TABLE.md#put-a-date-time-or-color-picker-in-a-retained-table-cell`.

Use `cui_bridge_table_section_create_v1` and
`cui_bridge_table_caption_create_v1` to make a grouped retained Table with a
text caption. Choose flat rows or explicit sections. See
`docs/TABLE.md#group-rows-and-add-a-caption`.
Use `cui_bridge_table_set_part_style_v1` for copied fill, border, corners and
text color on each Table part. Use the checked immediate styled begin and
caption functions for part paint. Padding remains a cell option. See
`docs/TABLE.md#style-a-table-section-row-or-caption`.


For opt-in C control shadow examples, read `docs/CONTROL_SURFACE_SHADOW_GALLERY.md`.
Button's captured instance patch replays after disabled; an instance shadow must
explicitly clear for disabled if that is the intended result. Named selection
indicators do not add semantics; Switch thumb shadows remain track-clipped, and
legacy Slider exposes only its track. These gallery routes do not establish all78
shadow coverage or foreign-builder callback parity. Check the guide's proof status.
## Slider palette values

Read `docs/SLIDER_PALETTE.md` and `include/cui/cui_slider_palette.h` for the
C-only owned value resolver. Four CUI builtin adaptations decode encoded theme
bytes; 38 named source palettes preserve pinned source color semantics and the
Aurora Light two-stop gradient. Custom themes never acquire a named identity.
These values do not change Slider rendering: there is no palette setter, brush
sampler or Python/JS/TS/Go/Rust builder API. Disabled/theme presentation remains
partial; do not claim complete Slider parity from these values.

## Core numeric accessibility input

Read `docs/CORE_NUMERIC_ACCESSIBILITY.md` and exact `include/cui/cui.h` before
using explicit numeric capabilities, typed SET_VALUE queueing or claims. Legacy
Slider roles do not opt in automatically. Snapshot readiness certifies completed
Core semantics only; not rendering, native numeric AT delivery or owner acceptance.
No new host/model/bridge/Python/JS/TS/Go/Rust numeric authoring is implied.

The browser gallery uses native range controls for Slider semantics with a
Set Value capability. Read `docs/CORE_NUMERIC_ACCESSIBILITY.md` for host units
and owner confirmation. Headless Chromium checks the DOM boundary for Sheet,
typed Slider and Rating. Physical assistive-technology acceptance stays open.

For the C-only typed Slider value, domain and math helpers, read
`docs/SLIDER_MODEL_VALUES.md` and `include/cui/cui_slider_model.h`. Single/Range
records and initialized state own their data; proposals require explicit owner
acceptance. For the explicit-size C Base route include
`cui/cui_base_slider_model.h` and read `docs/BASE_SLIDER_MODEL.md`. It paints
Single/Range horizontal/vertical geometry and emits typed synchronous proposals
with frozen current/evolving requested intent; callback may mutate external
owner/userdata, never active UI/state/options. Numeric input is current-thumb
opt-in and busy rejection is independent of owner acceptance. See the Styled and
retained builder guides below for their additional contracts. Preserve legacy
scalar routes and whole-family partial status.

For in-frame prior Core geometry/semantic validity use the narrowly scoped
`cui_frame_input_snapshot_ready`, separately from outside-frame numeric readiness.
Read `docs/CORE_NUMERIC_ACCESSIBILITY.md`: readiness does not imply current
modal/target eligibility, renderer/host success or numeric capability; inert and
layout-only calls still require their ordinary frame eligibility checks. Failed
V2 admission invalidates new readiness without changing legacy input routing.

For a complete C-only controlled Base Slider program, read
`examples/slider_model_controlled.c` and `docs/BASE_SLIDER_MODEL.md`. It defines
persistent state, callback, composition and a windowless driver; owner acceptance
is explicit on UPDATE. CANCEL may carry an old kind/domain and must not be blindly
accepted. This example does not add Styled rendering or foreign builders.

Slider's C-only `cui_slider_style_resolve_v1` owns source metrics and
an exact background brush value; read `docs/SLIDER_STYLE_VALUES.md` and its header.
It is a pure resolver, not a Styled widget or renderer capability. Preserve
Aurora's gradient and distinguish transparent masked overrides; never infer a
preset from custom theme bytes or flatten a brush for unsupported adapters.

The C-only typed Styled Slider facade is in `cui_styled_slider_model.h`;
read `docs/STYLED_SLIDER_MODEL.md` and the complete compiled
`examples/styled_slider_model_controlled.c`. It reuses the Base handler and double
Single/Range ownership, with separate owned ring motion and passive absolute Core
wake deadlines. Visible V1 gradient thumbs reject atomically; copied V2 support is
a host obligation, and current adapters do not render Aurora. Inert/layout-only/
blocked/recovery calls never advance presentation. This C facade covers the
documented Slider presentation subset.

For the browser Slider demonstration, use the complete callback/init/compose
copy panel in `web/modules/slider_usage.js` and the gallery section of
`docs/STYLED_SLIDER_MODEL.md`. Its owned pair accepts or rejects proposals
explicitly; it does not use the legacy float autoaccept path. Both axes and
reverse/log are supported in ordinary flow. Keep the old reducer during config
transitions to deliver captured CANCEL; do not accept a cancelled old-domain pair
blindly. Convert passive Core-clock deadlines to the host monotonic clock.
The demonstration does not confer native numeric/all-five builder/V2 adapter
support or vertical registered-scroll admission.

Definite retained Columns reserve ordinary Slider and Rating height beside
filling viewports. A vertical parent-fill SliderModel shares the remaining
height with other growers. Above an auto-growing Textarea, the track and
thumbs fit the edit frame. Omission expires receipts and withholds new
proposals for that slider. See
`docs/BRIDGE_SLIDER_MODEL.md#fit-a-fader-above-a-growing-editor`.

For C bridge controlled Slider kind81, read
`docs/BRIDGE_SLIDER_MODEL.md` and matching `include/cui/cui_bridge.h`. Resolve the
complete optional symbol group before use; enable the separate owned FIFO, poll
after step and explicitly accept full double Single/Range pairs using receipts.
Polling never autoaccepts or emits legacy CHANGE. Expired records remain readable,
not acceptable. Native owner TLS and explicit final-module-verified unshared WASM
are the supported modes; default/shared WASM remains versions0. The Python controlled builder is documented in
`docs/PYTHON_SLIDER_MODEL.md`; read its complete source records in
`bindings/python/cui_bridge/slider_model.py` and runnable UI in
`bindings/bridge/examples/slider_model.py`. Resolve the complete optional group,
keep int identities and frozen copies, dispatch after legacy events, explicitly
accept full pairs, and never retain ctypes views across callbacks. Typed callbacks
may mutate external owner state/enqueue later work; nested step/run/dispatch reject.
For the matching Node/TypeScript subset read `docs/NODE_SLIDER_MODEL.md` and
`bindings/node/slider-model.cjs`; complete UI examples are
`bindings/node/examples/slider-model.cjs` and
`bindings/typescript/examples/slider_model.ts`. Keep uint64 identities as BigInt,
retain original frozen receipts (numeric clones confer no authority), and preserve
Node close versus dispose semantics. Callbacks run after legacy dispatch with
no C views; direct C custom Styled style/motion structs remain unbound.
For the Go controlled subset read `docs/GO_SLIDER_MODEL.md`, owned definitions
in `bindings/go/cui/slider_model.go`, and the complete UI in
`bindings/go/examples/slider_model/main.go`. Keep float64 values/uint64 identities,
explicit receipt acceptance and the existing creating-goroutine OS-thread lock
through Close. RequestClose only requests shutdown; copied records retain no App.
For the Rust subset read `docs/RUST_SLIDER_MODEL.md`, owned definitions
in `bindings/rust/src/slider_model.rs` and the complete UI in
`bindings/rust/examples/slider_model.rs`. Keep f64 values/u64 identities, local
issued receipt tokens and explicit full-pair acceptance. The HRTB callback context
forwards only approved UI/owner operations, never App/step/run/dispatch or owned
destruction. App remains !Send/!Sync; close only requests shutdown, Drop destroys.
Linux1.99.1 dynamic and matching bundled-static checks passed; MSRV1.85.1
remains a required follow-up. Source closure proof is not package publication. Native numeric delivery and V2
gradient adapters remain pending.

The Go and Rust Slider examples verify real proposals in headless mode by
default. Pass `-font` in Go or `--font` in Rust with an SDL-enabled provider
to run the UI and inspect proposed and confirmed values interactively.

For controlled Python Slider provider records, absent input fields and inactive
numeric evidence must be zero, coordinates/numeric evidence finite, repeat 0/1,
and absent source UNKNOWN. Invalid copied evidence raises BridgeError before
publishing a request; do not invent metadata. See docs/PYTHON_SLIDER_MODEL.md and
docs/design/SLIDER_BINDING_WIRE_CONFORMANCE.md for per-language omissions.

Node/TypeScript and Go controlled Slider copied requests also reject nonzero
inactive numeric evidence before publishing receipt authority. Accessibility
INCREMENT/DECREMENT carry zero numeric evidence; explicit typed SET remains
supported. This does not imply complete type-specific inactive-field or native
accessibility coverage; inspect the per-language wire conformance guide.

## Indexed pointer regions and Table touch

Read `docs/EVENT_HOVER.md` and the full `include/cui/cui.h` contract before using
`cui_event_hovered`. It reads an indexed pointer event against prior clipped
semantic geometry, independent of consumption/capture; it does not publish
current paint bounds or perform event propagation. Use `cui_hovered` for the
latest pointer position and ordinary hover styling. Virtualize long lists
when layout permits; see `docs/PERFORMANCE.md`. Enabled movable Table headers
own touch reorder while body/nonmovable header pan remains available. Follow
`docs/TABLE.md`; do not infer Dialog reopen or all-consumer lifecycle completion.
Use `cui_table_begin_row_ex` for a static Table's custom header and row fills.
Set `striped` for DataTable body stripes. Selected cells take precedence.
For retained DataTable loading, use `cui_bridge_data_table_set_loading_v1`
after binding column headers. Python, JS/TS and Rust use `table_loading`; Go
uses `TableLoading` or `SetDataTableLoading`. Loading replaces body rows with a
busy status and pauses paging. Keyed replacement keeps the state until cleared.
The app owns its fetch and stale-response policy. See `docs/BRIDGE_COMPONENTS.md`.
For semantic header groups and a fixed DataTable summary, use
`cui_data_table_with_parts_v1` in immediate C. Set a positive footer height and
an accessible label. Retained C uses the passive `CUI_BRIDGE_DATA_TABLE_SUMMARY_FOOTER_V1`
region and a copied label. Grid indices include the headings and footer while
results still use model rows and columns. See `docs/TABLE.md`.
For live footer controls in retained C, use
`cui_bridge_data_table_footer_live_content_create_v1` after binding. The Row
shares the summary address and slot budget. Children use ordinary events and
are disabled during load. See `docs/TABLE.md#keep-datatable-actions-in-the-footer`.
Use `cui_bridge_data_table_cell_live_content_create_v1` to compose ordinary
controls in a keyed retained body cell. Select and Combobox accept leaf Item
options alongside sibling controls. Use `cui_bridge_set_visual_size` for a
narrower Combobox query. Child events stay independent. Popups can extend
beyond the table and close when their triggers are suspended. Resolve a
descendant's address while its handle is live. Use the dedicated Select
factory for a cell-fitted trigger. Both live paths are retained C. See
`docs/BRIDGE_COMPONENTS.md#compose-controls-in-a-keyed-datatable-cell`.
A keyed cell Row can also mount Menu or DropdownButton with leaf Items.
Poll `CUI_BRIDGE_VALUE_MENU_COMMAND_V1` and resolve the row address before
removing the control. A moved cell retires old popup targets. See
`docs/BRIDGE_COMPONENTS.md#put-a-command-menu-in-a-keyed-datatable-cell`.
DatePicker and DateTimePicker use the same live C cell Row. Their nonmodal
calendars close on cell movement or suspension. Poll the usual date/time and
popup records. See `docs/BRIDGE_COMPONENTS.md#schedule-a-date-in-a-keyed-datatable-cell`.
ColorPicker starts with an XS theme palette in a live keyed cell. Poll RGBA
and optional popup records; a moved or suspended picker keeps its applied
color. See `docs/BRIDGE_COMPONENTS.md#edit-a-color-in-a-keyed-datatable-cell`.
For passive retained DataTable content in C, use
`cui_bridge_data_table_content_create_v1` after binding. A nonzero row key
addresses a body cell and zero addresses a column heading. The zero-based
source column stays stable across display reorder. Add passive children inside
the owned slot. Matrix text remains the accessible name and fallback paint.
Use up to 64 slots per table. Python and JS/TS expose `data_table_content`,
Go exposes `DataTableContent`, and Rust exposes `App::build_data_table_content`.
Probe provider support before opting in. The slot is passive. See the inbox
examples in `docs/BRIDGE_COMPONENTS.md`.
For a cell action in retained C, create a keyed body Button with
`cui_bridge_data_table_cell_button_create_v1`. It shares the passive slot
limit and leaves selection alone. The Button fits the padded cell, and
fully clipped Buttons leave focus and accessibility order. Poll
`CUI_BRIDGE_VALUE_DATA_TABLE_CELL_BUTTON_V1` for the copied address and input
evidence, or use the existing Button Click drain. See
`docs/BRIDGE_COMPONENTS.md#add-a-button-to-a-keyed-datatable-cell-in-c`.
In retained C, use `cui_bridge_data_table_cell_boolean_create_v1` to mount
a Checkbox, Switch or Toggle at a keyed body cell. Poll its regular Boolean
change and use `cui_bridge_data_table_cell_control_address_v1` to resolve the
live control to its table, row key and zero-based source column. The same
query supports cell Buttons. The new factory and query are C APIs. See
`docs/BRIDGE_COMPONENTS.md#put-a-boolean-control-in-a-keyed-datatable-cell`.
For one editable keyed body cell, use
`cui_bridge_data_table_cell_input_create_v1` in retained C. The field owns
its draft while the table owns the matrix. Clipping or loading suspends the
field and releases focus and IME ownership. Poll
`CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1` to save on Enter, or handle the ordinary
Change to apply edits. Resolve the live address with the same control query.
See `docs/BRIDGE_COMPONENTS.md#edit-a-keyed-datatable-cell-in-c`.
For a fitted numeric field and step buttons at a keyed address, use
`cui_bridge_data_table_cell_number_input_create_v1` in retained C.
Use the normal range and value setters and poll `CUI_BRIDGE_VALUE_SCALAR_V1`.
Resolve the editor with the same address query. The draft survives clipping
and movement; matrix text appears when the editor cannot fit.
See `docs/BRIDGE_COMPONENTS.md#edit-a-number-in-a-keyed-datatable-cell`.
Use `cui_bridge_data_table_cell_textarea_create_v1` to edit multiline text in
a keyed body cell. The padded cell caps the editor on both axes. Poll the
ordinary `CUI_BRIDGE_VALUE_TEXT_V1` Change. The draft survives clipping,
movement and loading. Enter inserts a newline. See
`docs/BRIDGE_COMPONENTS.md#edit-a-multiline-note-in-a-keyed-datatable-cell`.
Retained C can configure display-span groups with
`cui_bridge_data_table_configure_groups_v1`. Each level covers all columns
without crossing the pinned boundary. Use `cui_bridge_data_table_region_content_create_v1`
for passive row headings, group headings, loading and empty content. These
regions share the 64-slot limit. Language builders expose cell and column
heading slots. See `docs/BRIDGE_COMPONENTS.md` for the retained C example.
For retained pinning, use `cui_bridge_data_table_set_pinned_column_count_v1`
after binding the matrix. Python, JS/TS and Rust use `pin_table_columns`.
Go uses `PinTableColumns`. The first columns in display order stay fixed
while the rest scroll. Zero clears the prefix. Layout support is optional
and separate from notification capture. See `docs/BRIDGE_COMPONENTS.md`.
When combining pinned columns with grouped headers in immediate C, keep each
group on one side of the pin boundary. The composed DataTable gallery changes
its group spans when enabling the pinned Name column.
For a numbered sticky leading band in retained C, call
`cui_bridge_data_table_configure_row_headers_v1` after binding. Use
`cui_bridge_data_table_set_row_header_events_v1` and the
`CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1` mask to observe row-key activation
or context after step. Python, JS/TS and Rust use
`configure_table_row_headers` and `on_data_table_row_header_event`. Go uses
`ConfigureTableRowHeaders` and `OnDataTableRowHeaderEvent`. Check layout and
event capabilities independently. Row mode allows selection. Cell and Column
modes keep selection in the applied mode. Custom retained row header content
remains open. See the inbox examples linked from `docs/BRIDGE_COMPONENTS.md`.

For Skeleton, read `docs/SKELETON_PALETTE.md`: legacy phase APIs remain distinct
from scheduled fixed-size `cui_skeleton_ex` and owned-color `cui_skeleton_with_palette`.
Explicit preset resolution preserves Skeleton source colors and authored alpha0;
`from_theme` is a secondary-color fallback, never inferred preset identity.
Focused worker native/software/WASM proof and root strict/distribution checks
pass (17 headless checks and 18 skill tests). The additive `cui_skeleton_present` route owns its responsive root layout; read
`docs/SKELETON_RESPONSIVE.md` and its header. For profile, article-list and table
loading recipes with app-owned rem and busy/status, see `examples/skeleton_recipes/scene.h`.
Pass an owned palette directly for an authored Skeleton color. C's opt-in
ThemeSet registry v2 imports a dedicated solid `skeleton.background` and uses
the resulting secondary when it is absent. See `docs/THEME_REGISTRY_GUIDE.md`
and `include/cui/cui_theme_registry.h`.
Use the optional retained C bridge in `docs/BRIDGE_SKELETON.md` for copied
configuration, responsive sizing, and per-node wake hints on the Core clock.
Use `docs/PYTHON_SKELETON.md` for the optional Python responsive builder and
the runnable profile UI. See `docs/NODE_SKELETON.md`, `docs/GO_SKELETON.md`
and `docs/RUST_SKELETON.md` for their responsive builders. The legacy factory
works with alpha.4.

For retained C apps on SDL, use `cui_bridge_follow_system_theme_v1` with a
light and dark preset pair. An unknown system scheme starts light and keeps the
current direction once following. `cui_bridge_set_theme_preset` selects an
explicit override. For immediate C, observe `cui_sdl3_appearance` and apply
your theme policy. See `docs/SDL_SYSTEM_APPEARANCE.md#retained-c-apps`.
The five language builders expose manual presets. On Linux SDL, enable
`CUI_BUILD_LINUX_PREFERENCES` to follow contrast and motion independently. For
retained C, call `cui_bridge_follow_system_accessibility_v1` with the chosen
flags, and pass zero to stop following. High contrast preserves the selected
preset for restoration. For immediate C, check each known bit in the copied
snapshot and apply the app's own policy. Stop and poll through the same SDL
window that started the observer. See `docs/SDL_SYSTEM_APPEARANCE.md` for both
runnable examples.

For app-owned SVG data, read `docs/BRIDGE_ICON_RESOURCES.md` and
`include/cui/cui_bridge.h`. Working source adds
`docs/BRIDGE_ICON_PRESENTATION.md` for copied styling, shared resources and
per-frame results in retained C nodes. Probe presentation separately from the
alpha.4 resource API. `docs/BRIDGE_BADGE.md` covers the optional C container and
its child events, artwork and indicator result. Keep resources on the app's owner
thread. Python supports those resources and retained builders. Run the Python
inbox example from `docs/PYTHON_ICON_BADGE.md` or use the JavaScript and TypeScript
builders in `docs/NODE_ICON_BADGE.md`. Go covers resources and retained
authoring in `docs/GO_ICON_RESOURCES.md` and `docs/GO_ICON_BADGE.md`.
Rust covers both the owned SVG resource API in `docs/RUST_ICON_RESOURCES.md`
and retained Icon and Badge authoring in `docs/RUST_ICON_BADGE.md`.
