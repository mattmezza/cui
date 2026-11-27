package cui

import "errors"

var ErrNotificationActionUnavailable = errors.New("Notification action requires a newer CUI bridge")

// Action adds the Notification's single ordinary Button. Its click callback leaves
// the Notification open. Removing the Notification removes the Button too.
func (n *Node) Action(button *Node) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 62 || button == nil || button.kind != 4 {
		n.err = errors.New("Notification Action requires one Button")
		return n
	}
	for _, child := range n.children {
		if notificationChildRole(child) != NotificationSlotBody {
			n.err = errors.New("Notification accepts one action position")
			return n
		}
	}
	return n.Children(button)
}

var ErrNotificationAutoHideUnavailable = errors.New("Notification auto-hide requires a newer CUI bridge")
