# Core contract and limits

The core uses the pinned Clay implementation for sizing and draw generation. Public APIs contain C11 types only. Calls run on one UI thread; contexts may be interleaved, including open frames, because each layout operation selects its owning Clay context. Concurrent calls are unsupported.

Queue input before `cui_begin_frame`. Events resolve in order against enabled interactive regions from the preceding completed frame, intersected with ancestor clips. The first frame has no input targets. Pointer down captures and focuses the topmost submitted hit region; release activates only inside that same region. Cancel and Escape clear pointer and space captures. Tab and Shift+Tab follow previous submission order. Enter activates on non-repeated key down; Space activates on key up when its captured focus remains current. Repeated key downs do not activate. Disabled controls suppress pending activation; disabled and omitted controls lose focus and capture by frame end.

`cui_event_target` reports the target at dispatch time, allowing controls to process multiple down/move/up or focus/text events in a single frame. Key events target the focus before that event; pointer move and up target capture. `cui_interact` reports final held state and consumes pending activation once. Multiple queued activations for one control are coalesced to its boolean activation. `cui_update_semantic` updates a submitted controlled value after a same-frame change.

`cui_event_gesture_contacts` reports the physical contact count for a
Core-generated gesture at the same frame index. It returns one for pan, two
for pinch, and zero when Core has no contact evidence. A two-contact sample
can have a scale of one. Reading the count leaves the event untouched.

Text and semantic names are copied to the fixed frame string arena; draw lists and semantic names survive until the next begin. The default text measure uses approximate width `length * font_size * 0.6` and height `font_size * 1.3`; applications needing font metrics supply the callback. Draw conversion supports rectangles, per-edge borders, text, RGBA bitmaps, and clip push/pop. Unsupported Clay draw types are not exposed by the public composition API.

The configuration defaults to 4096 elements, 8192 commands, and 262144 string bytes. There are at most 256 queued events, ID scopes, and nested boxes. Capacity failures set a sticky error. String exhaustion produces empty strings. Command exhaustion returns an empty list to avoid exposing unbalanced clip commands. Skipped elements remain safely balanced by matching end calls. Errors can be explicitly cleared after inspection; frame lifecycle errors reject invalid transitions.

IDs use scoped 64-bit FNV hashing. Nonzero element IDs and semantic IDs must be unique within a frame. Clay internally receives a domain-mixed 32-bit ID; consecutive raw public IDs are avalanched before Clay derives its automatic text IDs. Distinct public IDs with equal internal IDs are reported as duplicates rather than silently aliased. ID zero creates an anonymous box and is not an interactive control ID. Semantic controls should be submitted inside their matching element box so clipped hit regions can be established. Bounds returned during submission refer to the previous completed frame; completed semantic bounds reflect the current layout.

Headless tests cover input ordering, first-frame input, reordered IDs, capture and cancellation, focus traversal, keyboard activation, disabled and omitted controls, string ownership, draw conversion, clipped hit testing, context interleaving, duplicate/scoped IDs, lifecycle errors, and capacity recovery. This is the core interaction and composition contract, not a claim of complete shadcn component parity.

Focus scopes are explicit, independently nested declarations. A successful `cui_begin_focus_scope` must be paired with `cui_end_focus_scope`; failed begins must not be ended. At most 256 scopes can be declared per frame. The last declared modal scope is active, including nested scopes; enabled descendants receive initial focus by frame end. On the next input dispatch, Tab traversal and pointer hit testing are restricted to its descendants. Pointer down outside an active modal targets the scope ID without activating the underlying control. Escape targets the focused control's innermost owning scope. With focus outside all scopes, it targets the last eligible owner. The active modal bounds both choices. Nonmodal scopes alone do not restrict traversal or pointer routing. Omitted scopes stop trapping after the frame completes.

Use `cui_begin_focus_scope_v1` for a composition scope that keeps Tab,
hover, pointer and modal ancestry but has no Escape handler. Set
`.pass_escape = true` to route Escape to its nearest owning ancestor. If
no owner is eligible, the key keeps its ordinary focused target.
Alternatively, set `.escape_trigger = trigger` to claim Escape when an
explicit opener has focus. The scope must belong to the same owning
branch and active modal in the previous completed frame. If several
scopes qualify, the most recently declared one wins. Pair each
successful begin with `cui_end_focus_scope`.

`cui_focus_restore` checks that a trigger appeared as an enabled interactive semantic in the previous completed frame. It permits restoring a trigger while its former modal scope is being omitted. The completed frame clears focus if that trigger is now disabled or omitted, and an active current modal still enforces its own descendants. Scope IDs should be distinct from interactive control IDs when their dismissal events must be distinguished. These APIs provide routing and focus state; overlays own visibility, panel bounds, outside-dismiss policy, placement, and rendering.

## Floating layers and compound controls

`cui_begin_portal` opens a viewport-positioned box outside ancestor clipping and
normal layout flow. Positive layers sort painting and interactive hit regions by
layer, with later submitted regions winning ties. Close it with `cui_end_box`.
Portals can clip their own content. Bounds must be finite and nonnegative; a
malformed portal suppresses its subtree while preserving paired begin/end calls,
even at the nesting budget. A portal does not itself trap focus: use a modal
focus scope where appropriate. Passive portal content lets pointer events pass
through; an active modal scope blocks underlying interactive controls.

`cui_set_semantic_details` records expanded/selected/read-only/required/invalid
state, numeric ranges, descriptions and relationships independently of painting.
Description strings are frame-copied. Group, tab-list/panel, list/menu, status,
alert, image and other roles distinguish container/content from focusable controls.
`cui_set_tab_stop(false)` removes an item from Tab traversal while preserving
pointer/programmatic focus, so composite controls can use roving focus.

`cui_event_activation` preserves each validated pointer-release, Enter or
released-Space activation even after `cui_interact` consumes the aggregate flag.
Compound reducers process this alongside events in input order, so ArrowDown then
Enter selects the newly navigated item within one frame. Core target IDs still
refer to dispatch-time previous-frame focus; reducers apply their local cursor.

Call `cui_dismiss_focus_scope` after reducing closing popup behavior and before
painting it. It withdraws current semantic descendants, deactivates nested traps,
and restores an enabled previous-frame trigger. Paired scope begin/end calls
remain required. This avoids briefly forcing focus back into a closing popup.

Boxes expose portable `align_x`/`align_y` start, center and end values. They align
children inside the available content area after sizing/padding; default start
alignment preserves existing layout behavior. These are physical axes: `align_x`
always means horizontal and `align_y` vertical, regardless of `row`.
For a fixed or growing row, `.align_x = CUI_ALIGN_CENTER` centers the whole
child group horizontally; `.align_y` aligns children vertically. For a column,
`.align_y = CUI_ALIGN_CENTER` centers the group vertically and `.align_x`
aligns children horizontally. Centering needs spare space on that axis: a FIT
box or children that consume all available grow space leave none to distribute.

`padding` is the uniform shorthand. Set `custom_padding` to replace it with
`padding_edges` (left, right, top, bottom), preserving explicit zero edges.
Negative/nonfinite edges normalize to zero and use integer layout units.
Likewise, `custom_corners` replaces `radius` with `corner_radii`, and
`custom_border_edges` replaces `border_width` with `border_edges`; custom zeros
win over nonzero uniform values.

`CUI_STR("literal")` is a brace initializer usable for static `cui_str` objects.
Use `(cui_str)CUI_STR("literal")` in expressions. Length excludes the final NUL
and includes embedded NUL bytes; use `cui_string` for runtime C strings.

Clipped boxes accept `offset_x`/`offset_y` to translate children while preserving the box viewport and ancestor clips; negative offsets scroll content forward. Fractional offsets are retained. Secondary/middle pointer events carry `pointer_button`, hit-route to previous regions, and never change ordinary primary capture/focus/activation. SDL3 maps all three buttons.

`cui_box.fixed_width` and `fixed_height` explicitly constrain a dimension,
including exactly zero; without the flags, zero retains the existing FIT rule.
Negative/nonfinite explicit dimensions normalize to zero. This supports collapsed
viewports without a visible epsilon-sized remnant.

`cui_box.layout_only` measures its complete subtree but suppresses paint, semantic
nodes and routed input, including nested portals. Bounds tracking still works;
callbacks still execute and applications must avoid unrelated side effects.
Focus requests from the subtree are ignored; hidden modal scopes do not trap
outside focus. Clipping commands remain balanced even when all enclosed paint is
suppressed. This is useful for measuring a disclosure before animating its outer
viewport. The application retains measured bounds through `cui_track_bounds`.

`cui_box.inert` preserves layout and painting while suppressing semantics, hover,
routed events, focus requests and modal scope effects throughout the subtree,
including portals. It supports visible exit animations without leaving closing
controls interactive. `layout_only` implies inert behavior and also suppresses
painting. A hidden/inert subtree cannot dismiss an enclosing active focus scope.

`cui_set_semantic_role` refines an already-submitted current-frame semantic node
without replacing its name, state, range, parent or description. It rejects
missing IDs, out-of-range roles and calls from inert subtrees. `CUI_ROLE_LINK`
is focusable and participates in existing pointer/keyboard activation; the
application owns navigation, so no platform URL opener is implied.

Passive semantic nodes can set `details.focus_target` to a focusable control ID.
A primary pointer down resolves that target before subsequent queued keyboard or
text events are routed, including events in the same frame. Pointer events stay
addressed to the passive node and do not capture/activate it or move the target's
caret. Disabled, missing and modal-inaccessible targets are ignored. This supports
input addons and labels without exposing them as extra buttons or Tab stops.

`cui_focus_within(ui, scope_id)` checks actual focus-scope ancestry for the focused
semantic node, including nested scopes. It uses current submissions when
available and the retained frame before those nodes have been resubmitted.
Disabled nodes, inactive/dismissed scopes and calls from inert subtrees return
false. It does not infer ownership from overlapping rectangles; notification
stacks can use it to pause a timer when any custom child has keyboard focus.

`cui_box.max_width` and `max_height` cap natural (FIT), growing and explicitly
sized boxes when positive and finite. Caps constrain a fixed minimum as well;
short natural content stays short, and an explicit zero dimension stays zero.
Nonpositive/nonfinite caps mean unbounded. Combine a cap with `clip` to bound
arbitrary custom children without a previous-frame measurement flash.

`CUI_ROLE_LISTITEM` and `CUI_ROLE_LOG` describe passive list entries and append-oriented logs without adding automatic Tab stops. Optional `scroll_axis_lock` in semantic details uses the declared orientation to accept only dominant-axis wheel motion (ties count as vertical). Unlocked routing is unchanged; a locked region at its boundary still chains to a movable ancestor. Event deltas remain intact for the recipient.

`cui_color_mix_oklab(first, second, amount)` interpolates premultiplied alpha in perceptual Oklab space, then clamps the result to byte sRGB. Amount is the second color weight; finite out-of-range values clamp, and non-finite amounts select the first color. Transparent endpoints do not tint an opaque color while fading it.

Set `semantic_details.focusable` to opt a passive container (for example a Log viewport) into keyboard/programmatic/pointer focus without changing its semantic role. Defaults remain passive. `cui_set_tab_stop(false)` suppresses sequential Tab navigation while retaining pointer/programmatic focus; disabled/inert containers remain unavailable, and interactive children take hit precedence over their enclosing container.

`semantic_details.no_focus` suppresses a role's normal focus behavior, including Tab and known-node programmatic focus. Combine it with `pointer_activatable` for a pointer-only Button that retains its Button semantics. A `focus_target` can focus an associated editor while the pointer-only Button keeps its own capture and release activation. This supports numeric step buttons without stealing the editor's keyboard focus.

`semantic_details.pointer_activatable` makes a passive container receive primary pointer capture and validated release activation, without adding focus or a Tab stop. Its click preserves existing keyboard focus; nested interactive children take precedence. Disabled/inert guards, release outside and cancellation still apply. Set `focusable` independently only when the container should also support keyboard navigation.

`cui_set_underlay` paints one rounded rectangle below the children of the current box and above its background. Relative bounds resolve after current-frame layout. The paint is clipped to that box and all enclosing clips, contributes no layout/input/semantics, and respects layout-only suppression. Repeated calls replace the same underlay. Invalid geometry leaves the prior paint unchanged; normal draw-command capacity applies atomically.

`cui_paint_bitmap` emits a leaf `CUI_DRAW_IMAGE` from borrowed straight-alpha RGBA8 pixels. The source view supports padded rows, an explicit cache revision, a pixel crop, opacity, and grayscale. Zero source bounds select the entire image; FIT sizing defaults to the crop dimensions. Pixels must remain valid until renderer completion. Dimensions are bounded to 16384 per axis and invalid views/crops are rejected without opening a layout element. Rounded corners and ancestor clips apply normally. Software, SDL3, SDL_GPU/Vulkan, and Sokol render bitmap pixels with crop, grayscale, optional RGBA tint, opacity, and rounded clipping. Native adapters keep bounded 64-entry/64-MiB texture caches keyed by source pointer, revision, crop, raster size, corners, grayscale, and tint. Placement and opacity reuse the cached texture. Canvas renders the same RGBA draw commands with a bounded 64-entry/16-MiB raster cache. Rasterized rounded edges currently use pixel-center coverage; source alpha is preserved. This API does not decode files or fetch URLs.

`cui_set_underlay_ex` adds current-frame START/CENTER/END alignment and optional growth relative to the owning box. For a full-width bottom baseline, use bounds `{0,0,0,1}`, `grow_width=true`, and vertical END. Resizing resolves in the same layout pass without retained-size lag; offsets apply after alignment.

`cui_begin_absolute_box` opens a zero-flow child using a fixed rectangle relative
to its parent. It inherits ancestor clipping, inert/layout-only state and the
parent's layer, so overlapping resize handles stay beneath higher portals.
It requires an open parent and is balanced with `cui_end_box` even on invalid
bounds. `CUI_ROLE_SEPARATOR` is passive unless semantic details opt into focus.

Semantic `details.cursor` is a portable pointer hint. `cui_pointer_cursor` returns
the captured control's hint while dragging, otherwise the topmost enabled hit
in the completed frame, respecting ancestor clips and modal ownership. Hosts
apply it after `cui_end_frame`; unsupported hosts may retain their default.
The SDL3 host exposes `cui_sdl3_set_cursor` and also applies the last completed
frame's hint during polling. System cursors are cached and released with the
adapter; headless drivers report unsupported without failing event dispatch.

A box may set `custom_opacity=true` and `opacity` to multiply every descendant
paint's alpha, including text, bitmap, underlay and logically nested portals.
Nested factors multiply; default boxes preserve full opacity. Values clamp to
0..1, with nonfinite values treated as zero. This is per-draw alpha modulation,
not isolated group compositing. Opacity alone preserves semantics and input;
combine with `inert` when hidden content should stop receiving interaction.

Fractional font sizes and explicit line heights are preserved through measurement,
word wrapping and draw commands. A context-owned bounded style table supplies
stable Clay measurement identities; old generations are reclaimed only between
frames, avoiding stale metrics when a line height changes. Text stays vertically
centered in an explicit line box. Native font rasterizers may still quantize glyph
outlines independently of these float layout coordinates.

Pointer hit order follows each semantic's matching layout node, even when behavior
is registered before that box. Higher layers win, then floating-root paint order,
then child layout order. Ancestor clips and paint-time inert/layout-only state
apply to that matched node. Semantics without a matching box retain their
registration-parent fallback. Focus-scope ownership remains behavior-owned.

`cui_box.width_percent` and `height_percent` interpret the corresponding dimension
as a fraction of the current parent's inner extent. Fractions clamp to0..1 and
take precedence over fixed flags and max caps. This resolves proportional rows
on the first frame and after resize, without previous-frame measurements.
Absolute/portal bounds retain their explicit dimension semantics.

Cooperative event bubbling uses `cui_event_consumed` and `cui_consume_event`:
leaf controls handle input before ancestor callbacks inspect it. Consumption does
not erase the original target or activation diagnostics and resets each frame.
Both editor event paths consume Left/Right, including at the text boundary.
`cui_focus_step_within` traverses current submitted, enabled Tab stops inside a
focus scope and wraps; call it after children. Nested scopes participate, while
inert content, disabled controls, explicit non-Tab stops and controls outside
the active modal are excluded. Missing scopes or removed focused children leave
focus untouched. This is an opt-in traversal primitive; ordinary Tab is unchanged.

`cui_resource_get` supplies stable zero-initialized context storage keyed by an
owner ID and a namespace ID. The default limits are 128 entries and 1 MiB of
payload bytes; configure `max_resources` and `resource_bytes` independently.
Payload-owned allocations need their own limits. Reusing a key requires the
same size and callbacks, preventing accidental reinterpretation. Exhaustion
reports `CUI_ERROR_CAPACITY` without discarding another component's live data.

Finish rendering each draw list before the next `cui_begin_frame`. At that
boundary, the resource collector runs for entries used in the preceding frame;
entries omitted for an entire frame are destroyed and their capacity reclaimed.
`cui_destroy` releases every remaining entry exactly once. Callbacks must not
reenter the context. This supports immutable bitmap versions until rendering
finishes, without global mutable component caches.

`cui_frame_time` accumulates validated frame deltas; `cui_frame_delta` exposes the
current delta. Failed begins do not advance the clock or collect resources.
Hosts set `cui_set_reduced_motion`; changes request redraw, and components query
`cui_reduced_motion` to choose static presentation. Animated components still
request their next frame explicitly through `cui_invalidate`.

`cui_set_bitmap_underlay` paints a borrowed bitmap above the current box's
background and below its children, with the solid-underlay alignment/grow rules.
It supports source cropping, tint, opacity and corner radii through the normal
image renderer path. Inherited alpha is applied once. Invalid bitmap geometry
leaves an existing underlay intact; a later solid underlay replaces the bitmap.
This permits image/gradient backgrounds without floating over interactive text.

After `cui_end_frame`, `cui_semantic_parent(ui, id)` returns the explicit semantic parent when supplied, otherwise the closest layout ancestor whose box is owned by that semantic ID. A control registered without its own layout box does not become the semantic owner of its surrounding box. Explicit parent links must be acyclic. It returns zero for roots, unknown IDs and while a frame is open. Hosts can use this alongside `cui_semantics` to build the accessibility tree without guessing parentage from rectangles. `CUI_ROLE_RADIOGROUP` is appended to the role enum, preserving earlier role values.

`cui_set_outline` paints an outside border band for the current open box using its current-frame bounds, independent corner radii and inherited opacity. It consumes no layout space, preserves the interior, follows ancestor clipping, and can coexist with a solid/bitmap underlay. Zero width clears the band; invalid geometry leaves the prior setting intact. Like underlays, command-capacity failure produces an empty draw list and a capacity error.

`cui_set_outline_offset` also takes a signed distance from the box edge to
the band's inner edge. An offset of zero abuts the box outside. A positive
offset leaves a visible gap. An offset of `-width` puts the band inside the
box edge, and more negative values inset it further. Negative offsets paint
over the own-box background, shadows and underlay before child paint.
The stroke follows the supplied box-edge radii, adjusted to its bounds.
An inset that resolves to an empty rectangle produces no band.
Hosts may supply `cui_event.click_count` on pointer events. Zero and one preserve ordinary click behavior; larger values retain the host’s multi-click sequence metadata. The SDL adapter forwards SDL’s count directly, and the core queue preserves it unchanged. Text selection policies remain the component’s responsibility.

`cui_pointer_position` returns the latest Move/Down/Up coordinates processed by `cui_begin_frame`; queued events wait until then, idle frames retain the position and a new context starts at `(0,0)`. It does not infer pointer visibility, hover, clipping or occlusion. Invalid/nonfinite values preserve both output variables. Use the accessor for host-driven plot cursors; current-layout prepaint callbacks remain a separate missing Core seam.

Portable shortcut identities include `[` and `]` for Editor block-indent bindings. They are appended enum values, preserving existing host key numbers, and round-trip through `cui_key_from_character`/`cui_key_character`. Browser and SDL ASCII fallback mappings use these helpers. Character/IME text input remains separate from shortcut identity.

Retained text layout can cache `cui_text_metrics_revision(ui)` with its document,
width and complete text style. The context starts at generation1; a successful
`cui_text_metrics_changed` outside a frame resets Clay measurement and changes
this generation. Calls inside a frame are ignored. Null returns0. Compare by
equality: generations wrap while skipping0. Hosts must announce changes to font
registries or measurement policy before the next frame. Contexts are independent.

## Redraw scheduling

After submitting a frame, read `cui_get_redraw_schedule(ui)`. If
`immediate` is true, schedule the next presentation opportunity. A positive
`delay_seconds` gives the focused edit caret's next edge relative to the
host timestamp used for the last frame. Zero means Core has no timer.
Choose the earliest deadline across Core, component results and application
timers, and wake independently for input. Use elapsed time since the last
submission as the next frame delta, including time spent asleep. If a timer
is late, the frame samples the current phase.

The older `cui_needs_redraw(ui)` includes both immediate and timed demand.
Continuous loops and existing polling hosts can keep using it. The WASM
gallery uses the schedule. On SDL3, an application that owns the main loop
can call `cui_sdl3_wait_redraw(host, ui, timeout_ms)` after polling. The wait
includes the Core deadline, preserves the wake event for the next poll, and
uses the clock sampled by `cui_sdl3_frame_delta()` immediately before each
`cui_begin_frame()`. A false result leaves the caller free to handle its own
timeout or retry the wait. The [manual native starter](../examples/native_bundle/main.c)
shows the order of polling, waiting, and submitting.

For SDL-owned callback loops, pass
`(cui_sdl3_run_options){.redraw_deadlines = true}` to `cui_sdl3_run_with_options`.
Sample `cui_sdl3_frame_delta()` immediately before each frame. SDL events can
wake the app before the next caret edge. The [responsive starter](../examples/native_starter/main.c)
uses this mode alongside live native resize. `cui_sdl3_run` also supports
callbacks that advance time themselves.
