# Questionnaire source audit

Questionnaire is registered in the main library and distribution. Its interactive gallery story is implemented; full source parity remains unfinished. The retained model and initial composable styled parts are implemented; this is not full parity. Reference commit: `87d10ae5e1299d1be18670a37570c5402f952e34`, `crates/base/src/questionnaire/{types,state,keyboard,control}.rs` and `crates/component/src/questionnaire/components.rs`.

## State and answers

Ordered item definitions have a unique name, accessible label, optional description, required/multiple/disabled flags, choices, an optional retained Input editor and a validator. Choice values are unique within an item. Single-answer definitions reject multiple defaults even if one default is disabled. Disabled default choices do not enter the initial answer. A nonblank enabled initial input replaces defaults for single-answer items. Preserve the original input draft separately from the effective answer, including when a choice supersedes the freeform answer.

Effective answers always use schema choice order. Disabling a choice hides it from the effective answer without deleting the retained selection; enabling restores it. Disabled items have empty effective answers and are excluded from totals and submission. Multiple-answer items may include both choices and freeform; single-answer items may include only one source. Whitespace-only freeform is absent. Setters validate names, choices and capacities atomically before changing model/editor/history. Programmatic setters are silent; user changes emit AnswerChanged. Reset restores initial answers and original input drafts while retaining current disabled flags and external errors.

## Validation and navigation

Unanswered, Answered and Skipped are distinct states. An empty optional item is invalid until explicitly skipped. Internal errors distinguish Required, Unanswered and validator text; external errors take precedence. Disabled and skipped items suppress errors. After the first validation attempt, answer edits revalidate immediately. Any answer change clears completion and cancels pending confirmation.

Current position and total refer to enabled items. Disabling the current item chooses the next enabled item, then the previous one; enabling an item when none is current selects it. Previous navigation does not validate; Next validates the current item. Submit validates every enabled item and returns to the first invalid one. A valid submission emits Completed once per completed state, then Submit every time. Changes allow a later Completed again. CurrentItemChanged is emitted by user navigation but not silent setters. Submission and validation snapshots preserve schema order.

## Activation, focus and timing

Single-choice user activation selects then confirms after 150 ms, letting the selection become visible. Reduced motion still defers confirmation until after AnswerChanged callbacks, with no time delay. Activating the already-selected answer confirms immediately. Multiple-choice activation only toggles. Radio arrow movement changes selection without confirming. Another answer/current-item change cancels the pending confirmation; event subscribers may enable follow-up items before it runs.

Enabled choices receive A–Z or 1–9 shortcuts by enabled position, skipping disabled choices. Focus moves between choices and the optional Input with the source's radio-group behavior. A selected choice owns Enter confirmation; an unselected choice owns activation. A focused nonempty Input retains arrows and text, while empty Input Up/Down may leave it. Ctrl/Command+Enter confirms; unrelated modifiers, repeats, IME composition and preferred character input must not trigger shortcuts. Rendered controls must use real Checkbox/Radio/Input behavior and graphical marks, with accessible names, description, set position and focus ownership.

## Verification requirements

Port source behavioral cases for schema rejection, silent setters, draft preservation, reset, disabled restoration, schema order, external errors, cross-item validation, first-invalid focus, completion ordering, shortcuts, disabled-current fallback, delayed choice confirmation and no confirmation from radio arrows/typing. Add transactional capacity/UTF-8 and standalone base-link checks. Styled composition needs its own source audit and actual pointer/keyboard, four-size, disabled/error and focus tests before being called implemented. Full parity is not established by a state reducer or a static wizard screenshot.

## Current implementation evidence

The portable retained model tests cover schema errors, disabled answer restoration, effective-answer change detection, input drafts, capacity/UTF-8 atomicity, optional skip validation, delayed/reduced-motion confirmation, and completion-before-submit ordering. Styled tests exercise all four card sizes, pointer activation and updated checkbox semantics, minimum card height, error/action visibility, Skip completion, actual text editing into a freeform answer, and disabled input suppression. Standalone strict C11 and ASan/UBSan checks pass; the existing branch CTest suite passes73/73.

Remaining work includes typography/general layout refinements, comprehensive keyboard/callback coverage and platform accessibility integration. Bounded box-slot refinements and action/error localization are implemented below; ordered text/key reduction is also documented below. Existing styled code is a development checkpoint, not evidence that these gaps are complete.

Input Enter confirmation and radio Left/Right wrapping now have native and sanitizer tests, including disabled-choice skipping, repeat suppression, event consumption, and no delayed confirmation from arrow selection. The explicit radio key helper must be called before choice rendering; complete root keyboard/callback coverage remains unfinished.

The root now owns a nonmodal focus scope. The explicit answer-key helper traverses enabled choices and an empty input with Up/Down, wraps in schema order, selects radios without confirming, and preserves cursor movement for nonempty drafts. Call it inside the root before answer parts. Native and sanitizer tests cover the choice/input boundary. Automatic root capture and initially focused-answer restoration remain unfinished.

The explicit confirm-key helper supports Enter on a focused filled choice/input and a host-selected Ctrl/Meta+Enter modifier. Modified submission owns and cancels the core activation token even when validation fails, preventing accidental radio selection. The native regression verifies this fallback failure and successful confirmation; sanitizer and existing73CTest gates pass.

The browser story now exercises required validation, delayed radio navigation, optional Skip, typed freeform submission, reset, disabled controls and all four sizes. The integrated library passes 77 native and 75 sanitizer suites. Gallery coverage does not establish complete keyboard, styling, accessibility or composition parity.

`cui_questionnaire_shortcut_keys` routes bare A–Z or 1–9 key identities to enabled choices by their visible shortcut position, focuses the chosen card, and uses the same delayed/repeated-choice confirmation model as pointer activation. Invoke it inside the root before input and choice parts. It ignores consumed events, repeat, modifiers, focused text input, disabled root/item, IME composition and preferred character input. The other explicit key helpers also yield to the two host keyboard-context flags. SDL tracks composition start/end when forwarding keys, and core default Enter/Tab/Space behavior yields to those flags. This prevents shortcut/default activation during composition; complete IME preedit rendering and automatic root keyboard capture remain unfinished.

Arrow entry from a non-answer control now restores the first (Down) or last (Up) filled answer in schema order before choosing an unfilled answer. Restoring focus leaves the answer unchanged and does not schedule confirmation. A failing-before/passing-after headless regression covers both directions from an action button.

Choice-card paint now follows the pinned selected/hover/invalid/disabled colors, transparent light or 20%-input dark idle background, size-specific card/indicator/shortcut radii and shortcut font sizes. The shared theme exposes explicit palette mode and the muted background token, populated from all 38 pinned palettes. Headless draw assertions exercise four sizes and idle/selected/hover/disabled states across every palette. The later focus band and bounded slot refinements below extend this checkpoint; arbitrary instance style refinement remains unfinished.

Choice options now accept `render_indicator`, `render_content`, and `render_shortcut` callbacks plus a shared `render_user`. Each receives a borrowed `cui_questionnaire_choice_view` snapshot (item/choice indices, size, selected/multiple/disabled/invalid/focused state and shortcut character) and a stable slot ID. Callbacks emit balanced CUI child elements. Content replaces the default label/description rendering while the card retains its definition's accessible name, role and behavior. Indicator and shortcut wrappers apply the pinned source's offset from the answer line using the default adornment size, including when custom artwork has a different intrinsic height. A custom shortcut renderer still runs when the default shortcut is unavailable. Disabled opacity is inherited across custom content.

Headless composition tests cover both radio and checkbox cards at all four sizes, intrinsic-size alignment, replacement precedence, pointer selection/focus, retained semantics, disabled/invalid snapshots and opacity. Null callbacks retain the default graphical parts, already covered across all 38 palettes. Bounded box-slot refinement is implemented below; typography/general layout refinement, comprehensive root event coverage and full accessibility remain unfinished. Source contract: pinned `crates/component/src/questionnaire/components.rs` choice renderers and `center_on_answer_line`.

`cui_questionnaire_item_begin`, `cui_questionnaire_choices_begin`, and `cui_questionnaire_actions_begin` provide source-aligned composition containers. Pair each successful begin with `cui_questionnaire_part_end`. Item and Choices omit unknown, inactive and disabled items without opening layout nodes. Item carries the definition's accessible label/description and accepts programmatic focus while staying outside Tab order. Choices uses a Group for multiple answers and the appended RadioGroup semantic role for single answers. Item gaps are XS/S/M/L 8/12/16/24; choice and action gaps are 4/6/8/10. Actions arrange children horizontally with centered cross-axis alignment and remain renderable without an active item.

The core `cui_semantic_parent` query exposes the completed frame's nearest semantic layout ancestor, with explicit parent metadata taking precedence. Native tests cover transparent intermediate boxes, reparenting and unavailable-frame queries. Container tests verify all sizes, radio/checkbox group roles, nested parent relationships, item focus restoration and Tab exclusion, child spacing/action alignment, inactive/disabled visibility and empty-item action composition. Root capture and inherited part sizes provide automatic composition; standalone parts retain explicit helpers. Arbitrary style refinement remains unfinished.

Default shortcut badges paint the theme background independently of selected/hovered card fills; disabled cards halve the entire badge opacity. Draw-list regressions cover all 38 preset palettes and all four sizes.

`cui_questionnaire_choice_position` returns the one-based position and total among enabled choices without allocating. Disabled/unknown choices or invalid arguments leave both required outputs unchanged. Styled radio/checkbox answers publish this position together with their definition description; runtime disabled changes recompute the enabled set. This semantic coverage does not imply a verified native screen-reader bridge.

Focused answer cards now tint their existing border with the focus token and paint the pinned source’s 3px, half-opacity outside band. The band preserves translucent card interiors and does not alter card or sibling layout. `theme.hide_focus_ring` suppresses the band while retaining the focused border. Headless draw tests cover all 38 palettes and all four sizes; this does not complete root keyboard routing or platform accessibility.

Questionnaire parts now inherit the root size through a context-owned, bounded 128-entry state-address table. Non-medium part sizes remain explicit overrides; `custom_size` permits an explicit Medium override. Parts outside a registered root use Medium. Publishing a 129th distinct root clears the bounded table before recording the new root, matching the source cache policy. Separate contexts do not share sizes. Draw-list tests compare all parts across all four sizes and verify overrides, context isolation and cache eviction; the same tests fail against the previous implementation. Root capture and basic cross-item focus routing are implemented below; full event/callback coverage remains incomplete.

The root now captures unconsumed keys before child reducers using the preceding frame’s submitted part bindings. It handles answer/radio arrows, item navigation, alphabetic/numeric shortcuts, filled-answer Enter and Ctrl/Meta+Enter, while respecting input focus, unrelated modifiers, repeats, IME and preferred character input. Parts publish bindings through bounded context resources; the current list replaces the previous list each frame so omitted controls are reclaimed safely. Root numeric mode supplies part shortcut labels. Navigation restores the new Item focus; failed confirmation prefers the invalid item’s filled input/selected choice, then the first enabled answer. Native tests cover automatic composition without helper calls, cross-item focus, event guards, input cursor ownership, disabled roots, invalid confirmation, omission/reintroduction and resource-capacity failure. The regression fails against the previous root. Nested roots and comprehensive callback choreography still need source-level verification.


## Ordered input batches

Questionnaire input now reduces queued events in order. A `TEXT` or clipboard
paste followed by Enter in one frame synchronizes the new answer before
confirmation. Enter followed by text confirms the answer that existed at Enter;
remaining events targeted at the old input do not edit either the old answer or
the next item. Completing the last item likewise stops the old input batch.
Selection replacement and multiple text events each emit their answer change
before the current-item/completion event. An empty Enter does not retroactively
confirm text arriving later in the queue.

Automatic root capture defers focused-input keys to this ordered path. An
explicit confirm helper used inside the root also leaves focused-input Enter to
`cui_questionnaire_input_control`. Filled-input arrows remain editor-owned;
empty-input navigation keeps the root behavior. IME composition, preferred
character input and repeated Enter do not confirm; disabled roots/inputs do not
edit or confirm. Reduced motion does not reorder input events.

`cui_base_input_reduce_event` exposes the shared single-event reducer for other
composite controls. Register the textbox with `cui_interact` first, call the
reducer once per event in increasing queue order, aggregate errors, then publish
final semantics and paint. It does not submit semantics or process other queue
entries. Borrowed clipboard and hit-test geometry are used synchronously. Invalid
indices/NULL arguments leave editor, drag state and events unchanged. The ordinary
`cui_base_input_ex` uses the same reducer and retains readonly, pointer selection,
clipboard, IME, repeat, and delegated navigation behavior.

Headless regressions cover text/paste plus confirmation, confirmation plus later
text, empty Enter plus text, select-all replacement plus multiple edits, callback
ordering, final completion, old-item event isolation, disabled/reduced-motion
behavior, and single-event invalid/delegated-key handling. The text-plus-Enter
regression fails against the previous Questionnaire component implementation.
This fixes batch ordering; it does not establish full Questionnaire parity.


Bounded choice slot refinements and localized labels
---------------------------------------------------

`cui_questionnaire_options` accepts optional `indicator_style`, `content_style`
and `shortcut_style` pointers to `cui_questionnaire_slot_style`. These refine a
bounded subset of the existing portable `cui_box`: dimensions, uniform padding,
gap, radius, background, border color/width, physical alignment and opacity.
`fields` selects independent overrides, including transparent colors, zero border
or radius and zero opacity. Unmasked values are ignored. Width/height accept
`-1` for grow, explicit fixed `0`, or positive logical pixels through4096. Other
lengths accept0..4096, opacity0..1, and alignment START/CENTER/END. The content
wrapper retains its default grow width unless WIDTH is selected.

Refinement follows the frozen source's three distinct seams: indicator and
shortcut styles affect only their default elements; a custom renderer replaces
that default element and therefore its style. Content style affects the wrapper
around either default text or custom content. The adornment's vertical offset
continues to use the default size metrics, so changing its dimensions does not
recenter it against a multiline description. Card input, role, accessible name,
selected/invalid state and disabled ancestor opacity stay independent. Slot
opacity multiplies inherited opacity. No text color/font/weight inheritance,
percentage/flex policy, per-edge styling or general GPUI `StyleRefinement`
parity is claimed by this box-only descriptor.

```c
cui_questionnaire_slot_style content = {
    .fields = CUI_QUESTIONNAIRE_SLOT_BACKGROUND | CUI_QUESTIONNAIRE_SLOT_PADDING,
    .box = {.background = {240, 245, 255, 255}, .padding = 4}
};
cui_questionnaire_labels labels = {
    .fields = CUI_QUESTIONNAIRE_LABEL_SUBMIT | CUI_QUESTIONNAIRE_LABEL_REQUIRED,
    .submit = {"Absenden", 8},
    .required = {"Bitte beantworten", 17}
};
cui_questionnaire_options options = {.content_style = &content, .labels = &labels};
/* Pass options explicitly to the relevant parts; root options do not publish
 * styles or translations to child submissions. */
```

`cui_questionnaire_labels` independently masks Previous, Skip, Next, Submit,
Required and Unfilled labels. Missing fields keep existing English defaults;
a masked empty UTF-8 string deliberately supplies an empty label. A nonempty
explicit label passed to `cui_questionnaire_action_control` wins over localization.
Custom validator/external MESSAGE text stays exact. The progress sentence,
item/choice text, input labels and keyboard identities are not translated by this
bundle; applications already own their definition strings. There is no ambient
locale registry or retained translation callback.

Every options-taking part copies all supplied descriptor values at entry and
validates them before routing, tick, model interaction or custom renderers.
Unknown mask bits, invalid active dimensions/alignment/opacity and invalid active
UTF-8 strings (including NULL data with nonzero length) reject the entire
submission. This applies even to descriptors unused by that part, or refinements
replaced by custom renderers. Bool entry points return false, input returns
`CUI_QUESTIONNAIRE_INVALID`, and void entry points emit nothing; invalid options
consume no events or opening scopes. As with other borrowed C inputs, descriptor
pointers must address readable storage while copied. String bytes remain borrowed
through completed-frame draw consumption. Root size inheritance is unchanged;
these styles and translations have no root-to-part inheritance.

Appending these fields preserves source defaults for zero/designated-initialized
options but changes `sizeof(cui_questionnaire_options)` and its by-value ABI.
Rebuild C consumers and use matched SDK/distribution snapshots; this is not an
old-binary ABI compatibility guarantee.

The headless `test_questionnaire_styled.c` regressions cover all four sizes,
independent slot geometry/paint, default-based offsets, custom replacement,
content grow/zero dimensions, transparent/zero overrides, disabled opacity and
semantics, descriptor copying before a renderer mutates the original, translated
action/error paint and semantic names, explicit/default/custom-message precedence,
and invalid-option rejection before automatic root routing and callbacks. These
are portable headless contracts, not browser/native screen-reader acceptance or
complete Questionnaire source parity. Nested roots, comprehensive callback
choreography, broader part/style methods and platform integration remain open.

Optional [progress presentation](QUESTIONNAIRE_PROGRESS.md) now supports localized
accessible/visible text, decorative children and explicit bounded progress text
metrics via an independent C header. The legacy helper keeps its English sentence
and previous paint. This does not change other-part typography or add a Form role.

## Read typed events in retained C

Create a `CUI_BRIDGE_QUESTIONNAIRE` with an Item for each question and a nested
Item for each choice. Set whether each question is required and supports
multiple choices with `cui_bridge_questionnaire_set_question` before the first
step. The bridge owns the initialized model.

Check `cui_bridge_collection_notification_payloads_v2()` for
`CUI_BRIDGE_COLLECTION_QUESTIONNAIRE_V2` and pass that bit to
`cui_bridge_poll_collection_notification_v2`. In a native app, drain the queue
from the `cui_bridge_run` callback. With a custom loop, drain after
`cui_bridge_step`. Check `payload_kind == CUI_BRIDGE_PAYLOAD_QUESTIONNAIRE`
before reading `payload.questionnaire`.

| Reason | Notification kind | `related_question` | Choice bits |
| --- | --- | --- | --- |
| `CURRENT_CHANGED_V1` | CHANGE | Previous question | Choices selected on the new current question |
| `ANSWER_CHANGED_V1` | CHANGE | Question that changed | Choices selected on that question |
| `COMPLETED_V1` | COMMIT | Zero handle | Zero |
| `SUBMIT_V1` | SUBMIT | Zero handle | Zero |

Each reason in the table has the prefix `CUI_BRIDGE_QUESTIONNAIRE_`.
`current` gives the active question when the event was recorded, or a zero
handle when there was none. Bit 0 represents the first defined choice and
bit 15 the last supported slot. `complete` is the completion flag at capture
time. First completion emits COMMIT before SUBMIT. Further successful
submissions emit SUBMIT even when already complete.

The model applies accepted transitions and queues records synchronously. A
frame can contain multiple records. A record from a between-frame call has
no frame sequence. The bridge callback does not receive the input source or
event index. Polling observes accepted state and cannot veto it or affect
input consumption. The structure and text are copied into caller storage.
Question handles are historical identities, and removing the Questionnaire
discards its pending records. For the live model, use
`cui_bridge_questionnaire_get_state` and
`cui_bridge_questionnaire_choice_selected`. For a full synchronous submission
snapshot with caller-owned storage, use the direct C
[Questionnaire observer](QUESTIONNAIRE_OBSERVER.md).

The same FIFO serves legacy and typed polls. Legacy polls and
`notification.legacy` see CHANGE, the original `value` and `checked` fields,
and the original JSON. The typed poll still copies that text. A 192-byte buffer
is enough for a Questionnaire record. Keep the queue's usual capacity retry
for other components when polling a mixed UI. Perform a side effect such as
saving preferences once, on SUBMIT. Python, JS/TS, Go and Rust continue to
expose the legacy Questionnaire event.

Build the [workspace preferences example](../bindings/bridge/examples/questionnaire_profile.c)
with the [native build prerequisites](NATIVE_APP_STARTER.md). Run it with a
font file to open the form, or without a font to exercise it headlessly.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_questionnaire_profile_example
./build/bridge_questionnaire_profile_example /path/to/font.ttf
```
