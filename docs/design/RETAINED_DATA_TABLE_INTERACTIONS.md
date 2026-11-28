# Retained DataTable interactions checkpoint

The C slice implements the contract below. Python, JavaScript, TypeScript,
Go and Rust provide owning records, manual polling and after-step owner callbacks. This extends the existing
[event contract](COMPONENT_EVENTS_CONTRACT.md) and
[binding inventory](COMPONENT_EVENTS_BINDINGS.md) for retained DataTable. The
immediate [DataTable observers](../TABLE_EVENTS.md) supply actual reducer facts.

| Input operation | Existing retained observation | Opt-in C observation |
| --- | --- | --- |
| Selection | Final changed row key and column in one CHANGE per step. | Previous and applied key pair and operation selection mode in each CHANGE. |
| Sort | Final sort key and direction in one CHANGE per step. | Previous and applied column and direction in each CHANGE. |
| Cell invocation | The applied selection may produce one CHANGE. | Each accepted cell ACTIVATE, including repeated activation of the same cell. |
| Secondary cell or header press | No retained notice. | Each context REQUEST with exact row key, column and area. |
| Viewport and paging | Viewport geometry and a separate opt-in completion edge. | Preserve the existing viewport and paging APIs. |

The retained matrix and interaction state remain bridge-owned. Rows have
32-bit keys and the copied matrix has up to 16 columns. The bridge uses the
existing C observer order during reduction and copies each record into its
bounded app queue. A native frame or step still owns layout and painting.
Bindings dispatch only after step, on the owner thread. Neither reading a
record nor handling it invokes the reducer again. Setters and keyed replacement
produce no interaction records. Replacement preserves the capture setting.

The V1 payload includes a fixed-width tag, a typed value variant and qualified
source and frame-local index. It fits the existing union even on platforms
with four-byte alignment for double. The capture setter is off by default.
Enabling requires a retained DataTable with bound columns. A consumer checks
the new capture symbol and the V1 payload mask before using it.

Use the shared queue so records participate in the existing drain order. An
alternate queue would isolate capacity but duplicate coordination and lifetime
rules. Replacing the summary with per-action changes would change multiplicity
and lose the documented final state. Adding evidence to the summary alone
cannot describe multiple actions or same-cell invocation. The chosen design
adds opted-in records and preserves the summary view. Polling without the new
mask consumes and skips the opted-in records. A modern poll can see both exact
records and summaries, so an app chooses one path for side effects. All records
share the queue limit. On exhaustion the queue keeps its prefix, step reports
CAPACITY and applied UI state survives. A stale owner handle suppresses both
views. No notification callback can veto an applied operation.

Paging retains its separately documented lifecycle. The first capture slice
and its binding decoders, owner callbacks and runnable examples cover the
operations in the matrix. Older providers continue to deliver the established
summary.

## Busy presentation and paging

The retained bridge exposes the existing immediate C loading presentation as an
app-owned boolean. It keeps matrix and selection ownership unchanged and renders
the existing busy status and disabled headers. It cancels in-flight column and
scrollbar gestures on entry. It never produces a new notification. A replacement
matrix keeps the flag. Existing captures and keyed selection restoration continue
to work. The loading and empty statuses use the default presenter unless a custom
status slot is mounted.

A genuine flag transition clears the pending paging latch and unclaimed edge.
This lets a ready step re-arm demand after an accepted completion or retry.
Application requests already claimed remain the application's responsibility.
Using the existing `disabled` flag for this would leave the row cells in place
and omit the busy status. Inferring loading from a paging edge would change
existing behavior for callers that page in the background, so the new state
is explicitly controlled. Python, JS/TS, Go and Rust negotiate the setter
independently. Disabled loading stays usable on older providers.

## Column resizing and movement

The column configuration is an optional retained C slice. The existing table
reducer owns the actual pointer and keyboard changes to copied descriptors.
Width, minimum, maximum, resizability and movability are set per source
column. A valid replacement updates every column atomically. Configuration
preserves the visual order and ends any in-progress resize or reorder. Reset
returns to fixed-width columns in source order. These operations do not emit
interaction records.

Input arrays, cell lookup, selection and sort keep using source column
identity. A column's existing one-based key stays stable even when its
zero-based display index changes. Keyed data replacement with the same column
count preserves the descriptors, display order and in-progress gestures,
and refreshes labels by source index. Use positional replacement for a new
schema with reused positions. A different column count also resets the descriptors. Invalid
replacement leaves the table intact.

Column changes have a separately enabled capture and a separately negotiated
typed payload. A width change copies the previous and applied widths. A move
copies both operation-time display indices. Source and frame-local event index
come from the same reducer as the first capture slice. The queue and overflow
contract are shared. Existing exact interaction and aggregate polling continues
independently. Older polling masks skip column records. Extending the first
payload with new reason codes would require older decoders to handle unknown
variants, so the new payload uses an additive capability bit.

Retained C, Python, JavaScript, TypeScript, Go and Rust support column
geometry. Immediate C retains its typed observers and configuration.
The slot contract below preserves geometry and source identities.

### Pin a displayed prefix

The retained provider pins the first N columns in display order on a bound
table. Zero clears the prefix. This policy reuses the Table model's existing
`fixed_left` flags and its distinct input and clip regions. A list of
arbitrary source keys would need an implicit reorder or reject noncontiguous
selections. A display count changes layout without reordering or renumbering
columns. The model supports movement within either region while preventing
cross-boundary movement.

A changed count cancels horizontal scrollbar dragging and resets the
horizontal offset for the new scrolling region. Vertical scrolling, focus,
selection and sort remain independent. A repeated count is a no-op. An
already-routed column gesture keeps its stable column key and any drop
respects the new boundary. Pinning emits no notification. Actual width and
order changes still use their existing records. Invalid counts and stale handles leave the table unchanged.
A count equal to the column count freezes all columns. A viewport narrower
than the pinned width clips excess content, as in immediate C.

Same-count keyed replacement keeps the pinned prefix and applied order.
Positional replacement or a new column count clears pinning. Resetting
column widths and order keeps the count and pins that many columns in the
restored source order. The optional set/get exports preserve the V1 column
descriptor and its flags. Consumers can probe pinning independently of
column layout and interaction capture.

### Binding conventions

Copy per-source-column layout options when they are set. Read applied
width and display position from the provider. Keyed replacement with the
same column count keeps the live geometry. Positional replacement or a
different column count resets builder and provider geometry together.

Negotiate layout and observation independently so apps can use resize
and reorder without requiring the typed poll. Column changes use a separate
owner handler and share the existing after-step queue with interaction
notifications. Binding records distinguish widths from display indices;
zero-based layout indices and one-based event column keys match C.

## Passive cell and column heading content

A named retained content slot owns an ordinary passive layout subtree at one
stable address. A source column is zero-based and survives display reordering.
Row key zero addresses its column heading. A nonzero row key addresses a body
cell in a keyed matrix. The slot is a direct owned child of the table and is
retired by ordinary recursive removal. The row and column values in the matrix
remain the accessible names and the default paint if no slot has children.
Slots are painted under an inert clip, which preserves the table's focus,
selection, sort, resizer, context and notification paths. The caller owns the
meaning of the visual content and its corresponding matrix text.

Only the mounted column and row windows submit slot content. A keyed update
can make a slot dormant by removing its row, and the same stable address can
return later without constructing a new subtree. A positional body matrix
always uses ordinary cells. Header slots stay attached to their source index
through matrix replacement. Missing source columns keep their slots dormant.
Remove obsolete slots before deliberately reusing a key or source column for
different data. Loading omits body slots together with the rest of the body.

Sparse composition is bounded to 64 slots per table. It avoids per-frame callbacks into
foreign runtimes and avoids allocating widget trees for every cell in a large
snapshot. Existing nodes, text ownership and removal semantics apply. Ordinary
matrix rendering stays on its default path without configured content. Active
controls inside slots would need an explicit policy for cell selection, control
activation and focus navigation. Retained C and all five language builders
expose the same stable addresses. Python, Node and Go validate declarative
slots before mounting. Rust exposes the versioned factory after binding.

### Grouped headings and additional passive regions

A group describes a consecutive band in display order. Each configured level
partitions all displayed columns, and every group lies entirely on one side
of the pinned boundary. Compared with grouping by source column membership,
display spans make resize and reorder work through the existing Table reducer.
Moving a column between two groups changes which band it appears under. A
future source-membership model would require a separate movement policy.

Binding the same columns with a keyed update keeps grouped headings. Positional
updates and changes in column count clear their layout. Updating a pinned count
that would split a configured band fails without changing the table. The C
bridge copies the layout and bounded UTF-8 labels into the existing shared
DataTable allocation budget. Changing layout is silent.

New passive regions use the same owned children, limits and paint hooks as cell
and column heading content. A row heading follows a nonzero row key. Group
content follows the level and index in display-band order. Loading and empty
each have a single address. Accessible names and status flags come from the
table's existing row, group or status semantics. Body slots do not run during
loading. Missing keyed rows or groups leave their slots dormant. This slice
exposes the additional regions and group layout in retained C.

### Body cell Buttons

An inbox needs actions such as Archive or Retry on individual rows. A cell's
own activation still selects or invokes the cell, while activating a button
in that cell should invoke the button. The existing passive content factory
keeps its contract.

The first slice supports one optional Button at a keyed body-cell address.
`cui_bridge_data_table_cell_button_create_v1`
returns a normal retained Button handle for its label, state and appearance.
The address shares the existing sparse capacity and uniqueness limit. Rows and
source columns retain their addresses through reorder, resize and keyed
replacement. A missing row, missing column, positional replacement or loading
state makes the node dormant. Removal releases the handle and frees the address.
The layout uses a compact button within the cell's inner bounds.

Register the Button as a semantic child of the grid cell. Core already routes
clicks and key or accessibility activation to the exact target. The Table
reducer recognizes its own cell and header IDs. A child activation must leave
the grid cursor, selected set and sort intact. Clicking the cell's available
background keeps the existing Table semantics. Wheel and touch pan continue
to address the Table viewport, including gestures that begin on a Button. Use
ordinary Tab order for visible buttons and the existing grid keys for cells.
Use the Button's padded and vertically centered bounds when checking the
viewport and pinned-column edge. Keep fully clipped Buttons out of Tab order
and accessibility activation, including when cell padding is still visible.
Cap the Button height at the inner cell height. Inactive cells and disabled
or hidden ancestors must suppress admission. Omission revokes focus and pending
activation through the existing frame lifecycle.

The bridge queues one Button activation. The typed view copies the table and
button handles, row key, source column key and available input evidence.
The legacy view reports the
ordinary Button Click for the same record. Applications choose one drain.
Neither view changes cell selection or implies a value request. The table's
matrix strings continue to name its cells, and each Button needs its own label.

An opt-in arbitrary interactive subtree would need additional policies for
editing mode, multiple tab stops, keyboard ownership and inline popup
placement. Treat those as later slices. Routing an action through grid cell
activation would lose the Button's identity and conflate invocation with
selection. A selectable command column with one synthetic event per row
would also lose Core focus and activation evidence. The direct Button path
uses existing submission, focus and notification mechanisms.

The retained row-header fixture covers pointer, touch, Tab, keyboard and
targeted accessibility activation. It also covers scrolling over a Button,
disabled and loading cells, keyed row replacement, column reordering and
legacy passive content. The runnable C inbox uses the action through one
notification drain. Language wrappers remain a separate slice.

## Retained selection sets

The retained bridge owns the mutable set and the reducer workspace. The
existing Table reducer continues to implement range selection, toggling,
clearing and activation. Apps opt in with a per-table capacity bounded by
the same 4096-item limit as immediate C. Zero disables multi-selection.
The primary row and column remain available from the existing state query.
Use the copied set query for membership. A primary pair can identify the
most recently operated item even when a modifier toggled it out of the set.

Enabling or disabling clears the selection. Capacity changes while enabled
preserve it when it fits. Positional replacements or a different source
column count clear it and keep the configuration. Same-count keyed updates
keep surviving pairs and preserve a valid anchor. Programmatic configuration
and refresh remain silent. Changing selection mode clears the set and its
anchor as part of the existing reset. A programmatic replacement validates
each bound pair and checks for duplicates in the existing scratch space.
A successful replacement makes the last supplied pair primary and anchors
the next range there. Empty input clears the set. A rejected replacement
preserves the old state.

Exact set observation is an independent opt-in. Copy both canonical spans,
primary pairs and the reducer's original evidence before it reuses scratch.
Sort, cell invocation, context and column changes still use the original
categories, and regular aggregate selection continues to reflect the primary
pair. The scalar exact selection reason is for single selection.

The shared queue is still the dispatch authority. A new collection poll
extends its typed view with caller buffers for both set spans as well as the
existing ButtonGroup output. Existing polls consume and skip the new records.
The original V1 query and layout remain intact. A collection caller can
preserve mixed FIFO order across ordinary and extended records. On short
buffers return the required lengths without consuming the head record or
copying partial output. Closing or removing a table follows the existing
queue ownership and stale-owner rules.

The bridge uses the existing sidecar storage slot, with a distinct payload tag,
so ordinary queue entries and legacy table nodes keep their existing storage
shape. Both mutable set storage and undrained set snapshots have a shared
four-MiB budget per app. Exhausting it reports capacity without rolling back
applied selection. Full entry queues retain their prefix. None of these changes
requires a new input dispatcher or new immediate-mode state ownership.

Python, JavaScript, TypeScript, Go and Rust expose separate capability checks
for live set management and exact set notifications. Python stores frozen
pairs in tuples, and JavaScript and TypeScript use frozen arrays and entries.
Go owns slices, and Rust owns vectors. These clients use the collection poll
for the existing shared interaction stream.
The ordinary ButtonGroup poll remains the fallback when that export is
unavailable. The same dispatch path handles ButtonGroup and the other typed
events alongside set snapshots. The builders can replace the entire set once
the table has bound its data.

A separate FIFO would lose ordering with cell activation and sort. A compact
primary-only change would omit membership changes. Encoding the set in the
legacy JSON would couple exact observation to a lossy aggregate and burden
every old client. A copied typed sidecar keeps the contract explicit and bounds
the cost to opt-in tables and records.
