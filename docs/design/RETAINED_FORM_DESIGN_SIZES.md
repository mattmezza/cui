# Shared design sizes for retained form controls

| Path | Current ownership and interaction | Size route |
| --- | --- | --- |
| Checkbox, Switch, Toggle and standalone Radio | The bridge stores the committed value. The styled control reduces input within the submission and the bridge queues a Change. Radio retains its authored paint and motion. | Use the existing styled options with a shared size. Checkbox keeps its named indicator when configured. |
| RadioGroup | The bridge owns the selected Item and group state. Options retain their own paint, tooltip and content. | Size the group through the existing RadioGroup options. |
| Input | The bridge owns the edit state, copied layout and optional placeholder. Text changes and opt-in Submit keep their established timing and payloads. | Store the scalar size on the node. The shared setter and the Input layout V1 setter write the same value. The layout getter returns it. |
| Textarea, NumberInput and OtpInput | The bridge retains text or numeric state. Textarea has independent width, height and row constraints. OtpInput retains segment state and presentation wake timing. | Pass the node size to the existing typed options. Explicit dimensions and numeric limits keep their precedence. |
| InputGroup | The group owns the editor and lays out its button addons. | Apply the size to the field and addons together through InputGroup options. The viewport still honors the group width. |
| Form | The bridge builds labelled rows around ordinary children. | Size the form chrome and spacing through its options. Children keep their own settings. |
| Settings | The settings model owns the built-in field layout and per-page reset defaults. | Size the Settings owner and its fields together. Reject per-field overrides on Settings-owned Checkbox, Switch, Input and NumberInput handles. |

Reuse `cui_bridge_set_design_size` and the existing token enum. Inherit restores
legacy metrics. No public layout record grows. A valid scalar update invalidates
the view without allocating or generating Change or Submit. An invalid size,
stale handle or unsupported owner leaves state unchanged. Both Input size
writers use last-writer precedence. A null Input layout restores its defaults,
including the size. A size-only update leaves width, height, alignment,
read-only state and the placeholder intact.

Keep the existing reducers and event queue, including registry-specific IDs for
Settings fields and InputGroup addons. Composites retain their current geometry
constraints when the selected size needs more room. Existing settings snapshots,
focus, theme, shadow and edit lifetimes stay in their current owners. No new
input dispatch architecture is needed. Changing the size through individual new
setters would duplicate an available portable API. Propagating a scaled theme
through arbitrary retained child nodes would entangle layout and unrelated paint.
The language builders retain their advertised subsets. Rust's generic retained
size setter delegates to the C bridge. Configured Input keeps its existing
language layout options.

Verify named geometry, nested Form and Settings behavior, copied Input layout
precedence, compatibility of disabled/keyboard/pointer interaction, retained
text and exact queue observations. Keep all 78 manifest families.
