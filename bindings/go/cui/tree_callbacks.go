package cui

import "errors"

// ErrTreeChangeNotificationsUnavailable indicates a provider without the exact V1 Tree change category.
var ErrTreeChangeNotificationsUnavailable = errors.New("typed Tree changes require a compatible CUI bridge")

// SetTreeChangeHandler observes net selection and expansion after Step.
// Passing nil restores the Tree's and branch Items' ordinary Change handlers.
func (n *Node) SetTreeChangeHandler(handler func(TreeChangeNotificationV1)) error {
	if err := n.checkTreeCallbackNode(); err != nil {
		return err
	}
	if handler != nil && n.app != nil {
		if err := n.app.requireTreeChangeCallbacks(); err != nil {
			return err
		}
		n.app.treeChangeEvents = true
	}
	n.treeChangeHandler = handler
	return nil
}

// SetTreeActivateHandler enables row capture and observes invocations after Step.
// Passing nil restores Item Click delivery and preserves the capture setting.
func (n *Node) SetTreeActivateHandler(handler func(TreeActivationNotificationV1)) error {
	if err := n.checkTreeCallbackNode(); err != nil {
		return err
	}
	if handler != nil {
		if err := n.setTreeRowActivation(true); err != nil {
			return err
		}
		if n.app != nil {
			n.app.treeActivationEvents = true
		}
	}
	n.treeActivateHandler = handler
	return nil
}

// OnTreeChange is the fluent form of SetTreeChangeHandler.
func (n *Node) OnTreeChange(handler func(TreeChangeNotificationV1)) *Node {
	if n.err == nil {
		n.err = n.SetTreeChangeHandler(handler)
	}
	return n
}

// OnTreeActivate is the fluent form of SetTreeActivateHandler.
func (n *Node) OnTreeActivate(handler func(TreeActivationNotificationV1)) *Node {
	if n.err == nil {
		n.err = n.SetTreeActivateHandler(handler)
	}
	return n
}

func (n *Node) checkTreeCallbackNode() error {
	if n == nil || n.removed || n.kind != treeKind {
		return errors.New("Tree callback requires a live Tree")
	}
	if n.app != nil {
		return n.app.check()
	}
	return nil
}

func (a *App) requireTreeChangeCallbacks() error {
	supported, err := a.SupportsTreeChangeNotifications()
	if err != nil {
		return err
	}
	if !supported {
		return ErrTreeChangeNotificationsUnavailable
	}
	return nil
}

func (event TreeChangeNotificationV1) dispatchHandler() func(TreeChangeNotificationV1) {
	if event.Node == nil {
		return nil
	}
	owner := event.Node
	if event.Expansion != nil {
		owner = event.Expansion.TreeNode
	}
	if owner == nil {
		return nil
	}
	return owner.treeChangeHandler
}

func (event TreeActivationNotificationV1) dispatchHandler() func(TreeActivationNotificationV1) {
	if event.Node == nil || event.TreeNode == nil {
		return nil
	}
	return event.TreeNode.treeActivateHandler
}
