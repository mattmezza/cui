# Composed Settings item descriptions

The frozen Settings guide demonstrates a Markdown description beside an
ordinary field. Today CUI renders plain text there. Replacing the whole item
can render Markdown, but then the application has to rebuild the standard
field, layout, reset and observation.

Add an opt-in content argument to a new Settings entry point that shares the
existing event result and handler. Keep the exported descriptor layouts and
legacy entry points. The content argument contains an optional description
renderer and borrowed userdata. Its context carries the existing render
options with original indices, the plain fallback text, and the width
budget of the description column. Give the description a stable part ID
distinct from the field. The default theme copy uses the same muted text
defaults as a plain description.

The callback runs once for each standard item submitted to the current page
and filter. It can submit content even when the plain text is empty. Returning
false selects the existing description. Return false before adding any
elements. The callback mounts content in the same clipped and dimmed row.
It receives disabled state and is responsible for disabling interactive
children in disabled rows, as with the custom field renderer. It must balance
its boxes and may use child widgets without recursively submitting its
Settings owner. The field is submitted next through the existing path.
There is no new dispatch, state owner or event. A description alone does not
affect item search, navigation or resets. Supply a readable plain description
for search and fallback, and keywords for additional search terms.

Use the current inner content width for stacked rows. In horizontal rows
the supplied width is a cap because the following field also participates in
layout. A callback that needs a known width for measured content can opt into
a vertical item. Use the existing TextView parser with small caller-owned
buffers and parse on initialization or source changes, outside Settings
submission. Neither the Settings content hook nor the example adds allocation
or URL transport. The example uses emphasis and an inline code token without
link handlers. Custom interactive content uses its own component event API.

Test direct C fallback, filtered and disabled rows, callback/field order,
scope ID and width, actual Markdown draw style and rendered semantics, and
continued typed field changes. Exercise the copyable example in headless
Chromium. Retained C and the foreign builders retain their existing Settings
subset. Keep those omissions explicit until their descriptions have an ownable
content model.
