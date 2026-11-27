# Retained Notification card appearance

The retained Notification shadow target identifies one painted surface in
the shared stack. Fill, stroke and corners belong to that same surface.
The Body and Actions slots have their own layout and event contracts.
[Card shadow contract](RETAINED_NOTIFICATION_CARD_SHADOWS.md)
[Slot contract](RETAINED_NOTIFICATION_SLOTS.md)

## Current ownership

| Surface | Lifetime | Paint and interaction |
| --- | --- | --- |
| Retained Notification node | The app owns the authoring handle and copies its strings. Dismissal can remove the active entry while leaving the node alive. | The shared stack derives a live card portal from the node's logical ID. Neither appearance nor setters dispatch events. |
| Card portal | The stack chooses current bounds, transition opacity and stack visibility. Hidden cards may remain for layout only. | The fill, stroke and corners come from the stack theme. The card uses its ordinary activation and Close records. |
| Default and authored shadows | The stack chooses one default policy per app. An individually authored shadow retains its own caster radii and layer values. | Legacy shadow rings and source drop shadows belong behind the card. Authored shadows replace either policy. |
| Body, Actions and Close | Their own layout and focus participation continue through the existing render path. | They retain the same colors, hit areas and event ordering. A card override affects the card's surface only. |

## Proposed API

Add a versioned, copied retained card-style record for a Notification
under Row or Column ancestry or directly at the app root. Appearance
fields are independently optional. They cover numeric RGBA fill, numeric
RGBA border, integer logical border width and four nonnegative corner
radii. The explicit flags distinguish transparent fill or border, zero
width and square corners from inheriting a default. The values use
the same units and corner order as a Core box.

The versioned setter replaces the whole override in one owner-thread
operation between frames. Clearing the override restores current theme
defaults. An empty presence mask is also a reset. Handle checks and
all active-field validation precede mutation. Store one bounded copied
record only for an opted-in node. Allow authoring while closed and free
the record on reset or removal. Allocation and validation failures
preserve the previous configuration.

Apply the style before opening the real portal. Custom fill and border
alpha follow the same transition and stack visibility as built-in ink.
The resolved card corners shape both default shadow policies. A copied
custom shadow keeps its own explicitly authored caster radii. Corner
radius and border width leave the card's layout and hit region unchanged.
Body, action, title, message and Close retain the current theme and their
separate style options. System notifications use the host's appearance.

## Alternatives and verification

- Changing the shared theme would affect sibling cards and controls.
  A per-card record survives slot edits and targets the actual portal.
- Creating a wrapper surface would duplicate the card's fill and shadow
  geometry. Configure the existing box during normal submission.
- Folding the fields into the shadow V1 record would change that record's
  wire size and couple independent reset operations. Keep the existing
  shadow setters and both defaults.
- Test actual C bridge draw commands and headless software pixels. Include
  omitted fields, explicit zero, invalid updates, fade, two live cards,
  reset, reopen, removal and unchanged event dispatch.
- Add typed builders after the C slice. Older shared providers can probe
  for the new setter and skip the appearance override. Keep the original
  card and shadow paths as regression fixtures.
