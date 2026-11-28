// SPDX-License-Identifier: MIT
package cui

import "errors"

// ErrDataTableMultiSelectionUnavailable indicates that the bridge cannot manage selection sets.
var ErrDataTableMultiSelectionUnavailable = errors.New("DataTable multi-selection requires a compatible CUI bridge")

// ErrDataTableSelectionSetEventsUnavailable indicates that exact selection-set capture is unavailable.
var ErrDataTableSelectionSetEventsUnavailable = errors.New("DataTable selection-set notifications require a compatible CUI bridge")

// DataTableSelectionPair addresses one row, source column or cell. RowKey is
// zero in column mode. Column is one-based and zero in row mode.
type DataTableSelectionPair struct {
	RowKey, Column uint32
}

// DataTableSelectionSetNotificationV1 is one applied multi-selection change.
// Previous and Value are independent copies sorted by source key. Primary
// pairs can be zero or outside their set. EventIndex is relative to Frame and
// is optional independently of Source. Node can become stale.
type DataTableSelectionSetNotificationV1 struct {
	Handle                   Handle
	Node                     *Node
	NodeKind                 uint32
	Frame                    uint64
	Legacy                   LegacySnapshotV1
	Mode                     TableSelectionMode
	PreviousPrimary, Primary DataTableSelectionPair
	Previous, Value          []DataTableSelectionPair
	Source                   ActivationSourceV1
	EventIndex               *uint32
}

const dataTableSelectionLimit = 4096

func (pair DataTableSelectionPair) valid(mode TableSelectionMode, columns uint32) bool {
	return pair.Column <= columns && (pair.RowKey != 0) == (mode != SelectColumns) &&
		(pair.Column != 0) == (mode != SelectRows)
}

// ConfigureTableMultiSelection is the fluent form of SetDataTableMultiSelection.
func (n *Node) ConfigureTableMultiSelection(capacity uint32) *Node {
	if n.err == nil {
		n.err = n.SetDataTableMultiSelection(capacity)
	}
	return n
}

// CaptureDataTableSelectionSets is the fluent form of SetDataTableSelectionSetCapture.
func (n *Node) CaptureDataTableSelectionSets(enabled bool) *Node {
	if n.err == nil {
		n.err = n.SetDataTableSelectionSetCapture(enabled)
	}
	return n
}

// OnDataTableSelectionSet is the fluent form of SetDataTableSelectionSetHandler.
func (n *Node) OnDataTableSelectionSet(handler func(DataTableSelectionSetNotificationV1)) *Node {
	if n.err == nil {
		n.err = n.SetDataTableSelectionSetHandler(handler)
	}
	return n
}

func (pair DataTableSelectionPair) before(other DataTableSelectionPair) bool {
	return pair.RowKey < other.RowKey || (pair.RowKey == other.RowKey && pair.Column < other.Column)
}

func (n *Node) validateDataTableSelectionPairs(pairs []DataTableSelectionPair, checkKeys bool) error {
	var rowKeys map[uint32]bool
	if checkKeys && n.tableRowKeys != nil {
		rowKeys = make(map[uint32]bool, len(n.tableRowKeys))
		for _, key := range n.tableRowKeys {
			rowKeys[key] = true
		}
	}
	seen := make(map[DataTableSelectionPair]bool, len(pairs))
	for _, pair := range pairs {
		if !pair.valid(TableSelectionMode(n.tableSelectionMode), uint32(len(n.tableHeaders))) {
			return errors.New("selection pair must match the DataTable mode")
		}
		if checkKeys && pair.RowKey != 0 && ((rowKeys != nil && !rowKeys[pair.RowKey]) ||
			(rowKeys == nil && pair.RowKey > uint32(len(n.tableRows)))) {
			return errors.New("selection pair refers to an unbound row key")
		}
		if seen[pair] {
			return errors.New("DataTable selection pairs must be distinct")
		}
		seen[pair] = true
	}
	return nil
}
