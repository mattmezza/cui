# Command

Command is an inline command palette, composed from the real persistent Input,
virtual rows and a Scroll control. Rows fill the list inside its horizontal
insets and any visible scrollbar gutter. An application can host Command in a
Dialog or Overlay. This module follows the pinned GPUI 0.7.1
`component/src/command/{command,item,state}.rs` contracts; it does not supply a
native application Action registry or automatically create a modal dialog.

Retained SDL apps connect the Command search field to the system clipboard.
When the query has focus, the usual copy, cut and paste shortcuts work without
app configuration. [Retained field clipboard](INPUT.md#use-the-clipboard-in-retained-sdl-apps)

```c
char query_buffer[256] = {0};
cui_edit *query = cui_edit_create((cui_edit_config){
    .buffer = query_buffer, .capacity = sizeof(query_buffer)});
cui_command_row workspace[64];
cui_command_state state;
cui_command_init(&state, workspace, 64, query);

cui_command_item settings[] = {
    {.label = cui_string("Profile"), .icon = cui_string("user")},
    {.label = cui_string("Billing"), .disabled = true},
};
cui_command_entry entries[] = {
    {.kind = CUI_COMMAND_ITEM,
     .item = {.label = cui_string("Calendar")}},
    {.kind = CUI_COMMAND_SEPARATOR},
    {.kind = CUI_COMMAND_GROUP, .heading = cui_string("Settings"),
     .items = settings, .item_count = 2},
};
cui_command_options options = cui_command_default();
options.label = cui_string("Commands");
cui_command(ui, id, &theme, &state, entries, 3, options);
```

Initialize once, submit each frame, and destroy the editor after the state is no
longer rendered. Workspace and editor remain application-owned. Model-only use
can initialize with a null editor. The base source links without Core, Theme or
Edit implementations, and allocates nothing.

Entries, strings, keyword arrays and callback users are borrowed until the next
rebuild. Keep them alive through rendering and any direct model operation such
as `cui_command_confirm`. Rebuilding validates the worst-case unfiltered row
capacity before writing; include headings and every supplied separator in that
capacity. The module limits workspace and supplied items to 4096. Bad model or
capacity leaves the existing model unchanged. Measurement must produce finite,
positive outer row heights no greater than one million logical pixels.

Default filtering trims Unicode whitespace, lowercases the full UTF-8 query,
label and keywords using Unicode 17, and matches a substring. For example,
` PRÉF ` finds `Préférences`. In the gallery, try `ACCÈS` to find **Copy path**
via its French keyword. Combining marks and accents are significant.
For fuzzy matching, normalization, full case folding, or locale-specific
search, supply `options.matches`. Custom matchers still receive the original
query bytes after the legacy C `isspace` trim. Query callbacks receive the
raw query in either mode. All matching is allocation-free. Malformed UTF-8
bytes are treated literally at invalid scalar boundaries in the model helper.

Turning off filterable keeps all rows but still reports searchable query
changes. Turning off searchable hides the Input, retains all rows and suppresses
query callbacks, including for a programmatically modified hidden editor.
The built-in rows in the language bindings use the same matcher as their C
provider. The Unicode behavior requires a provider built from the updated source.
Python, JavaScript, TypeScript, Go and Rust can register typed change and
confirmation handlers on the palette. Retained C and all five bindings can
read the same typed records with manual polling.
[Python Reports palette](BRIDGE_VALUE_NOTIFICATIONS.md#handle-command-events-in-python) ·
[JavaScript and TypeScript Reports palettes](BRIDGE_VALUE_NOTIFICATIONS.md#handle-command-events-in-javascript-and-typescript) ·
[Go and Rust Reports palettes](BRIDGE_VALUE_NOTIFICATIONS.md#handle-command-events-in-go-and-rust)

Original indices survive filtering: all ungrouped items use section zero in
input order. Groups use their group ordinal, offset by one when any ungrouped
item exists. Empty groups hide their headings. Leading, trailing and repeated
separators are omitted. Disabled items remain visible and count as matches,
but cannot be selected or confirmed.

Multiple palettes can share a view. Give each its own state and stable ID.
Their layouts, row hit targets and emitted confirmations remain independent.
The public Input, list and Item row ID helpers keep their existing identities.

Plain Up/Down wrap through enabled items. In the focused search field,
Command+Up/Down jumps to the query edges, and adding Shift extends selection.
Enter invokes the selected action first,
then the confirmation callback, including for items with no action. Pointer
entry changes the highlight without scrolling; a click confirms. Row pointer
capture is exercised across separate press, movement and release frames.
Keyboard changes request nearest scrolling; a model reinstall preserves an
eligible original path and does not move the viewport. Explicitly cleared
selection remains cleared until navigation or a query change. A changed query
resets to the first enabled result and calls selection before query. Callbacks
run synchronously after the model update; callers may inspect state, but must
not destroy the UI/editor/state or invalidate borrowed model storage while a
render call is in progress. A hosted action can
[retire its owner](#retire-an-action-owner) before CUI delivers confirmation.

`action` and `binding` share an `action_user`; the host resolves a live binding
for the same executable action. The default row draws its resolved hint using
Kbd. A binding takes precedence over a checked mark. Custom content owns its
keybinding presentation, and checked custom items still receive the source's
trailing check. Application scope/keymap registration and platform-specific
Action dispatch remain host responsibilities.

### Expose the highlighted result

The completed semantic snapshot marks the current submitted result
`selected` after Command handles the frame's input and synchronous callbacks.
When the palette owns keyboard focus, the current visible result is also the
active option. CUI keeps keyboard focus in the search field or on the
quick-action Group. Enter still activates through the usual Command handler.
Cleared highlights and results outside the submitted window leave all current
options unselected. A requested reveal publishes the active option once the
row is visible.

The searchable WASM demo puts `aria-activedescendant` on the focused input
and exposes selection separately through `aria-selected`. The transient
browser input continues to accept typing and composition. Native Linux
AccessKit supplies the active option and selected state to AT-SPI. Custom
hosts can read the relation with the Core snapshot accessor. With focused
text storage enabled, Linux AT-SPI reads and edits the plain search query
through the same editor queue as Input. The usual query and selection
notifications reflect filtering. Activating a result takes a separate action.
[Core semantics](ACCESSIBILITY.md#active-options) · [Native accessibility guide](NATIVE_ACCESSIBILITY.md#command-result-selection)

### Reveal a result without changing the highlight

A C host can queue `CUI_ACCESSIBILITY_SCROLL_INTO_VIEW` for an enabled result
in the completed snapshot, including one partly clipped at the viewport edge.
The default placement reveals it with the smallest movement. This works with
fixed or growing widths and with hidden scrollbars. The query, keyboard focus,
highlight and command handler stay independent of the scroll. Real pointer
motion onto a different visible result still moves the highlight. Scrolling
rows beneath a stationary pointer leaves it in place.

Linux AT-SPI supports the same action. To reveal an item outside the
submitted window, use Command's keyboard navigation or deliberately set its
highlight and request reveal. [Core action contract](ACCESSIBILITY_ACTIONS.md#scroll-into-view)

## Connect a palette to your app's actions

Use `cui_command_with_actions_v1` with `cui/cui_command_events.h` if the
same action is available from several places, such as a toolbar, a keyboard
shortcut and a Command row. Define a stable `cui_id` for that action. The
original section and row still identify the item for confirmation observers.

```c
enum { OPEN_FILE = 1 };

static cui_id identify(void *user, cui_command_index path,
                       const cui_command_item *item) {
    (void)user;
    (void)item;
    return path.section == 0 && path.row == 0 ? OPEN_FILE : 0;
}

static void enqueue(void *user, const cui_command_host_activation_v1 *event) {
    if (event->action == OPEN_FILE)
        ++*(unsigned *)user;
}

/* In the frame function, using app-owned rows and a retained query editor:
const cui_command_action_host_v1 actions = {
    .identify = identify, .dispatch = enqueue, .user = &pending_open,
    .bindings = {lookup_keymap, &app_keymap},
};
cui_command_with_actions_v1(ui, id, &theme, &state, entries, count,
    options, (cui_command_event_handler){0}, &actions);
*/
```

The example maps the first row of a fixed model. If an item can move, map its
descriptor to an app-owned ID that moves with it. Give the palette the same
[lookup used by the app's keymap](KBD.md#display-a-configurable-binding).
Default rows ask for a binding in the palette's focus scope first, then the
global scope. The search field ID is the focus target in searchable mode. The
palette ID is the target with search disabled. A custom row supplies its own
hint. Set `mac_symbols` for the app's chosen symbol convention.

Process `pending_open` after frame completion. Copy the entire activation by
value if work needs the input evidence or confirmed path. The dispatcher
runs synchronously before confirmation observers, so use one route to enqueue
each effect. Keep caller-owned keymap storage live through each lookup and
submission. For work that can outlive a window or workspace, associate a
generation with the queued record and discard it if the owner has changed.
The application owns keymap registration, the work queue and any resources
the action uses. Base-only owners can call `cui_command_confirm_with_actions_v1`
to get the same dispatch order with programmatic metadata.

The WASM preview uses a scoped shortcut in the Dialog and the global fallback
inline. Activating **Open file** queues the same demo operation as the app's
shortcut. It displays the completed action after the current frame.
[Hosted dispatch contract](COMMAND_EVENTS.md#hosted-action-dispatch)

### Retire an action owner

Use the optional owner predicate in `cui_command_with_actions_v2` when an
action can close or replace its workspace. Keep the token and callback
storage live through submission. Mark the owner retired during dispatch.
When the predicate detects retirement after the action, CUI skips both
confirmation callbacks. Apply the requested close after Command returns.
Use a new owner token or generation when the workspace opens again.

<!-- command-owner-example-begin -->
```c
#include <cui/cui_command_events.h>

enum { CLOSE_WORKSPACE = 1 };

typedef struct {
    bool close_requested;
} workspace_actions;

static bool workspace_is_current(void *user) {
    const workspace_actions *workspace = user;
    return !workspace->close_requested;
}

static cui_id workspace_action(void *user, cui_command_index path,
                               const cui_command_item *item) {
    (void)user;
    (void)item;
    return path.section == 0 && path.row == 0 ? CLOSE_WORKSPACE : 0;
}

static void dispatch_workspace_action(void *user, const cui_command_host_activation_v1 *event) {
    workspace_actions *workspace = user;
    if (event->action == CLOSE_WORKSPACE)
        workspace->close_requested = true;
}

/* Call inside the Dialog. When true, request close in the caller. */
bool draw_workspace_actions(cui_context *ui, cui_id id, const cui_theme *theme,
                             cui_command_state *state, cui_command_options options,
                             workspace_actions *workspace) {
    static const cui_command_entry entries[] = {
        {.kind = CUI_COMMAND_ITEM, .item = {.label = CUI_STR("Close workspace")}},
    };
    const cui_command_action_host_v2 host = {
        .actions = {.identify = workspace_action, .dispatch = dispatch_workspace_action,
                    .user = workspace},
        .owner_is_current = workspace_is_current,
    };
    options.width = -1;
    cui_command_with_actions_v2(ui, id, theme, state, entries, 1, options,
                                (cui_command_event_handler){0}, &host);
    return workspace->close_requested;
}
```
<!-- command-owner-example-end -->

In the gallery, enable **Dialog palette**, search for **Close palette session**
and confirm it. The action closes the Dialog and the preview reports that the
session closed. Other actions in a newly opened session confirm normally.
See [timing and result rules](COMMAND_EVENTS.md#guard-confirmation-with-owner-lifetime).

## Size and layout

Default list maximum is 300 logical pixels. Frame uses popover colors, a
one-pixel border and radius_lg; bordered=false removes that frame. List inset is
4, default rows use horizontal8/vertical6 padding and font14/line20; headings
use font12/line16, and separators occupy9. Theme density scales those metrics.
The default width is 380 logical pixels. Set `options.width = -1` to fill
the available parent width, for example inside a Dialog body. The search field,
list, and row hit bounds follow the current layout on the opening frame and
while resizing. A theme with `CUI_SCROLLBAR_HIDDEN` lets rows use the gutter
space as well.

Built-in labels use a clipped single line. For custom wrapping or variable
heights, supply `measure` and `content` callbacks. The measure callback receives
the available row width and font size and returns the complete outer height.
Inside an unclipped column whose width can be resolved during submission, a
growing palette measures against the current width on opening and resizing.
Examples include a fixed-width Dialog body, a percentage pane in a row with no
gap, and a [grow column whose width cap fits](RESPONSIVE_LAYOUT.md). The
scrollbar gutter and list insets still apply. When a short viewport narrows the
scrollbar track, the custom row keeps its measured width by reserving the gutter
at `max_height`. The viewport still fits its content up to that maximum. A hidden
scrollbar reserves no space. Custom headers may extend wider than the list within
the palette's clip.

When a parent still needs to resolve the width, such as a row with growing
siblings or percentage-width children separated by gaps, Command starts with
its scaled default width and then uses the last allocation. The row width
follows layout and a follow-up frame updates custom heights. A pane that
collapses to zero width measures its rows with zero available space after
that follow-up. A stable pane stops requesting layout frames even if its
insets or scrollbar extend beyond the clip. Measurement callbacks should
accept zero width and return a positive outer height. If padding consumes
the entire width of a definite column, Command passes zero on the current
frame and measures again immediately when space returns.

The same rules apply in the named Body of a composed Dialog. When a positive
palette width is explicit or resolves from a known column, custom measurement
receives zero on the current frame if the scrollbar and insets leave no room
for rows. Widening it restores the result bounds. Resizing alone emits neither
selection nor confirmation.

### Inherit size and foreground from the containing box

Set `cui_set_text_defaults_v2` on an ancestor to share font family, weight,
italic, monospace, letter spacing, size, line height and foreground.
Command sizes its search field, result rows and group headings during
submission. The search caret, selection and hit tests use the same font
as the painted query and placeholder. Larger type also expands the empty
viewport up to `max_height`. A positive line height applies to headings and
results. Set it to zero for the font provider's natural line height. With only
a size override, the original proportions still apply.

The scoped foreground applies to query text and ordinary result labels.
Selected and disabled results, headings, placeholders, empty messages, icons
and keycaps keep their theme colors. Spacing, icons and scrollbar dimensions
keep their theme density. A custom row's measure callback receives the
resolved font size and returns the full row height. Its content callback can
read `cui_get_text_defaults_v2` to use the same family and style.

<!-- command-text-defaults-example-begin -->
```c
#include <cui/cui_command.h>

bool draw_large_palette(cui_context *ui, cui_id palette_id, const cui_theme *theme,
                        cui_command_state *state, const cui_command_entry *items,
                        size_t count, uint32_t family) {
    cui_begin_box(ui, 0, (cui_box){.width = -1});
    bool styled = cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
        .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT |
                  CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT,
        .font_size = 24, .line_height = 36,
        .style = {.family = family, .weight = CUI_TEXT_WEIGHT_SEMIBOLD}
    });
    cui_command_options options = cui_command_default();
    options.width = -1;
    bool submitted = styled && cui_command(ui, palette_id, theme, state, items, count, options);
    cui_end_box(ui);
    return submitted;
}
```
<!-- command-text-defaults-example-end -->

Use a family ID registered by your host. Nonzero letter spacing requires
a capable font provider. Use `cui_bridge_set_text_defaults_v2` on a retained C
Row or Column for the same typography. The language builders expose size and
foreground.
[Text defaults guide](TYPOGRAPHY.md#share-defaults-in-a-retained-ui)

### Style the palette's text roles separately

Use **Custom typography** in the gallery to compare the search field, result
titles, group headings and empty message. Each role inherits the enclosing
box's typography and can override individual fields. The search caret and
hit testing use the Search style. Results and group headings use the chosen
metrics for their row heights and ellipsis. A styled built-in empty message
can wrap within the current content width and grow the viewport up to
`max_height`. Unresolved grow widths use the last measured allocation.

<!-- command-typography-example-begin -->
```c
#include <cui/cui_command_events.h>

bool draw_styled_palette(cui_context *ui, cui_id id, const cui_theme *theme,
                         cui_command_state *state, const cui_command_entry *items,
                         size_t count, uint32_t serif_family) {
    const uint32_t metrics = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT;
    const cui_command_surfaces_v3 style = {.typography.parts = {
        [CUI_COMMAND_TEXT_SEARCH_V1] = {
            .fields = metrics, .font_size = 18, .line_height = 29},
        [CUI_COMMAND_TEXT_RESULT_V1] = {
            .fields = metrics | CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT,
            .font_size = 24, .line_height = 36,
            .style = {.family = serif_family, .weight = CUI_TEXT_WEIGHT_SEMIBOLD}},
        [CUI_COMMAND_TEXT_GROUP_V1] = {
            .fields = metrics | CUI_TEXT_DEFAULT_WEIGHT,
            .font_size = 15, .line_height = 24,
            .style = {.weight = CUI_TEXT_WEIGHT_BOLD}},
        [CUI_COMMAND_TEXT_EMPTY_V1] = {
            .fields = metrics | CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_ITALIC,
            .font_size = 18, .line_height = 28,
            .style = {.family = serif_family, .italic = true}},
    }};
    cui_command_options options = cui_command_default();
    options.width = -1;
    cui_command_surface_status_v3 status;
    const cui_command_event_result result = cui_command_with_surfaces_v3(
        ui, id, theme, state, items, count, options, (cui_command_event_handler){0},
        NULL, &style, &status);
    return result.control && !status.rejected_text_parts;
}
```
<!-- command-typography-example-end -->

Use `style.surfaces` to combine typography with borders, backgrounds and
state-specific title paint. A Result tint applies to enabled, unselected
titles. Selected, disabled and placeholder colors follow their existing
policies. Invalid overrides affect only their own role and set its status
bit. CUI copies the four overrides before it invokes application callbacks.
A custom result's height callback receives the resolved Result font size.
Custom slot content and shortcuts use their existing typography.

In retained C, pass the same role's fields as a copied
`cui_bridge_text_defaults_v2` record:

```c
const cui_bridge_text_defaults_v2 result_type = {
    .struct_size = sizeof result_type,
    .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
    .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
    .font_size = 24, .line_height = 36,
};
cui_bridge_status status = cui_bridge_command_set_typography_v1(
    app, palette, CUI_BRIDGE_COMMAND_TYPOGRAPHY_RESULT_V1, &result_type);
```

Pass NULL to restore that role's inheritance on the next step. The language
builders continue to offer shared box defaults.

### Fit long result labels and headings

The default palette fits single-line result labels and group headings at
their final width in the current frame. The label gets the space left by
its icon and keyboard hint or checkmark. When it runs out of space, the
displayed text ends with an ellipsis at a grapheme boundary. Search and
accessibility use the full result name. Custom row content and labels
containing line breaks keep their existing rendering.

The fitted title and ellipsis share a baseline centered in the scoped line
height. A gradient across the title covers the full line height, including
the space above and below the face's natural line.

Enable **Large serif text** in the gallery and search for `clipboard`.
The result fits at desktop widths and shortens as the palette narrows.

## Style the frame and results

Pick **Surface style** in the gallery to see a tinted frame, gradient result
titles, a selected-row fill, borders and a shadow. The frame, Search bar and action rows anchor
their fills to their own bounds. Use the same part style for solid fills,
physical border widths and individual corners. Fields with a presence bit
accept explicit zero values. A custom frame border reserves its four edges as
insets. Search and result borders paint inside their existing boxes. Headings
and separators keep their ordinary appearance.

Use a Draw V2 frame with backgrounds enabled for brushes. The Search bar
chooses its disabled, focused or normal phase. A phase with no usable brush
uses the scalar paint, with theme accent for the highlighted result. Solid
styles also work in Draw V1. Pass existing typed observers or a hosted action
descriptor to the same entry point. The optional status reports invalid scalar
styles by part and rejected brushes by phase when Draw V2 backgrounds are
enabled. [Draw V2 guide](CORE_DRAW_V2.md)

<!-- command-surface-example-begin -->
```c
#include <cui/cui_command_events.h>

bool draw_tinted_palette(cui_context *ui, cui_id id, const cui_theme *theme,
                         cui_command_state *state, const cui_command_entry *items,
                         size_t count) {
    cui_background frame, search, selected;
    const cui_color tint = {67, 144, 230, 255};
    const cui_color edge = cui_color_mix_oklab(theme->border, tint, .55f);
    const cui_corner_radii corners = {14, 14, 10, 10};
    if (!cui_background_make_linear(
            CUI_BACKGROUND_CSS, CUI_BACKGROUND_OKLAB, 115,
            (cui_background_stop){cui_background_color_from_srgba8(theme->popover), 0},
            (cui_background_stop){cui_background_color_from_srgba8(
                                      cui_color_mix_oklab(theme->popover, tint, .24f)), 1},
            &frame) ||
        !cui_background_make_linear(
            CUI_BACKGROUND_CSS, CUI_BACKGROUND_OKLAB, 90,
            (cui_background_stop){cui_background_color_from_srgba8(theme->popover), 0},
            (cui_background_stop){cui_background_color_from_srgba8(
                                      cui_color_mix_oklab(theme->popover, tint, .32f)), 1},
            &search) ||
        !cui_background_make_linear(
            CUI_BACKGROUND_CSS, CUI_BACKGROUND_OKLAB, 90,
            (cui_background_stop){cui_background_color_from_srgba8(theme->accent), 0},
            (cui_background_stop){cui_background_color_from_srgba8(
                                      cui_color_mix_oklab(theme->accent, tint, .4f)), 1},
            &selected))
        return false;
    const cui_command_surfaces_v1 surfaces = {
        .frame = {.fields = CUI_COMMAND_STYLE_BORDER_V1 | CUI_COMMAND_STYLE_CORNERS_V1,
                  .border = edge,
                  .border_widths = {2, 4, 2, 2},
                  .corners = corners},
        .search = {.fields = CUI_COMMAND_STYLE_BORDER_V1 | CUI_COMMAND_STYLE_CORNERS_V1,
                   .border = edge,
                   .border_widths = {.bottom = 2},
                   .corners = {11, 10, 0, 0}},
        .result = {.fields = CUI_COMMAND_STYLE_CORNERS_V1, .corners = {6, 6, 6, 6}},
        .backgrounds = {.frame = &frame, .result_selected = &selected},
        .search_normal = &search,
        .search_focused = &search};
    const cui_color title_tint =
        theme->dark ? (cui_color){142, 207, 255, 255} : (cui_color){29, 74, 157, 255};
    const cui_text_gradient_stop stops[] = {
        {0, theme->popover_foreground},
        {1, cui_color_mix_oklab(theme->popover_foreground, title_tint, .85f)}};
    const cui_text_paint title = {
        .kind = CUI_TEXT_PAINT_LINEAR, .x1 = 1, .stops = stops, .stop_count = 2};
    const cui_command_surfaces_v2 style = {.surfaces = surfaces, .result_text = &title};
    cui_command_options options = cui_command_default();
    cui_command_event_result result = cui_command_with_surfaces_v2(
        ui, id, theme, state, items, count, options, (cui_command_event_handler){0},
        NULL, &style, NULL);
    if (!result.control)
        return false;
    return cui_element_set_shadow_preset(ui, id, CUI_SHADOW_MD, corners);
}
```
<!-- command-surface-example-end -->

### Set the result title paint by state

Set `result_text`, `result_selected_text` or `result_disabled_text` to a
solid or linear `cui_text_paint`. Disabled takes precedence over selected.
Leaving a paint unset keeps the foreground for that state. Linear paint
requires a supporting renderer. The visible prefix and ellipsis share the
same axis, and assistive technology still receives the full result title.
Titles with explicit line breaks and custom result content use their existing
paint paths. The palette copies the paint and stops before running callbacks.

In retained C, pass a `cui_bridge_text_gradient_v1` to
`cui_bridge_command_set_result_text_gradient_v1` with
`CUI_BRIDGE_COMMAND_TEXT_NORMAL_V1`, `CUI_BRIDGE_COMMAND_TEXT_SELECTED_V1` or
`CUI_BRIDGE_COMMAND_TEXT_DISABLED_V1`. Changes apply on the next step.

```c
const cui_bridge_text_gradient_v1 title = {
    .struct_size = sizeof title,
    .schema_version = CUI_BRIDGE_TEXT_GRADIENT_V1,
    .stop_count = 2,
    .x1 = 1,
    .stops = {{0, 0x24385bff}, {1, 0x1d4a9dff}},
};
cui_bridge_status status = cui_bridge_command_set_result_text_gradient_v1(
    app, palette, CUI_BRIDGE_COMMAND_TEXT_NORMAL_V1, &title);
```

The bridge owns a copy. Pass NULL for that phase to restore its ordinary
foreground. Dedicated language builder methods remain open.
[Gradient text](TEXT_GRADIENT.md)

### Style retained frame and row surfaces

In retained C, `cui_bridge_command_set_background_v1` copies one brush
onto the Command frame or an individual action Item. For example, call
`cui_bridge_command_set_background_v1(app, item, CUI_STATE_BACKGROUND_SELECTED, &selected)`
before the next step. Pass NULL to restore that phase's theme fill. A style
set on a grouped Item stays with that Item when the query hides it. The
ROOT and MAIN [shadow roles](BRIDGE_PART_SHADOWS.md) target the Command
frame and each action Item's submitted row. Use `CUI_BRIDGE_SHADOW_SEARCH`
on the Command handle to set a separate shadow on the search bar. Query
the role and use matching C headers and runtime. Its copied shadow survives
hiding the bar and can be reset independently.

Use `cui_bridge_command_set_part_style_v1` for copied scalar styles on the
frame, Search bar, or every action row. An individual Item can override the
result fields it specifies, including explicit zero. Call
`cui_bridge_command_set_search_background_v1` for phase-specific Search
brushes. A hidden Search bar keeps its retained settings for its next
submission. For immediate C use `cui_command_search_surface_id` to target the
submitted bar with Core box shadows. Keyboard and text input still target
`cui_command_input_id`. The language builders omit these C styling setters.

## Put a palette beside a flexible panel

Pass the current available width and both pane declarations to
`cui_responsive_panes`. A growing Command measures its custom result rows at
the width allocated for that frame. The details panel stacks below the palette
when the combined minima and gap exceed the available space. Use the same
palette state and IDs at each size. Pick **Details panel** in the gallery to
try it with a result that changes height.

<!-- command-panes-example-begin -->
```c
#include <cui/cui_command.h>
#include <cui/cui_responsive_panes.h>

typedef struct {
    const cui_theme *theme;
    cui_command_state *state;
    const cui_command_entry *entries;
    size_t count;
} command_workspace;

static void draw_results(cui_context *ui, float width, void *user) {
    (void)width;
    command_workspace *work = user;
    cui_command_options options = cui_command_default();
    options.width = -1;
    (void)cui_command(ui, cui_id_from(ui, "palette"), work->theme, work->state,
                      work->entries, work->count, options);
}

static void draw_details(cui_context *ui, float width, void *user) {
    (void)width;
    const command_workspace *work = user;
    cui_begin_box(ui, 0, (cui_box){.width = -1, .padding = 12,
                                  .background = work->theme->muted_background});
    cui_text(ui, cui_string("Workspace details"), work->theme->font_size, work->theme->text);
    cui_end_box(ui);
}

bool draw_command_workspace(cui_context *ui, float available_width, command_workspace *work) {
    const cui_responsive_pane panes[] = {
        {cui_id_from(ui, "results-pane"), {235, 1}, draw_results, work},
        {cui_id_from(ui, "details-pane"), {156, 0}, draw_details, work},
    };
    return cui_responsive_panes(ui, cui_id_from(ui, "workspace"), available_width,
                                12, panes, 2);
}
```
<!-- command-panes-example-end -->

Use the [responsive panes contract](RESPONSIVE_LAYOUT.md#compose-fixed-and-flexible-panes)
to nest this workspace or supply its width from a window resize callback.

Command fits an intrinsically sized composed Dialog when its width is fixed
or resolves from the dialog's content column. Fixed result widths in that
case also keep the row paint and hit targets within the list insets.

When heights change, the virtual
list keeps a previously fully visible selection in view. Scrolling the
selection out of view leaves the viewport under the user's control, subject
to the usual content bounds. Reflow emits no new selection callback. Keep
measurement consistent with the content callback. Every flattened row is measured each submission; only visible
rows invoke content and submit semantic/paint nodes. This has bounded O(n)
measurement and avoids drawing all offscreen children, but does not reproduce
GPUI's typography/action-binding row measurement cache.

Header/footer/empty callbacks receive current state and render arbitrary CUI
content. Loading shows the actual Icon spinner beside Input and suppresses the
empty slot. Placeholder, empty message and accessible label can be supplied by
the application for localization. ListBox/Option semantics expose selection,
disabled state and busy status. Quick-action mode focuses the Command frame;
searchable mode focuses the actual Input. Row options have no Tab stop, while
application-provided child controls retain their own semantics.

For Dialog composition set `cui_surface_options.no_escape_dismiss=true`.
Command consumes the first Escape when a searchable query is nonempty. Empty
query Escape calls `on_cancel` and remains unconsumed; let that callback request
`cui_surface_request_close(ui, surface, CUI_SURFACE_CANCELLED)`. The next surface
submission applies the decision policy, removes the modal and restores trigger
focus. Do not immediately destroy/close the host from an action callback. The
headless suite exercises this actual Surface composition, including the two
Escape presses and focus restoration.

Link the base and component sources into normal CUI. Styled implementation
uses Components/Input, Edit, Scroll, Icon and Content/Kbd. Tests additionally
use Surface/Overlay for modal composition. A base-only test defines
`CUI_COMMAND_BASE_ONLY` and links `src/base/cui_command.c` plus math only.

## Group a retained C command palette

Create a Command under a sized parent such as a window column. Add top-level
actions directly to the Command. To display a heading, put the actions under a
group. The group key is its initial heading. Use `cui_bridge_set_text` on the
group to set a different heading.

```c
cui_bridge_node reports, export;
cui_bridge_command_group_create_v1(app, command, "Reports", &reports);
cui_bridge_node_create(app, reports, CUI_BRIDGE_ITEM, "export", &export);
cui_bridge_set_text(app, export, "Export monthly report");
cui_bridge_set_detail_text(app, export, "CSV spreadsheet");
cui_bridge_set_visual_size(app, command, -1, 300);
```

A width of `-1` fills the available parent width for the search field and
results. Zero keeps the default width. The height limits the list viewport.
This example allows users to find the action by typing “monthly” or “csv”.
Filtering shows a heading only when it has a visible action. Disabling a
group disables its actions. The Command accepts one level of groups, with
64 slots shared by headings and actions.

Poll [typed Command records](BRIDGE_VALUE_NOTIFICATIONS.md#command-query-selection-and-activation)
after step. An activation carries the actual action handle, including after
other groups are added or removed. Headings are passive. Grouping and
fill-width authoring are exposed in retained C. The five language builders
continue to support flat actions and typed records.

The [workspace example](../bindings/bridge/examples/command_workspace.c)
opens a command palette from a Reports workspace, filters a grouped action,
and displays the last action after confirmation. The export result has a
subtitle and a format badge. The palette also has a custom empty state and
a Clear search button. Run the default headless mode with:

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_command_workspace_example
./build/bridge_command_workspace_example
```

With the SDL backend enabled, run the same binary with
`--native /path/to/font.ttf` to interact with the window.

## Dispatch retained actions after the step

Use `cui_bridge_command_item_set_action_v1` on a flat or grouped action Item.
Give the Item the same nonzero ID your application uses to run the action.
Pass a resolved shortcut from the app's keymap if the default row should
display one. For example:

```c
enum { EXPORT_REPORT = 42 };
require(cui_bridge_command_item_set_action_v1(
    app, export, EXPORT_REPORT, CUI_BRIDGE_MOD_CTRL, 0, "e", 1));
```

The setter copies the key span. Update it between steps when the keymap changes.
Use `CUI_BRIDGE_KBD_MAC_SYMBOLS_V1` to display platform symbols. Use zero
modifiers and flags with `NULL, 0` for an action without a hint. Use action
zero with those same empty arguments to clear the association. Custom results
render their own hints. The application registers and handles real shortcut
keys using its keymap.

After a step, enable `CUI_BRIDGE_COLLECTION_COMMAND_ACTION_V2` in
`cui_bridge_poll_collection_notification_v2`. A record with
`CUI_BRIDGE_PAYLOAD_COMMAND_ACTION` contains the Item, palette, input evidence
and action ID captured when the activation was queued. Dispatch using
`record.notification.payload.command_action.action`. The
[C workspace example](../bindings/bridge/examples/command_workspace.c)
uses that ID to handle Export after the step. The ordinary typed Command poll
still gets an Item activation from the same record. Choose one poll path for
each effect. [Retained event contract](COMMAND_EVENTS.md#retained-command)

## Divide retained Command results

Put a visual separator before a direct action or group. The workspace
example places one before the Reports group after creating the group.

```c
cui_bridge_node divider;
require(cui_bridge_command_separator_create_v1(
    app, command, reports, "Reports divider", &divider));
```

Pass `(cui_bridge_node){0}` as the third argument to append. Keep the handle
if you need to remove it with `cui_bridge_node_remove`. Create and remove
separators between steps. Each uses one of the palette's 64 row slots, even
while filtered out. Separators belong between direct entries at the palette
level. The list draws one line between visible entries and omits leading,
trailing and repeated lines. Selection and activation remain on the Items.
Only retained C exposes this factory.

## Choose a quick-action or app-filtered palette in retained C

Use the same Command Items and action IDs for a quick-action list. Hide the
editor and optionally remove the outer frame.

```c
require(cui_bridge_command_set_presentation_v1(
    app, command, CUI_BRIDGE_COMMAND_HIDE_SEARCH_V1 | CUI_BRIDGE_COMMAND_BORDERLESS_V1));
```

In this mode, Up and Down move the highlight and Enter confirms when the
palette has focus. Clicking an Item also confirms it. If the palette has
focus, Escape requests cancellation when capture is enabled. The stored
query stays readable and writable. It does not filter results or emit query
notifications while the editor is hidden.

To keep the editor and provide your own results, use
`CUI_BRIDGE_COMMAND_DISABLE_FILTER_V1`. Every supplied Item can appear
regardless of its label. Read `CUI_BRIDGE_COMMAND_QUERY_V1` from the existing
queue and reconcile your Items after draining the step. The workspace example
uses the application alias `month-end` to add a suggested report action
alongside the pinned actions. Activations use the usual Item and action ID
records. A result refresh preserves the surviving selected Item and routes
input by Item identity even when a row moves. Once enabled, Item identity
also stays stable when the app returns to local filtering.

These settings are independent. Pass zero to restore the bordered palette
with editable search and the built-in matcher. Apply settings on the owner
thread between steps. Reconfiguration does not enqueue a record. Hiding or
restoring the editor moves its palette focus to the new route when eligible.
Independent slot controls keep their focus. Keys queued for the previous
palette route do not activate the new one. The restored search uses the
stored query.

Build and run the [workspace example](../bindings/bridge/examples/command_workspace.c)
in either mode. It runs headlessly by default. Append `--native /path/to/font.ttf`
to open a window.

```sh
cmake --build build --target bridge_command_workspace_example
./build/bridge_command_workspace_example --quick-actions
./build/bridge_command_workspace_example --app-filtered
```

These presentation flags are exposed in retained C. The current Python,
JavaScript, TypeScript, Go and Rust builders keep the default presentation.

## Set the highlight and focus in retained C

Open the dialog and request focus in the same after-step handler. The next
composition moves focus to the search field, or to the palette itself in
quick-action mode. When an app-filtered search produces a suggested action,
create or update its Item and request its highlight.

```c
/* After the opener's activation. */
require(cui_bridge_set_open(app, dialog, 1));
require(cui_bridge_command_request_focus_v1(app, command));

/* After adding a suggested Item, using its current handle. */
require(cui_bridge_command_set_highlight_v1(app, command, suggestion));
```

Highlight requests run after query reconciliation on the next enabled,
non-inert submission. The last valid request on each palette wins. An empty
handle clears the highlight. A removed, disabled or filtered-out Item also
clears it. For an eligible Item the list scrolls to reveal it. A routed row
activation gets to use the current viewport before the reveal. A stationary
pointer leaves the requested highlight alone until the next pointer move.
Read `cui_bridge_get_selected` after the step. The highlight operation itself
queues no record. Query changes and ordinary user interactions keep their
existing notices. Enter confirms the current highlight through the normal
activation queue.

Focus requests run after input and layout on the next composed step. The last
valid request across the app wins. An omitted, fully clipped, disabled or
modal-blocked target leaves focus to the existing rules, and the request
expires. Input from that step follows its original routing. Call both
functions on the owner thread between steps.

The [Reports workspace](../bindings/bridge/examples/command_workspace.c)
requests focus when the palette opens. Its `--app-filtered` mode highlights
the result for `month-end` and confirms it with Enter. These setters are
available in retained C. Language builders keep their existing interaction
APIs.

## Compose header, footer and empty content in retained C

Create a Column with `cui_bridge_command_slot_create_v1` for each role you
need. Add ordinary nodes to the Column. Header appears before search and
results. Footer appears after results. Empty replaces “No results found”
inside the bounded result viewport.

```c
cui_bridge_node footer, clear_search;
require(cui_bridge_command_slot_create_v1(
    app, command, CUI_BRIDGE_COMMAND_FOOTER_V1, "Search tools", &footer));
require(cui_bridge_node_create(
    app, footer, CUI_BRIDGE_BUTTON, "Clear search", &clear_search));
require(cui_bridge_set_text(app, clear_search, "Clear search"));
```

The workspace example handles the button's own activation after step and
clears the query with `cui_bridge_set_text`. Slot controls participate in Tab
navigation. Command's list keys are reserved for the search field or palette
while a slot exists, so an Input in Header keeps its own editing keys. A
disabled palette disables interaction throughout its slots.

Call `cui_bridge_command_set_loading_v1(app, command, 1)` while the app
fetches results. The search field shows a spinner and the palette and list
expose busy semantics. Empty is hidden during loading. Existing results
remain selectable. Call again with `0` when the app finishes the work.
Both setters and slot lifecycle operations run on the owner thread between
steps. They queue no interactions themselves.

Create one Column per role. A confirmation Dialog in a slot keeps its own
opener and Close notification when dismissed directly. Dismissing an
enclosing retained surface retires the confirmation silently and restores
focus to the enclosing surface's eligible opener. Reopen the confirmation
explicitly when needed. Remove a Column to restore the default for that
role. Removing a palette frees all slots and descendants. Slot nodes count
toward bridge capacity, independently of the 64 action and group slots.
Python, JavaScript, TypeScript, Go and Rust still use the existing flat
authoring path.

### Fit a document inside a slot

The [Reports workspace](../bindings/bridge/examples/command_workspace.c)
uses a growing TextView for its empty results. Use the same arrangement in
Header or Footer for instructions that wrap with the palette.

```c
cui_bridge_node empty, advice;
require(cui_bridge_command_slot_create_v1(
    app, command, CUI_BRIDGE_COMMAND_EMPTY_V1, "Empty results", &empty));
require(cui_bridge_node_create(app, empty, CUI_BRIDGE_TEXT_VIEW, "Search suggestions", &advice));
require(cui_bridge_set_text(app, advice, "Try searching for reports or preferences."));
require(cui_bridge_set_visual_size(app, advice, -1, 58));
```

A definite palette measures a growing direct child in Header or Footer
within the frame padding. Empty uses the result viewport after its scrollbar
gutter and insets. A fitting Empty label keeps its centered position. To
fit the palette beside a fixed-width pane, put them in a definite Row and
set the Command width to `-1` with `cui_bridge_set_visual_size`. Its slots
receive the current width on the same step. Fitting siblings such as a
Toolbar with passive labels and ordinary actions can also reserve their
width before a Command wraps its slots. If a sibling's intrinsic width is
unavailable before submission, the palette reads its completed width on a
follow-up frame and applies it to Header, Footer and Empty. Each later width
change can request another follow-up. Slot focus and input ownership stay with
the existing controls. A definite pane width keeps the resize in one frame.
[Retained Row layout](RESPONSIVE_LAYOUT.md#fill-the-remaining-width-beside-a-fixed-pane)

### Stack palette controls at narrow widths

In retained C, give Header, Footer or Empty a responsive pane policy.
Put one Column or Row under the slot for each pane. You can also apply the
policy to a Row or Column directly inside the slot. The palette's resolved
inner width drives the breakpoint, including the scrollbar gutter in Empty.

```c
#include "cui/cui_bridge.h"

cui_bridge_status fit_search_tools(cui_bridge_app *app, cui_bridge_node footer,
                                   cui_bridge_node tip, cui_bridge_node actions) {
    cui_bridge_status status = cui_bridge_set_gap(app, footer, 12);
    if (status != CUI_BRIDGE_OK)
        return status;
    const cui_bridge_responsive_pane_v1 panes[] = {
        {.pane = tip, .minimum = 200, .grow = 1},
        {.pane = actions, .minimum = 120},
    };
    return cui_bridge_set_responsive_panes_v1(app, footer, panes, 2);
}
```

With this policy, the panes sit beside each other at 332 logical units of
inner width and stack below that. Children keep their focus and ordinary
events as the layout changes. Put longer guidance in a wrapping Label, or
use a TextView with width `-1` for a scrollable document.

For an Empty layout with multiple controls, set a positive Empty height
with `cui_bridge_set_visual_size(app, empty, 0, 116)` or the height your
stacked content needs. The Command reserves this height plus insets when no
results are visible, up to its configured maximum result height. The slot
uses the default Empty viewport when its height is zero.

The [Reports workspace](../bindings/bridge/examples/command_workspace.c)
uses a wrapping search tip beside Clear search. Build it with
`cmake --build build --target bridge_command_workspace_example` and run
`./build/bridge_command_workspace_example --native third_party/inter/Inter-Regular.otf`.
The pane-policy setter is available in retained C.

## Compose a retained Command result

Keep the action's title on its Item and put the visible layout in a passive
Row. In the Reports example the result can be found by its title or by
“spreadsheet”. Clicking any part of the result confirms the same Item.

```c
cui_bridge_node item, result, title, format;
require(cui_bridge_node_create(app, reports, CUI_BRIDGE_ITEM, "export", &item));
require(cui_bridge_set_text(app, item, "Export monthly report"));
require(cui_bridge_set_detail_text(app, item, "CSV spreadsheet"));

require(cui_bridge_command_item_content_create_v1(app, item, 42, "export-result", &result));
require(cui_bridge_set_gap(app, result, 16));
require(cui_bridge_node_create(app, result, CUI_BRIDGE_LABEL, "export-title", &title));
require(cui_bridge_set_text(app, title, "Export monthly report"));
require(cui_bridge_node_create(app, result, CUI_BRIDGE_BADGE, "export-format", &format));
require(cui_bridge_set_text(app, format, "CSV"));
```

The factory accepts flat and grouped action Items, with one Row per action.
The height controls the space inside the standard row padding in logical
pixels. Pass zero for the default, or set a height that fits your children.
A Column within the Row can hold a subtitle under the visible title. The
Row centers its children vertically, clips them to the result, and uses the
result foreground for Labels unless you set a text color.

Use Row, Column, Label, Badge, Avatar, Kbd, Tag, Icon or Image for decorative
content. Put separate interactive controls in the palette's Header or Footer.
The Item supplies the accessible name and remains the option for pointer,
keyboard and accessibility activation. The Row only renders while the
result is visible. Removing it restores the default label. Removing the
Item releases the Row and its descendants. These nodes use bridge capacity
independently of the 64 action and group slots. The five language builders
still author plain results.

## Handle Escape in a retained Command dialog

Configure the composed Dialog with `CUI_BRIDGE_DIALOG_NO_ESCAPE_DISMISS_V1`.
When the search field has focus, the first Escape clears a nonempty query.
Escape on an empty query can request cancellation. The application handles
that request after step and can keep the Dialog open or schedule closure.
The same route works for an inline palette whose display is app-owned.

```c
const cui_bridge_dialog_config_v1 placement = {
    .flags = CUI_BRIDGE_DIALOG_CENTERED_V1 | CUI_BRIDGE_DIALOG_NO_ESCAPE_DISMISS_V1,
    .width = 550,
};
require(cui_bridge_dialog_configure_v1(app, dialog, sizeof placement, &placement));
require(cui_bridge_command_set_cancel_requests_v1(app, command, 1));
```

Enable `CUI_BRIDGE_COLLECTION_COMMAND_CANCEL_V2` in
`cui_bridge_poll_collection_notification_v2`. Probe the bit in
`cui_bridge_collection_notification_payloads_v2` for an installed provider.
Combine it with `CUI_BRIDGE_VALUE_COMMAND_V1` to drain query, selection,
confirmation and cancel records from the same queue.

```c
/* event points to record.notification after a successful collection poll. */
if (event->kind == CUI_BRIDGE_NOTIFY_REQUEST &&
    event->payload_kind == CUI_BRIDGE_PAYLOAD_COMMAND_CANCEL &&
    event->node.slot == command.slot && event->node.generation == command.generation)
    require(cui_bridge_dialog_close_v1(app, dialog, CUI_BRIDGE_SURFACE_CANCELLED));
```

Each admitted empty-query Escape can enqueue a request, including multiple
key presses in one frame. The record carries the palette handle and keyboard
evidence, with an empty text buffer. It leaves the key unconsumed. The close
call takes effect on a subsequent step and uses the normal Dialog lifecycle
and focus restoration. Disabling request capture keeps any queued records.
The Reports workspace exercises both Escape presses in its headless mode.
The Python, JavaScript, TypeScript, Go and Rust builders expose the existing
query, selection and confirmation paths.
