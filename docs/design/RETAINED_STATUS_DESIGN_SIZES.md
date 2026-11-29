# Shared design sizes for retained status and toolbar views

| Node | Current ownership and dispatch | Size extension |
| --- | --- | --- |
| Progress | Retained double target. Rendering publishes its determinate semantic value. Programmatic writes and rendering emit no interaction records. | Pass the named size to the existing linear presenter. Preserve the 160 px track width and the legacy 8 px height at Inherit. |
| Tag | The node owns its copied label. Submission is passive. | Use the existing named Tag metrics for label, padding and height. |
| DescriptionList | The owner retains Item labels and details and submits them as passive labels. | Select shared text and inset metrics for the list. Preserve the existing columns and layout. |
| Toolbar | The owner submits the existing Item slots. Ordinary descendants own their input and use the existing post-step event queue. | Size chrome, spacing and built-in Item labels. Keep authored Buttons, Inputs and other children independently sized. |

Use the existing C bridge scalar setter. Its lifetime, range checking,
invalidation and Inherit behavior already fit these nodes. Built-in Toolbar
labels use the presenter's resolved font size when a named size is active and
the theme font size at Inherit. This preserves zero-initialized and existing
callers. The geometry setter allocates nothing and emits no interaction event.
No reducer, callback timing, animation or disabled behavior changes. Retained
Progress remains determinate in this slice. The separate immediate C
indeterminate, transition and circular APIs retain their current contracts.

Individual setters would duplicate validation and the named enum. Scaling the
Toolbar's input theme or forwarding the value into ordinary children would
implicitly change their independent authoring and could alter how size tokens
resolve inside them. Keep the owned geometry at the visual owner.

Verify the named scale against rendered bounds, Inherit restoration, invalid and
stale handles, retained values, stable Toolbar child sizes and exact existing
activation records. Extend the runnable C preferences view with a size command,
saved state Tag, summary rows and a completion bar. Publish the C scope in
consumer metadata. Foreign builders keep their existing documented subsets.
