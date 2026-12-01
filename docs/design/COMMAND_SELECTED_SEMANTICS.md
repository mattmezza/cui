# Command selected-option semantics

Command serializes the legacy checked field at row registration. Its ListBox
Option details currently omit selected. The browser mirror and Linux
AccessKit read the selected field, so neither reports the highlighted option.

Publish the final model highlight to the submitted option under this palette's
list. Resolve the row through the same immediate source path or retained Item
identity used for rendering. Scope the lookup to the current submission and
preserve the option's role, parent, position and pointer action details. This
uses the existing Core semantic read and write calls. It adds no public
surface or retained storage. A cleared, disabled, filtered or not-yet-revealed
result publishes no selected option.

Assigning the flag directly during row composition would catch initial and
programmatic highlights, but keyboard navigation and legacy confirmation
mutations happen later. Two rows could also claim selection in one pass as
pointer entry moves the highlight. Publish after the existing reduction and
callbacks. Preserve legacy checked values, event order, reported payloads,
keyboard focus, layout and paint timing. Submission still owns reveal and
subsequent geometry for a target outside the virtual list. This change
publishes the selected option, separate from an active-descendant relation.

Verify immediate and retained semantic snapshots across navigation,
filtering, programmatic clearing, virtualization and callback-directed
selection. Verify browser aria-selected and native Linux AT-SPI selection
through the existing host adapters on private test sessions.
