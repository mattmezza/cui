# Retained editing shortcut checkpoint

Reviewed against `48c93e5c`. The [Input guide](../INPUT.md) records the
default editing commands and the immediate C override. This checkpoint
proposes a retained field setter using the existing frame event target.
Retained C, Python, JavaScript, TypeScript, Go and Rust are implemented.

## Existing behavior

| Control | Owner and event delivery | Keyboard handling |
| --- | --- | --- |
| Input, including Form fields | Bridge owns the edit model. An applied text change queues the existing copied CHANGE snapshot during submission. | The ordinary Input reducer uses the previously routed focus target. |
| Textarea and Editor | Bridge owns the multiline edit model and viewport. Applied edits queue the existing copied CHANGE during submission. | Textarea and Editor reduce routed key and text events in order. |
| Input Group | Bridge owns the edit model. The owner queues text CHANGE and addon Click separately. | The nested Input has a distinct Core ID. The bridge supplies that ID when rendering the group. |
| NumberInput | Bridge owns the draft and numeric value. Existing aggregate CHANGE reports the controlled numeric result. | Its editor and steppers use separate targets. Arrow stepping is part of the NumberInput keyboard reducer. |
| Settings, Command, ComboBox, TimeField and OtpInput | State and notifications belong to their existing composed controls. | Settings creates its own field targets. Command and ComboBox combine editing and result navigation. TimeField and OtpInput have segmented editing. |

Native hosts populate the same Core key events as the headless bridge. Core
resolves focus and routes each event before submission. Neither the existing
copied notifications nor their consumers can reverse a key after reduction.
Immediate C can consume events between frame begin and component submission.

## Proposed compatible contract

Give Input, Textarea, Editor, Input Group and NumberInput an owner-thread
setter, `cui_bridge_set_suppressed_edit_keys_v1`. Form fields use their own
Input handles. The copied list has at most 32 key and modifier pairs. The keys
use the bridge key enum, appending the existing Core identities for Home,
End, Backspace, Delete, A, Z, Y, C, X, V, PageUp and PageDown. The bridge key
queue accepts these new identities so headless hosts can exercise the same
commands. Existing numeric values and valid calls retain their behavior.

Match a key-down exactly, including modifier and repeat events, to the
submitted field's routed target. Ignore events already consumed, marked as
IME composing, or preferred as character input. Consume matching keys before
the field reducer sees them, with the same mechanism as the immediate C
override. Text events, IME, key-up, pointer and accessibility paths continue
independently. Core focus traversal and platform default behavior remain
host-owned. A native application can handle a reserved chord in its own host
before forwarding it. This setter does not add an application callback or a
way to receive that chord from the bridge.

The allowlist covers arrows, Home/End, PageUp/PageDown, Backspace/Delete and
the command-modified editing letters above. Space, Enter, Escape, Tab and
application-specific keys stay outside the API. Up/Down can be reserved on
NumberInput, where those keys normally step the value. Each field starts with
an empty list and normal editing. The entire valid input replaces the old
list. A zero length restores defaults. Duplicate pairs are harmless. A wrong
kind, stale handle, invalid list or allocation failure preserves the old
configuration. The bridge stores a small per-field table only when configured
and releases it on reset, removal or destruction. There is no frame allocation,
extra event queue, redraw request or text/selection mutation in the setter.

Individual chords let apps reserve Ctrl+A without changing Cmd+A, plain
left-arrow or Ctrl+Shift+left-arrow. A blanket boolean would also remove
ordinary navigation and selection. A callback before dispatch would introduce
reentrancy and userdata lifetime rules for a static opt-out. Modifying events
before Core resolves targets could filter the wrong field when a click and a
key arrive together. Component-local routing already carries the necessary
target, so this change needs no new input dispatch.

Settings-provided fields, Command, ComboBox and segmented controls keep their
own policies. A later extension needs to distinguish internal list/segment
keys and their targets from ordinary editing. Immediate C keeps its existing
event-based override.

## Reviewable slices

1. Add the retained C setter, additive key identifiers and paired source
   distribution. Verify exact matching, independent fields, the nested Input
   Group target, ordering, key repeats, reset, stale handles, rejected replacements,
   marked composition and input consumption with headless tests. Verify that
   legacy default and notification behavior still apply.
2. Add optional builder APIs, provider probes and runnable examples for
   Python and Node/TypeScript with current and older provider tests. The
   builders reject unsupported configuration before mounting. With a
   mounted older provider an empty override is a no-op, and the original
   eight headless keys remain available.
3. Add typed Go and Rust configuration and extended key queues. Go checks
   configured fields before mounting and accepts an empty list on older
   providers. Rust keeps its exhaustive public Key enum compatible through a
   separate EditShortcutKey type. On older providers Rust callers omit the
   optional setter. Both preserve the original queue keys. Verify bundled and
   dynamic providers, including an earlier provider and copied notifications.
