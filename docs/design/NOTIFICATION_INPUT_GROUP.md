# InputGroup in retained Notification slots

A Reports card needs to let a user edit a title and apply it without opening a
second surface. A plain Input can already mount in the card. The slot rejects
InputGroup and therefore rules out a field and action that share one frame.

## Existing contract

| Owner | State and lifetime | Result and callback timing |
| --- | --- | --- |
| Notification Body or Actions | The retained tree owns the slot and its descendants. Closing the card preserves the tree. Removing it discards the handles and queued events for those generations. | The card has independent activation and completed-close records. Its exit animation makes card content inert. |
| Retained InputGroup | The node owns the edit buffer and interaction state. The app sets its text, placeholder, optional named size and requested width between steps. Its Items are leaf addons. | Editing yields the existing aggregate Change. Opt-in Enter yields copied Submit records with keyboard evidence. An addon action yields Click on its Item. Dispatch uses the existing bridge FIFO and the immediate editor still reduces during submission. |
| Styled InputGroup | The caller holds the edit model and state. The submitted addon array, text and synchronous handler are borrowed during the call. | The aggregate result reports the last activated addon. The event facade adds per-event notifications and uses the same editor reduction. |

## Compatible implementation

Admit InputGroup under both existing slot roles and admit its Item addons.
Continue to apply the ordinary Item rules, including capacity and leaf-only
ownership. Extend the existing provider capability query. Do not add a public
factory, event category, callback, data transfer or binding method.

In a card, use the available slot width, bounded by the existing inherited
layout limit and a positive authored width. Use the Styled InputGroup width
budget that already fits inferred addons for named sizes and scoped typography.
Expose that budget to the bridge through a private entry point for this host so
the inherited default size also fits. A slot with too little space for the
field is omitted. In a horizontal Row, authors still size the group alongside
its siblings. Other retained and immediate groups keep their existing default
width and behavior.

Preserve Change, per-Enter Submit and Item Click. A dismissed card keeps the
last applied text and prevents edits and addon actions during exit. It can reopen
with the same nodes. Closing or removing the card should not dispatch a child
event. The existing input and focus architecture handles these interactions.

An alternative is to put separate Input and Button nodes in a Row. That loses
the shared frame and the existing addon layout and focus rules. Silently
substituting a named size would fit the addons but would change the existing
inherited metrics. Extending the slot admission and reusing the bounded
presentation preserves both.

The deliverable is retained C usage through the existing capability query.
The five language builders keep their existing slot contracts. The older
provider fallback set stays unchanged. No browser gallery API is added.

## Verification

Use the existing Notification fixture and runnable Reports workspace. Exercise
both slot roles, leaf validation and narrow width with the inherited size,
pointer or touch, Enter Submit, targeted addon accessibility activation,
disable and exit, and reopen with the same text. Exercise cleanup, normal
standalone InputGroup and legacy queue entry points. Use the private Linux
test display. Update the human and agent references and verify the generated
SDK source, distributions and manifest.
