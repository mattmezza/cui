package cui

import "errors"

// ErrMenuCommandNotificationsUnavailable means the bridge lacks the Menu command category.
var ErrMenuCommandNotificationsUnavailable = errors.New("typed Menu commands require a compatible CUI bridge")

// MenuCommandNotificationV1 owns the activated Item's historical handle. The
// optional CommandNode resolves that exact generation when it is still live.
// Source is Unknown and EventIndex is nil when the respective evidence is absent.
type MenuCommandNotificationV1 struct {
	Handle        Handle
	Node          *Node
	Frame         uint64
	Legacy        LegacySnapshotV1
	CommandHandle Handle
	CommandNode   *Node
	Source        ActivationSourceV1
	EventIndex    *uint32
}

// MenuNotificationV1 holds either a Menu command or an ordinary value notification.
// Exactly one field is nonnil after a successful poll.
type MenuNotificationV1 struct {
	Value   *ValueNotificationV1
	Command *MenuCommandNotificationV1
}
