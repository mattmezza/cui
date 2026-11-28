# Shared sizes for retained choices and badges

| Path | Ownership and existing behavior | Results and lifetime |
| --- | --- | --- |
| Retained Tabs, List, Menu, Select and ComboBox | The node owns the selected Item or search query. The immediate counterparts accept the design scale, while the bridge uses their legacy metrics. | Existing post-step changes own their copied text and Item handle. A geometry setter adds no events. |
| DropdownButton | The split control has a shared-size option. Its hierarchical menu owns a separate legacy row-size policy. | Primary Click and menu Change stay independent in C and in the retained queue. |
| Plain Badge | The caller supplies label text for a passive, standalone pill. The retained node owns that text. | No result or callback. The label is borrowed by immediate C during submission. |
| Configured Badge | The retained Badge record already owns a design size and may reference an app-owned Icon. The indicator scales but inherited resource artwork uses legacy fallback dimensions. | A frame result reports the latest presentation. Explicit artwork geometry stays authoritative. |

Connect these paths to the existing retained `cui_bridge_set_design_size`
and the fourteen shared tokens. Zero restores legacy metrics. Validate before
mutation. A setter copies a scalar, allocates nothing, and invalidates paint when
the size changes. It leaves selection, query, scroll state, disabled state and
queued event ownership to the current component.

A split DropdownButton inherits its explicit root design size for its popup
rows unless the caller chooses a popup design size. An explicit legacy popup
size also keeps its existing meaning when a caller sets it on its own. A bounded
retained tab strip uses the same explicit token for its optional overflow menu.
Preserve legacy menu rows when the root and popup inherit. Resolve each token
against the original theme density once. Keep explicit row-height and Icon
geometry overrides. Callers supply suitable widths for large labels.

A sized standalone Badge keeps the existing pill identity and uses shared
typography and padding. The retained setter on configured Badge updates the
record directly. Its artwork inherits size from the mark unless explicitly
sized. Retained children, labels, resources and event dispatch stay as before.

Per-type setters would duplicate the existing token enum and capability
validation. Theme-wide font changes would resize siblings and affect colors or
layout defaults. Reuse the existing setter and component-specific size options.
Language builder coverage stays at the shipped subsets.

Verify named-token geometry from XS through 9XL, Inherit restoration, invalid size
atomicity, compound popup and art sizing, and selection/activation compatibility.
Update the immediate gallery's DropdownButton evidence where popup geometry
changes and keep all frozen component families in the manifest.
