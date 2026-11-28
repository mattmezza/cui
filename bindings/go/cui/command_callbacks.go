package cui

import "errors"

// ErrCommandNotificationsUnavailable means the provider lacks the exact V1 Command category.
var ErrCommandNotificationsUnavailable = errors.New("typed Command callbacks require a compatible CUI bridge")

// SetCommandChangeHandler observes Query and Selection after Step. Passing nil
// restores ordinary Command Change delivery.
func (n *Node) SetCommandChangeHandler(handler func(CommandNotificationV1)) error {
	if err := n.checkCommandHandler(handler != nil); err != nil {
		return err
	}
	n.commandChangeHandler = handler
	return nil
}

// SetCommandActivateHandler observes confirmed Items after Step. Passing nil
// restores ordinary Click delivery to the Item.
func (n *Node) SetCommandActivateHandler(handler func(CommandNotificationV1)) error {
	if err := n.checkCommandHandler(handler != nil); err != nil {
		return err
	}
	n.commandActivateHandler = handler
	return nil
}

// OnCommandChange is the fluent form of SetCommandChangeHandler.
func (n *Node) OnCommandChange(handler func(CommandNotificationV1)) *Node {
	if n.err == nil {
		n.err = n.SetCommandChangeHandler(handler)
	}
	return n
}

// OnCommandActivate is the fluent form of SetCommandActivateHandler.
func (n *Node) OnCommandActivate(handler func(CommandNotificationV1)) *Node {
	if n.err == nil {
		n.err = n.SetCommandActivateHandler(handler)
	}
	return n
}

func (n *Node) checkCommandHandler(enable bool) error {
	if n == nil || n.removed || n.kind != commandKind {
		return errors.New("Command callback requires a live Command")
	}
	if n.app == nil {
		return nil
	}
	if err := n.app.check(); err != nil {
		return err
	}
	if enable {
		if err := n.app.requireCommandCallbacks(); err != nil {
			return err
		}
		n.app.commandEvents = true
	}
	return nil
}

func (a *App) requireCommandCallbacks() error {
	supported, err := a.SupportsCommandNotifications()
	if err != nil {
		return err
	}
	if !supported {
		return ErrCommandNotificationsUnavailable
	}
	return nil
}

func (event CommandNotificationV1) dispatchHandler() func(CommandNotificationV1) {
	if event.Node == nil {
		return nil
	}
	if event.Reason == CommandActivateV1 {
		if event.RelatedNode != nil {
			return event.RelatedNode.commandActivateHandler
		}
		return nil
	}
	return event.Node.commandChangeHandler
}
