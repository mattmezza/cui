# DataTable header groups and summary footer

The frozen DataTable delegate supports a customized header container, grouped
headings, heading cells and a trailing column. The source does not specify a
dedicated footer. CUI adds a summary footer for applications that need totals
or status visible while the body scrolls.

The existing Base and Styled C paths expose the data row count and one-based
indices of data rows. Leaf and grouped column headings are direct children of
the Grid. That metadata and the existing by-value options, event timing,
column identities and body viewport geometry form the compatibility baseline.
Adding fields to those by-value options or changing counts for existing
applications would break that contract.

Add an opt-in Styled presentation passed by pointer to new entry points for
the ordinary, scalar event and selection-set paths. The header and body are
Rowgroups. Every visible grouped and leaf header belongs to its own Row.
Group headings expose the span, and the optional numbered row-header lane
occupies the first semantic column. Grid counts and indices include header rows
and an optional footer row. Virtualization retains logical indices. Selection,
reveal, sorting, scroll and paging results still use only model rows and columns.
Existing column, row-header and cell IDs remain stable. Base keeps its narrow
submission contract. Allow a background override across the header lanes.

The optional footer is a fixed-height full-width Rowgroup, Row and read-only
Gridcell spanning the semantic columns. It appears below the horizontal
scrollbar and uses an explicit accessible summary label. An optional synchronous
callback can paint passive replacement content in its clipped box. It uses
submission-borrowed userdata and does not register a handler. The footer adds
height outside the body viewport and has no sort, focus, selection or paging
actions. Empty and loading matrices can still show a summary.
A named retained footer Row uses the existing bounded passive-slot ownership.
Its copied text supplies the semantic summary. Removing it restores the legacy
retained presentation. Foreign facades keep their current coverage.

Verify hierarchy, full counts and indices, group spans, native heading and
body input, fixed footer geometry, disabled/loading, legacy callback ordering
and a real headless gallery. Publish the distinction between the shared Core
snapshot and host-specific screen reader support.
