// SPDX-License-Identifier: MIT
package cui

import "errors"

// ErrDataTableRowHeadersUnavailable indicates a bridge without row-header layout.
var ErrDataTableRowHeadersUnavailable = errors.New("DataTable row headers require a compatible CUI bridge")

// ErrDataTableRowHeaderEventsUnavailable indicates a bridge without row-header events.
var ErrDataTableRowHeaderEventsUnavailable = errors.New("DataTable row-header events require a compatible CUI bridge")

// DataTableRowHeaderReasonV1 distinguishes activation from a context request.
type DataTableRowHeaderReasonV1 uint8

const (
	DataTableRowHeaderActivateV1 DataTableRowHeaderReasonV1 = 1
	DataTableRowHeaderContextV1  DataTableRowHeaderReasonV1 = 2
)

// DataTableRowHeaderNotificationV1 is a copied interaction from Step. RowKey is
// stable across keyed updates. A header interaction need not change selection.
// EventIndex is relative to Frame and can be absent independently of Source.
// Node can become stale.
type DataTableRowHeaderNotificationV1 struct {
	Handle     Handle
	Node       *Node
	NodeKind   uint32
	Frame      uint64
	Legacy     LegacySnapshotV1
	RowKey     uint32
	Reason     DataTableRowHeaderReasonV1
	Source     ActivationSourceV1
	EventIndex *uint32
}

// ConfigureTableRowHeaders is the fluent form of SetDataTableRowHeaders.
func (n *Node) ConfigureTableRowHeaders(enabled bool, width float32) *Node {
	if n.err == nil {
		n.err = n.SetDataTableRowHeaders(enabled, width)
	}
	return n
}

// CaptureDataTableRowHeaderEvents is the fluent form of SetDataTableRowHeaderEventCapture.
func (n *Node) CaptureDataTableRowHeaderEvents(enabled bool) *Node {
	if n.err == nil {
		n.err = n.SetDataTableRowHeaderEventCapture(enabled)
	}
	return n
}

// OnDataTableRowHeaderEvent is the fluent form of SetDataTableRowHeaderEventHandler.
func (n *Node) OnDataTableRowHeaderEvent(handler func(DataTableRowHeaderNotificationV1)) *Node {
	if n.err == nil {
		n.err = n.SetDataTableRowHeaderEventHandler(handler)
	}
	return n
}
