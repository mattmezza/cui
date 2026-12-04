# Numeric and sequence controls

`cui_numeric.h` provides NumberInput, Pagination, Rating and Stepper. Values and changes belong to the application; a true result signals a controlled value/index change. Theme values define typography, surfaces and spacing. Each styled function calls its corresponding `cui_base_*` reducer exactly once, then paints without adding semantics or mutating state. Base reducers are independently usable with custom layouts and emit no draw commands. `cui_numeric_part_id` exposes stable child IDs for these layouts. Button/page/star/step activations are processed in input order, including multiple activations in one frame. The implementation is portable C11 and uses semantic snapshots and common draw commands, without platform or Clay types.

## NumberInput

Create a single-line `cui_edit` attached to an application-owned NUL-terminated buffer, then zero-initialize `cui_number_state` with its borrowed editor. The editor must outlive the state. Drafts are bounded to 127 bytes; a 128-byte buffer accommodates every supported draft. Editor history/scratch allocation remains explicit in its configuration.

`cui_number_input` accepts a finite `double *value`. Initialization and subsequent external value replacements synchronize the draft. Valid typing updates the value immediately; incomplete drafts such as `-` or `.` stay visible without replacing the last accepted value. Default typing admits an optional leading sign, digits and a decimal point; optional exponent typing admits incomplete exponent drafts until they become valid. Full-width digits, signs, decimal point and ideographic full stop normalize to ASCII. Other characters, malformed UTF-8, invalid prospective syntax and oversized insertions are rejected atomically. Editable drafts follow the [horizontal Input shortcuts](INPUT.md#default-keyboard-editing), including Command+Left/Right and Shift selection. Ctrl/Alt+Backspace or Delete erases a word segment. A decimal such as `12.5` is one word segment. Ctrl/Command+Z, Shift+Z and Y use the configured editor history.

Enter submits, and Enter or blur clamps valid drafts to optional finite min/max bounds. Up/Down and plus/minus buttons use fixed positive `step` or an application callback receiving value/direction. Invalid/nonpositive steps do not mutate the value; `step_direction` still reports an attempted step for application-owned handling. Stepping below the minimum downwards or above the maximum upwards does nothing. Crossing a bound clamps in the requested direction; finite overflow without a bound is rejected. Draft formatting failures do not commit a button step. Disabled suppresses editing and focus; readonly keeps readable/focusable text while suppressing editing and stepping. Prefix, suffix and field width are configurable.

With a [context clipboard provider](INPUT.md#set-the-default-clipboard-in-immediate-c),
Ctrl/Command+C copies the selected draft with its current formatting. Cut waits
for a successful clipboard write. Readonly allows selection and copy. Paste
uses the same normalization, bounded numeric grammar and value updates as
typing. Invalid or empty clipboard text preserves both the draft and selection.
Retained SDL apps and the WASM gallery connect the provider automatically.

Standalone `cui_number_parse` recognizes strict ASCII decimal/exponent grammar without whitespace, hexadecimal, comma, NaN or infinity. It validates before adapting the single decimal point to the current C locale's radix for one correctly rounded `strtod` conversion. `cui_number_format` reverses locale radix adaptation and emits 17 significant digits, preserving finite double round trips, including signed zero and nonzero subnormals. Underflow to zero is rejected. These functions never mutate global locale; concurrent changes of the process locale remain unsupported. Semantic float values/ranges saturate at `FLT_MAX` when the accepted double exceeds semantic storage precision.

NumberInput renders the decrement button, centered editable value and increment button inside a single themed frame. Its `name` is an accessible label rather than a painted legend. Source Minus/Plus SVGs use the theme asset provider; no textual +/- stand-ins are painted. Step buttons remain pointer-only and route pointer focus to the editor, with accessible Increment/Decrement names. They stay enabled at configured bounds; an attempted step reports its direction while the clamped value stays unchanged. Arrow-key stepping still belongs to the focused editor. Step buttons have only the outer corners rounded, one pixel inside the frame radius, and fill the frame's inner height. Normal is transparent, hover uses input at40% alpha and held uses60%; glyphs use secondary foreground. Disabled dims the whole frame to50%, with the source disabled input/border tokens inside. `no_appearance` suppresses the frame surface/border. The renderer shares Input's selection and caret painting, with retained horizontal scrolling.

`cui_number_options.size` defaults to `CUI_NUMBER_MEDIUM` (zero); SMALL, LARGE, XSMALL and CUSTOM are available. `cui_number_measure` exposes the complete metrics. Preset metrics scale by positive `density` or `theme.font_size / 16`: XS/S/M/L heights20/24/32/44, fonts12/14/14/16 and line box20. Step widths24/24/32/32 and SVG sizes12/14/16/24 follow the frozen source. Custom size is the frame height, step width and icon size, with font87.5% of that size. The frame defaults to 200 logical pixels and can grow to fit a wider named size. An explicit width centers the value on the first frame. The inner field uses Source Input padding without another border or surface.

Remaining GPUI options include thousands-separator masks, custom pattern validation and fully composed prefix/suffix elements. NumberInput still has gaps in pointer text positioning and IME. Its semantic field is currently Textbox rather than a native SpinButton role; the outer focus shadow remains open. The editable value follows the shared [insertion caret policy](INPUT.md#insertion-caret). For editing automatically formatted scientific values, enable `allow_exponent`.

### Read and edit the focused draft with assistive technology

Base and Styled NumberInput publish the focused draft and its single selection
when the host reserves [focused text storage](ACCESSIBILITY.md#read-the-focused-public-text-value-in-a-c-host).
The draft preserves the user's decimal digits and trailing zeros. This also
lets a host read precise values that exceed the precision of semantic floats.
The optional Linux AT-SPI provider reads the draft, moves the caret and
selection, and supports whole or ranged replacements and clipboard requests.
The WASM NumberInput demo exposes the focused text and selection in its native
browser field and accepts Chromium's whole-text Set Value input event.

Replacements use the same numeric syntax, full-width normalization and draft
limit as typing. Rejected or stale edits preserve the draft and selection.
Accepted text changes are undoable when the editor has history. A complete
draft updates the application value and follows the usual aggregate Change
path. Enter and blur still apply the configured bounds. Read-only fields can
expose their draft. Active preedit, disabled, unfocused and retired editors
cannot accept these edit requests. The editable field keeps its Textbox role
and separate Increment and Decrement buttons. Native numeric range editing
through a SpinButton remains open.

### Share typography with a quantity field

The Styled value, prefix and suffix inherit the containing box's font
family, weight, italic, monospace, letter spacing, line height and foreground.
The frame and step buttons grow vertically when a larger line box needs
more room. A named design size or a nondefault legacy size keeps its font size.
For long decorations or large type, give the field enough width for the
prefix, suffix, step buttons and editable value.

```c
#include <cui/cui_numeric.h>

cui_number_result draw_weight(cui_context *ui, cui_id group, cui_id field,
                              const cui_theme *theme, cui_number_state *state,
                              double *kilograms) {
    cui_begin_box(ui, group, (cui_box){.width = -1});
    (void)cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
        .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_WEIGHT |
                  CUI_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 22,
        .line_height = 32,
        .style = {.weight = CUI_TEXT_WEIGHT_SEMIBOLD},
    });
    cui_number_result result = cui_number_input(
        ui, field, theme, cui_string("Shipping weight"), state, kilograms,
        (cui_number_options){.width = 240, .step = .25, .suffix = cui_string("kg")});
    cui_end_box(ui);
    return result;
}
```

For a retained C NumberInput, use `cui_bridge_set_text_defaults_v2` on its
containing Row or Column. NumberInput keeps its existing synchronous
immediate events and retained Change records. Use the immediate C options
to author a prefix or suffix.
[Typography guide](TYPOGRAPHY.md#share-typography-with-a-box)

### Fit NumberInput to a form or row

In immediate C, pass `.width = -1` inside a Column with a definite inner
width. In retained C, pass `-1, 0` to `cui_bridge_set_visual_size` on an
ordinary NumberInput. A definite retained Row can divide its remaining
width among growing children, including a NumberInput alongside a sibling
with an explicit width.

```c
cui_bridge_node frequency;
/* Check each returned status before continuing. */
cui_bridge_node_create(app, form_row, CUI_BRIDGE_NUMBER_INPUT, "frequency", &frequency);
cui_bridge_set_text(app, frequency, "Reports per week");
cui_bridge_set_range(app, frequency, 1, 7, 1);
cui_bridge_set_value(app, frequency, 3);
cui_bridge_set_visual_size(app, frequency, -1, 0);
```

As the column contracts, NumberInput reserves room for the editable draft
by narrowing the step buttons and clipping any immediate C prefix or suffix
inside its own area. Focus, the draft and the active preedit survive a resize
while the field is visible. When the allocation cannot fit the frame border,
the field omits its controls until there is room again. Core retires focus
and the marked preedit, and NumberInput keeps the committed draft. Resizing
emits no Change by itself. Pass a positive retained width for an explicit
size, or zero to restore the automatic width. Settings-managed NumberInput
uses the Settings pane's own layout.

Leave the width at zero to put an auto-width quantity beside a growing
TextView or other growing sibling in a definite retained Row. The Row
reserves the NumberInput's 200 logical pixels or the larger width required
by its named size before laying out its siblings. A resize or a change to
the named size reflows the siblings on that step and preserves the draft.

In a definite retained Column, NumberInput reserves its complete frame
height, including the current named size and scoped line height. A growing
viewport can share the Column with a NumberInput placed before or after it.
Resizing and typing use the usual event path.
[Workspace layout](RESPONSIVE_LAYOUT.md#fill-the-height-between-a-toolbar-and-a-status-bar)

The [Preferences example](../bindings/bridge/examples/form_sizes.c) includes
the full form. Run `bridge_form_sizes_example` and
`bridge_form_sizes_example --narrow` for the headless checks, or
`bridge_form_sizes_example --native FONT_PATH` to open it on a desktop.

Retained C NumberInput uses `cui_bridge_set_control_cursor_v1` for its
field and both step buttons. `CUI_BRIDGE_CURSOR_INHERIT_V1` restores each
part's ordinary cursor. Try **Pointer cursor** in the NumberInput preview.
[Cursor guide](INTERACTION.md#customize-a-control-cursor-in-c)

### Inspect step buttons after layout

After a retained C app completes a step, call
`cui_bridge_numeric_part_bounds(app, number, part, &bounds)` to read the
ordinary NumberInput's step button rectangle in logical pixels. Use part `1`
for Decrement or `2` for Increment. A hidden part returns
`CUI_BRIDGE_INVALID_STATE`. Disabled parts can still have bounds.

Either named Notification slot fits NumberInput to the card and treats a
positive width as a cap. For width, interaction and dismissal behavior,
see the [Reports workspace example](NOTIFICATION_COMPOSITION.md#set-an-export-quantity-in-retained-c).

## Pagination

Pages are one-based, with zero representing an empty result. Current page clamps to `[1,total]` or zero when no pages exist. Buttons support First, Previous, Next and Last, and visible numbered pages. A compact mode shows the current/total count. Boundaries and the current page disable redundant activation.

The original `cui_pagination` uses the theme's sizes in a single row. Its allocation-free numbered model emits endpoints, a radius-two neighborhood and ellipses, filling single omitted pages. The reusable `cui_pagination_items` model supports radius zero through three and at most eleven items. All controls retain the application's `size_t page` and use the ordinary pointer, keyboard and accessibility button routing.

Set `.visible_pages = 10` in `cui_pagination_options` to show ten numbered buttons, including the first and last pages. The contiguous middle window shifts near each end so it can use the whole budget. Positive budgets clamp to 5 through 32, and up to two extra ellipses label the gaps. Zero selects the existing radius-two window. Use `cui_pagination_visible_items` with `CUI_PAGINATION_MAX_ITEMS` caller slots when painting a custom view. The window arithmetic supports totals through `SIZE_MAX`.

Set `.icon_only = true` to show just Previous and Next with SVG chevrons. Both buttons keep their accessible labels and boundary disabling. This takes priority over `.compact`, the numbered budget and `.navigation`. Set `.navigation = CUI_PAGINATION_NAV_CHEVRONS` to keep the visible Previous and Next labels and add inline chevrons. This layout omits the separate First and Last controls and works with both numbered and counter layouts. The gallery offers **Page counter**, **Numbered pages**, **Arrows only** and **Numbered with chevrons**.

Use `cui_pagination_ex` with `cui_pagination_options` for the shared XS through 9XL sizing and single-line labels. BASE and MD are equivalent. INHERIT uses theme metrics. A positive `available_width` wraps between whole items in navigation order. Supply the current container's inner width in logical pixels each frame. Zero keeps one row. An item wider than the available width keeps its natural width, so provide a sufficiently wide or horizontally scrollable parent for extreme sizes and long page counts. The counter aligns with the controls in its row.

Retained C can [fit the pager to its pane](BRIDGE_COMPONENTS.md#fit-the-pager-to-the-current-pane)
and wrap at the current allocation on a resize.

The extended styled pager uses the theme’s Ghost Button paint for actionable controls and an outline for the current page. Hover, press, keyboard focus, disabled controls and an open jump menu follow the same Button palette. These states keep the item bounds fixed. Enabled navigation controls request the pointer cursor from the host. To customize a navigation cursor in immediate C, call `cui_set_cursor` after submitting the pager. For example, `cui_set_cursor(ui, cui_numeric_part_id(id, 3), CUI_CURSOR_HELP)` targets Next. `cui_pagination` and `cui_pagination_events` retain their original paint.

Use `.custom_size = 52.5f` for an exact logical-pixel control height. Zero uses the supplied named size or the theme. Valid custom heights are 1 through 512, including fractions, with the BASE proportions for text, icon, padding and gap. The custom height is independent of theme density. Icon-only arrows and interactive ellipses are square. Wrapping uses the resulting natural item sizes. Invalid height or design size omits the pager without normalizing the page or dispatching a change. Base-only layouts ignore this visual option. The gallery offers **Custom height** from 20 to 160 px and restores the selected named size when cleared.

```c
#include <cui/cui_numeric.h>

/* Call in a frame. The application retains page and loads data on a true result. */
bool draw_results_pages(cui_context *ui, cui_id id, const cui_theme *theme,
                        size_t *page, size_t total, float content_width) {
    return cui_pagination_ex(ui, id, theme, page, total,
        (cui_pagination_options){.compact = true, .design_size = CUI_DESIGN_BASE,
                                 .available_width = content_width});
}
```

Use `cui_pagination_events_ex` for the synchronous aggregate change observer and `cui_base_pagination_ex` for the Base behavior in custom layouts. Numbered actions use the window computed from the normalized entry page and the options supplied in that submission.

### Share the surrounding typography

Extended styled Pagination and retained C Pagination inherit the enclosing
box's face, weight, tracking and line height for visible navigation labels,
page numbers and the counter. `CUI_DESIGN_INHERIT` also uses the scoped font
size. A named or custom size supplies its own font size. The pager measures
the styled font before wrapping whole items at `available_width`, and keeps
the text centered in each row. Theme colors still communicate button states.

```c
#include <cui/cui_numeric.h>

bool draw_review_pager(cui_context *ui, cui_id scope_id, cui_id pager_id,
                       const cui_theme *theme, unsigned mono_family, size_t *page,
                       size_t total, float width) {
    cui_begin_box(ui, scope_id, (cui_box){.width = width, .fixed_width = true});
    cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
        .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                  CUI_TEXT_DEFAULT_LINE_HEIGHT,
        .style = {.family = mono_family, .weight = CUI_TEXT_WEIGHT_SEMIBOLD},
        .line_height = 30,
    });
    bool changed = cui_pagination_ex(ui, pager_id, theme, page, total,
        (cui_pagination_options){.compact = true, .available_width = width});
    cui_end_box(ui);
    return changed;
}
```

Use a registered face ID and the current positive inner width. Without a
custom height, controls grow when needed to fit the line. A custom height
keeps its requested size and caps the text line box. Icon-only controls keep
their sizing rules. In retained C, set the scope on a parent Row or Column
with `cui_bridge_set_text_defaults_v2`. See [Retained C typography](TYPOGRAPHY.md#select-faces-and-formatting-in-retained-c).

### Jump to an omitted page

In Styled numbered mode, pass the current overlay viewport in absolute logical pixels through `.ellipsis_viewport`. The visible ellipses become **Earlier pages** and **Later pages** buttons. Each opens a scrolling menu of up to 100 omitted pages nearest the visible window. The pager keeps one menu open at a time and allocates its bounded state on the first open through the context's existing resource budget. The state is collected after omission. Base-only layouts and zero-sized viewports leave ellipses passive.

```c
#include <cui/cui_numeric.h>

bool draw_numbered_results(cui_context *ui, cui_id id, const cui_theme *theme,
                            size_t *page, size_t total, float content_width,
                            cui_rect viewport) {
    return cui_pagination_ex(ui, id, theme, page, total,
        (cui_pagination_options){.visible_pages = 5, .design_size = CUI_DESIGN_BASE,
                                 .available_width = content_width,
                                 .ellipsis_viewport = viewport});
}
```

Opening, scrolling and dismissing the menu leave the page unchanged. Select a row by pointer, touch, keyboard or accessibility activation to commit in that frame. Escape or a pointer press outside dismisses the menu. Focus returns to the ellipsis when it is still present, or to the corresponding Previous or Next control after a jump removes it. Use a stable pager ID across frames. Changing the owner page, total or budget closes the existing menu and rejects its queued row actions. The [retained C bridge configuration](BRIDGE_COMPONENTS.md#configure-a-retained-pager-from-c) exposes layout and labels with copied storage. The language bindings expose these options with the existing page-change event. [Python](BINDING_BUILDERS.md#configure-pagination-from-python) · [JS/TS](BINDING_BUILDERS.md#configure-pagination-from-javascript-and-typescript) · [Go](GO_BUILDERS.md#configure-pagination-from-go) · [Rust](RUST_BUILDERS.md#configure-pagination-from-rust).

Jump menu rows follow the surrounding [menu typography](CHOICE.md#share-typography-across-a-nested-menu).
When a scope supplies font metrics, the popup measures its available page
labels in that face and fits the longest measured label up to the viewport
width. An open menu can resize as the scope changes and keeps its active page
and focus.

### Translate the navigation

Pass a `cui_pagination_labels` through `.labels` to name the group, navigation buttons and ellipsis menus in your application's language. Each empty field falls back to its English default. Supply single-line UTF-8 spans and keep both the descriptor and spans valid and unchanged through the call, including its synchronous callback. CUI copies the submitted text and accessible names into the frame. No application strings are held by persistent menu state. Icons keep these accessible names even when no caption is visible. The Base API uses the same labels for group and button semantics in custom layouts. Numbered pages keep their decimal labels.

Set `.tooltip_viewport` to the current absolute logical viewport to show those same labels on hover in either chevron layout. A mouse or pen must move over an enabled arrow. The hint opens after 400 ms and dismisses on leave, a click, a tap, a scroll or keyboard input. It leaves the pager geometry, focus order and page unchanged. The hint uses one context-owned record for the hovered pager and copies its text into the frame. Omission clears the hover state. A zero viewport leaves tooltips off, independently of whether jump menus are on. The retained bridge supplies its viewport for both chevron layouts without adding a wire field.

```c
static const cui_pagination_labels french_pages = {
    .group = CUI_STR("Pages de résultats"),
    .previous = CUI_STR("Précédente"),
    .next = CUI_STR("Suivante"),
    .earlier_pages = CUI_STR("Pages précédentes"),
    .later_pages = CUI_STR("Pages suivantes"),
};

/* Use these options inside the UI frame with the current available space. */
cui_pagination_options options = {
    .design_size = CUI_DESIGN_BASE,
    .available_width = content_width,
    .visible_pages = 5,
    .ellipsis_viewport = viewport,
    .tooltip_viewport = viewport,
    .navigation = CUI_PAGINATION_NAV_CHEVRONS,
    .labels = &french_pages,
};
cui_pagination_ex(ui, id, theme, &page, total, options);
```

## Rating

Rating accepts a controlled floating value, clamps to the configured maximum and quantizes to integer or half steps. The default maximum is five; the bounded renderer caps it at one hundred. Pointer activation selects a star; left/right halves select half/integer values when enabled. Keyboard arrows change by one step and Home/End select zero/maximum. Optional Clear supports both a pointer button and Delete/Backspace. Individual stars use pointer focus with no extra Tab stops; choosing a star returns keyboard focus to the rating group. Disabled and readonly suppress activation; readonly remains identified by semantic details. Full, half and empty indicators use antialiased SVG star masks, tinted by the theme. Half values crop the filled star mask.

Use the styled presenter to set a shared design size, custom colors and a hover
preview. Pass the available content width when drawing in a constrained column.
The preview tints outlines through the hovered mark while the committed fill and
accessible value stay visible. Mouse and pen motion preview. Touch taps select
directly.

```c
/* Application state keeps rating between frames. */
if (cui_rating_present(ui, id, theme, cui_string("Rate your experience"), &rating,
                       (cui_rating_options){.maximum = 5, .width = 280},
                       (cui_rating_presentation){
                           .design_size = CUI_DESIGN_SM,
                           .selection = CUI_RATING_STEP_DOWN_FILLED,
                           .hover_preview = true,
                           .custom_fill = true,
                           .fill = {190, 49, 85, 255}})) {
    save_rating(rating);
}
```

`CUI_RATING_SELECT_VALUE` is the default. With
`CUI_RATING_STEP_DOWN_FILLED`, activating a mark at or below the current rating
selects one step below that mark. From three stars, clicking the third sets
two and clicking the first sets zero. Half steps use the same rule at each
pointer half. Keyboard arrows retain range behavior, and accessibility
activation of a named mark uses its whole value. Choose either the bool result
or `cui_rating_present_events` for side effects. The event callback runs
synchronously after reduction and reports the final change once.

Assistive technology can adjust an enabled, editable Rating through its
numeric slider action. Values are in stars, from zero to the configured
maximum. Set Value clamps to that range and rounds to the nearest permitted
whole or half star. Increment and Decrement move by one configured step.
These actions keep focus in place and bypass the mark activation policy.
The callback and bool result still summarize the final value once per frame.
Retained nodes deliver an ordinary scalar Change through the existing queue.
[Native host setup and supported actions](NATIVE_ACCESSIBILITY.md#rating-value)

The presenter uses the theme's warning color for committed fill, muted for
unfilled outlines, and the fill tint for hover. Each has an explicit color
override. Disabled paint uses muted. Use `outline_icon` and `fill_icon` for
custom SVG masks. A named size also sizes and vertically centers the optional
Clear button beside the marks. Initialize each `cui_icon_state` with `cui_icon_set_data` or
`cui_icon_set_name`, preferably using a square SVG viewport. The presenter
fits each mask into the same square and crops the filled mask from the left
for half values. It uses a separate built-in star fallback if either mask is
missing, empty, or cannot prepare. Keep custom states alive through the last
render and use the Icon collection and teardown rules. The gallery's Hearts
option includes copyable setup. [Icon resource guide](ICON.md)

Use `cui_base_rating_ex` or `cui_base_rating_events_ex` for the selection
policy with custom layout. Existing Rating entry points keep their value
selection and paint defaults. Retained C nodes can opt into the presenter with
`cui_bridge_rating_configure_v1`. Use the shared retained design size and
cursor setters for ordinary or configured Rating. Python, JavaScript,
TypeScript, Go and Rust
expose these same options through their builders with the existing queued
scalar change. Probe for Rating options when loading shared providers.

A definite retained Row reserves the current width of the mark strip and its
optional Clear button before laying out a growing sibling. Set a custom
`width` in the Rating configuration to size the strip. At zero, the number
of marks and the design size determine the width. Clearing the rating keeps
the button in the layout and returns focus to the mark strip.
In a definite retained Column, the strip's height and padding also reserve
room beside a filling viewport, including inside a definite-width Row with
automatic height.
[Retained C setup and resource lifetimes](BRIDGE_COMPONENTS.md#configure-a-retained-rating-from-c) ·
[Runnable feedback forms](BRIDGE_COMPONENTS.md#build-a-feedback-form-with-rating)

## Stepper

Stepper uses a controlled zero-based selected index, bounded to existing items. Each item has title, optional description, explicit pending/active/complete/error status and disabled state. Pointer or Enter/Space activation updates the index. Whole-group disabling suppresses all items. Horizontal and vertical layouts use the same model. Selected semantic details and the visible Current label update in the activation frame. The selected button uses the primary variant; other buttons use the outline variant. Explicit complete/error statuses remain visible on other steps; an inactive active status displays Pending. Status text includes non-color meaning. Empty arrays are supported, and this convenience renderer bounds arrays to one hundred items. Custom icons, connector lines and exact size variants remain pending.

Headless tests cover real routed key/pointer events, controlled replacement, draft rejection and CJK normalization, blur/Enter clamping, disabled/readonly behavior, half-star selection and clearing, page navigation, disabled step activation, all four themes, strict finite parsing and extreme double round trips. Exhaustive small pagination windows and `SIZE_MAX` boundaries test overflow/ordering invariants. New sources compile with strict C11 warnings; existing CTest and instrumented ASan/UBSan tests run before submission. Source/test/distribution registration belongs to the integrator.

Compile `tests/unit/test_numeric.c` with `-DCUI_NUMERIC_BASE_ONLY` to run the same routed-event assertions against base reducers, bare geometry, and no theme/components link. The worker validates this separate executable as well as the styled path, including a Last-then-Previous activation sequence in one frame.

For per-activation requests with application-owned validation, use the additive [controlled Stepper navigation API](STEPPER_NAVIGATION.md). It preserves the legacy mutating reducers and aggregate change observers; the guide provides a compiling owner-validation example.
