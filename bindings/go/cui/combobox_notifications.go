package cui

import "errors"

// ErrComboBoxNotificationsUnavailable means the bridge lacks the ComboBox category.
var ErrComboBoxNotificationsUnavailable = errors.New("typed ComboBox notifications require a compatible CUI bridge")

// ComboBoxChangeReason identifies the aggregate that produced a retained change.
type ComboBoxChangeReason uint32

const (
	ComboBoxQueryChange     ComboBoxChangeReason = 1
	ComboBoxSelectionChange ComboBoxChangeReason = 2
)

// ComboBoxChangeNotificationV1 owns the query and historical handles. Node and
// SelectedNode can be nil when their respective handles no longer resolve.
type ComboBoxChangeNotificationV1 struct {
	Handle         Handle
	Node           *Node
	Frame          uint64
	Legacy         LegacySnapshotV1
	Reason         ComboBoxChangeReason
	Query          string
	SelectedHandle Handle
	SelectedNode   *Node
}

// ComboBoxNotificationV1 contains either a ComboBox change or an ordinary
// value notification. Exactly one field is nonnil after a successful poll.
type ComboBoxNotificationV1 struct {
	Value  *ValueNotificationV1
	Change *ComboBoxChangeNotificationV1
}
