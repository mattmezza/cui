// SPDX-License-Identifier: MIT
package cui

import "errors"

// ErrDataTableColumnsUnavailable indicates a bridge without column layout controls.
var ErrDataTableColumnsUnavailable = errors.New("DataTable column layout requires a compatible CUI bridge")

// ErrDataTableColumnPinningUnavailable indicates a bridge without pinned columns.
var ErrDataTableColumnPinningUnavailable = errors.New("DataTable column pinning requires a compatible CUI bridge")

// ErrDataTableColumnEventsUnavailable indicates a bridge without typed column changes.
var ErrDataTableColumnEventsUnavailable = errors.New("DataTable column events require a compatible CUI bridge")

// DataTableColumnLayout describes a single source column. A zero maximum
// allows widths up to 65536. A non-movable column limits adjacent moves.
type DataTableColumnLayout struct {
	Width, Minimum, Maximum float32
	Resizable, Movable      bool
}

// DataTableColumnState is the applied layout and its zero-based display position.
type DataTableColumnState struct {
	Layout       DataTableColumnLayout
	DisplayIndex uint32
}

// DataTableColumnWidthV1 is an applied resize.
type DataTableColumnWidthV1 struct {
	PreviousWidth, Width float32
}

// DataTableColumnMoveV1 is an applied move with zero-based display indices.
type DataTableColumnMoveV1 struct {
	PreviousIndex, Index uint32
}

// DataTableColumnNotificationV1 owns one applied column change from Step.
// Column is a stable, one-based source key. Exactly one of Width and Move
// is present. EventIndex is relative to Frame and can be absent independently
// of Source. Node can become stale.
type DataTableColumnNotificationV1 struct {
	Handle     Handle
	Node       *Node
	NodeKind   uint32
	Frame      uint64
	Legacy     LegacySnapshotV1
	Column     uint8
	Source     ActivationSourceV1
	EventIndex *uint32
	Width      *DataTableColumnWidthV1
	Move       *DataTableColumnMoveV1
}

func validDataTableColumn(col DataTableColumnLayout) bool {
	maximum := col.Maximum
	if maximum == 0 {
		maximum = 65536
	}
	return col.Minimum >= 0 && maximum <= 65536 &&
		col.Width >= max(16, col.Minimum) && col.Width <= maximum
}

// ConfigureTableColumns is the fluent form of SetDataTableColumns.
func (n *Node) ConfigureTableColumns(columns []DataTableColumnLayout) *Node {
	if n.err == nil {
		n.err = n.SetDataTableColumns(columns)
	}
	return n
}

// PinTableColumns freezes the first count columns in display order. Zero unpins all.
func (n *Node) PinTableColumns(count uint32) *Node {
	if n.err == nil {
		n.err = n.SetDataTablePinnedColumnCount(count)
	}
	return n
}

// CaptureDataTableColumnEvents is the fluent form of SetDataTableColumnEventCapture.
func (n *Node) CaptureDataTableColumnEvents(enabled bool) *Node {
	if n.err == nil {
		n.err = n.SetDataTableColumnEventCapture(enabled)
	}
	return n
}

// OnDataTableColumnEvent is the fluent form of SetDataTableColumnEventHandler.
func (n *Node) OnDataTableColumnEvent(handler func(DataTableColumnNotificationV1)) *Node {
	if n.err == nil {
		n.err = n.SetDataTableColumnEventHandler(handler)
	}
	return n
}
