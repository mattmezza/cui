# Retained Settings item description checkpoint

Settings has a caller-owned description renderer in immediate C. Retained C
currently uses the field's copied plain detail for search and presentation.
A retained preferences panel should be able to use Markdown or a composition
of ordinary passive nodes alongside its existing Switch, Checkbox, Input,
NumberInput or Select.

| Route | Ownership and presentation | Dispatch and lifetime |
| --- | --- | --- |
| Immediate Settings | The caller's description renderer borrows the theme, source indices, width and fallback while Settings submits the row. | The field uses the existing reducer and callbacks. Content widgets have their own contracts. |
| Retained Settings today | Settings freezes pages, groups, field slots and defaults on first submission. A Select separately owns its Item option handles. | The ordinary typed field Change and reset records use the existing FIFO. Plain detail is copied with the field. |
| Retained description slot | CUI owns one root on the field. It accepts the existing passive visual nodes and a fitted TextView as the root. The root occupies the description region on its field's page. | Ordinary copied content setters and node lifetimes apply. Creating, changing or removing the description queues no field Change. The field keeps its default, selection and focus target. |
| Python, JavaScript, TypeScript, Go and Rust | Existing Settings subsets remain available. | The description slot is exposed through the C API. Language-level builders and their callback wrappers have no description slot. |

## Contract and alternatives

Attach a description to a direct Settings field using a versioned factory
that returns an ordinary node handle. Reuse normal creation for descendants
of passive layout roots. Keep the root as a separate owned attachment on
the field, so it cannot enter a Select's option list or consume an option
slot. The description can be attached or removed between steps, including
after the field descriptors freeze. Removing the field before submission
or removing the Settings owner also frees the attachment and its descendants.
All nodes count toward the existing context capacity and depth limit.

Reuse the immediate Settings content hook. A field with rich content stacks
its title, description and standard field to give measured content the
current inner row width. Filtered and unselected pages submit no description.
Search and the fallback still use plain detail. The description inherits the
small muted text defaults and the row's disabled appearance. TextView
contributes accessible static text and fits its content without a nested
scroll viewport. It uses the existing bounded retained parser. Link markup
is presentation only. Passive composited roots can contain Row, Column,
Label, Badge, Avatar, Kbd, Tag, Icon and Image. Editable and actionable
nodes require an interaction contract for a later extension.

A text-only setter would cover Markdown but require another API for ordinary
retained composition. A normal sibling of the field would move with the
group and would need separate filtering and width management. An ordinary
Select child would complicate choice counts, bounds and reset identity.
Reuse normal node storage under an explicit accessory root, with no public
structure layout or dispatch changes.

## Delivery

1. Commit this ownership and compatibility checkpoint.
2. Implement the retained slot and a runnable preferences window.
3. Verify fitted geometry, accessibility semantics, live text replacement,
   filtering, disabled fields, keyboard and pointer input, choice capacity,
   field reset, and removal in headless tests.
4. Update source metadata, the roadmap, the Settings guide and generated
   consumer references. Keep the remaining Settings limitations explicit.
