package cui

import "errors"

// NotificationSlotRole identifies the column following the message or the
// separate column for actions.
type NotificationSlotRole uint32

const (
	NotificationSlotBody NotificationSlotRole = iota + 1
	NotificationSlotActions
)

// ErrNotificationSlotsUnavailable indicates that the provider lacks named slots.
var ErrNotificationSlotsUnavailable = errors.New("Notification slots require a newer CUI bridge")

// NotificationSlot creates a Column for one direct Notification child. Use
// ordinary child callbacks and Column styling. An Actions slot and Action
// share the same action position. Author the children before Mount.
func NotificationSlot(key string, role NotificationSlotRole) *Node {
	n := Column(key)
	switch {
	case role != NotificationSlotBody && role != NotificationSlotActions:
		n.err = errors.New("invalid Notification slot role")
	case key == "":
		n.err = errors.New("Notification slot key must be nonempty")
	default:
		n.err = valid(key)
	}
	n.notificationSlot = role
	return n
}

func notificationChildRole(n *Node) NotificationSlotRole {
	if n != nil {
		if n.notificationSlot != 0 {
			return n.notificationSlot
		}
		if n.kind == 4 {
			return NotificationSlotActions
		}
	}
	return 0
}

func (a *App) validateNotificationContent(n, parent *Node, insideSlot bool) error {
	if n.notificationSlot != 0 {
		if parent == nil || parent.kind != 62 {
			return errors.New("Notification slot requires a direct Notification parent")
		}
		supported, err := a.SupportsNotificationSlots()
		if err != nil {
			return err
		}
		if !supported {
			return ErrNotificationSlotsUnavailable
		}
	}
	if insideSlot {
		supported, err := a.SupportsNotificationSlotChild(n)
		if err != nil {
			return err
		}
		if !supported {
			return errors.New("unsupported child inside a Notification slot")
		}
	}
	if n.kind == 62 {
		var seen [3]bool
		for _, child := range n.children {
			role := notificationChildRole(child)
			if role != NotificationSlotBody && role != NotificationSlotActions {
				return errors.New("Notification children require a named slot or one Button")
			}
			if seen[role] {
				return errors.New("Notification accepts one Body and one action position")
			}
			seen[role] = true
		}
	}
	// Derive this on each preflight so an unmounted Button can move to a new owner.
	n.notificationAction = parent != nil && parent.kind == 62 && n.notificationSlot == 0
	if n.notificationAction {
		supported, err := a.SupportsNotificationAction()
		if err != nil {
			return err
		}
		if !supported {
			return ErrNotificationActionUnavailable
		}
	}
	return nil
}
