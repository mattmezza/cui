// SPDX-License-Identifier: MIT
package cui

import "errors"

// ErrDataTableInteractionsUnavailable means the provider cannot capture and
// deliver exact DataTable operations. The ordinary table summaries still work.
var ErrDataTableInteractionsUnavailable = errors.New("DataTable interactions require a compatible CUI bridge")

// ErrDataTableContentUnavailable means the provider lacks the passive content factory.
var ErrDataTableContentUnavailable = errors.New("DataTable content requires a compatible CUI bridge")

type dataTableContentAddress struct {
	row, column uint32
}

// DataTableContent creates a passive Row to mount directly under a DataTable.
// Use the stable row key, or zero for a heading, and a zero-based source column.
// Its children paint inside the cell. The matrix still supplies the accessible name.
func DataTableContent(key string, rowKey, sourceColumn uint32) *Node {
	node := Row(key)
	node.tableContent = &dataTableContentAddress{row: rowKey, column: sourceColumn}
	if key == "" {
		node.err = errors.New("DataTable content requires a key")
	}
	return node
}

// ErrDataTableLoadingUnavailable means the provider lacks the busy-state setter.
var ErrDataTableLoadingUnavailable = errors.New("DataTable loading requires a compatible CUI bridge")

// TableLoading is the fluent form of SetDataTableLoading.
func (n *Node) TableLoading(loading bool) *Node {
	if n.err == nil {
		n.err = n.SetDataTableLoading(loading)
	}
	return n
}

// DataTableSortDirectionV1 describes an observed sort state.
type DataTableSortDirectionV1 uint8

const (
	DataTableSortDefaultV1 DataTableSortDirectionV1 = iota
	DataTableSortAscendingV1
	DataTableSortDescendingV1
)

// DataTableContextAreaV1 identifies the target of a context request.
type DataTableContextAreaV1 uint8

const (
	DataTableContextCellV1 DataTableContextAreaV1 = iota + 1
	DataTableContextColumnHeaderV1
)

// DataTableSelectionChangeV1 is one applied selection transition.
// Row fields are stable keys. Zero means no row or column.
type DataTableSelectionChangeV1 struct {
	PreviousRowKey, RowKey uint32
	PreviousColumn, Column uint8
	Mode                   TableSelectionMode
}

// DataTableSortChangeV1 is one applied sort transition. The app owns row
// ordering and can rebind its keyed rows using this state.
type DataTableSortChangeV1 struct {
	PreviousColumn, Column       uint8
	PreviousDirection, Direction DataTableSortDirectionV1
}

// DataTableCellActivationV1 invokes one body cell.
type DataTableCellActivationV1 struct {
	RowKey uint32
	Column uint8
}

// DataTableContextRequestV1 asks the app to show context actions. RowKey is
// zero for a column header.
type DataTableContextRequestV1 struct {
	RowKey uint32
	Column uint8
	Area   DataTableContextAreaV1
}

// DataTableInteractionNotificationV1 owns one operation from a completed Step.
// Exactly one of Selection, Sort, Activation and Context is present. Columns
// are one-based, Node can become stale and EventIndex is relative to Frame.
// A nil EventIndex and an unknown Source represent independent missing evidence.
// Legacy holds only structural wire metadata. Exact operations have no legacy event.
type DataTableInteractionNotificationV1 struct {
	Handle     Handle
	Node       *Node
	NodeKind   uint32
	Frame      uint64
	Legacy     LegacySnapshotV1
	Source     ActivationSourceV1
	EventIndex *uint32
	Selection  *DataTableSelectionChangeV1
	Sort       *DataTableSortChangeV1
	Activation *DataTableCellActivationV1
	Context    *DataTableContextRequestV1
}

// CaptureDataTableInteractions is the fluent form of
// SetDataTableInteractionCapture.
func (n *Node) CaptureDataTableInteractions(enabled bool) *Node {
	if n.err == nil {
		n.err = n.SetDataTableInteractionCapture(enabled)
	}
	return n
}

// OnDataTableInteraction is the fluent form of SetDataTableInteractionHandler.
func (n *Node) OnDataTableInteraction(handler func(DataTableInteractionNotificationV1)) *Node {
	if n.err == nil {
		n.err = n.SetDataTableInteractionHandler(handler)
	}
	return n
}
