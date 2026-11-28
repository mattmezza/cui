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

// SetMenuCommandHandler observes accepted commands from a Menu or DropdownButton.
// Passing nil restores ordinary Change delivery. A DropdownButton's primary
// action keeps its Click handler.
func (n *Node) SetMenuCommandHandler(handler func(MenuCommandNotificationV1)) error {
	if n == nil || n.removed || (n.kind != 41 && n.kind != 23) {
		return errors.New("Menu command handler requires a live Menu or DropdownButton")
	}
	if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
		if handler != nil {
			if err := n.app.requireMenuCommandCallbacks(); err != nil {
				return err
			}
			n.app.menuCommandEvents = true
		}
	}
	n.menuCommandHandler = handler
	return nil
}

// OnMenuCommand is the fluent form of SetMenuCommandHandler. Dispatch calls
// it after Step. Manual polling consumes the same records without invoking it.
func (n *Node) OnMenuCommand(handler func(MenuCommandNotificationV1)) *Node {
	if n.err == nil {
		n.err = n.SetMenuCommandHandler(handler)
	}
	return n
}

func (a *App) requireMenuCommandCallbacks() error {
	supported, err := a.SupportsMenuCommandNotifications()
	if err != nil {
		return err
	}
	if !supported {
		return ErrMenuCommandNotificationsUnavailable
	}
	return nil
}
