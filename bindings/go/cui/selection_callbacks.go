package cui

import "errors"

// ErrSelectionChangeCallbacksUnavailable indicates a missing or incompatible
// V1 selection notification provider.
var ErrSelectionChangeCallbacksUnavailable = errors.New("V1 selection change callbacks unavailable")

// SelectionChangeNotificationV1 holds the applied Item handle and frame.
// Node and SelectedNode are live wrappers. SelectedNode can be nil if the
// Item was removed before delivery, and either wrapper can become stale.
type SelectionChangeNotificationV1 struct {
	Handle         Handle
	Node           *Node
	NodeKind       uint32
	Frame          uint64
	HasFrame       bool
	Legacy         LegacySnapshotV1
	SelectedHandle Handle
	SelectedNode   *Node
}

// SetSelectionChangeHandler observes applied Item selection on a RadioGroup,
// Tabs, Select, single List or Stepper during Dispatch after Step. Passing nil
// restores ordinary Change.
func (n *Node) SetSelectionChangeHandler(handler func(SelectionChangeNotificationV1)) error {
	if n == nil || n.removed || !n.supportsSelectionChangeHandler() {
		return errors.New("selection change handler requires a live RadioGroup, Tabs, Select, List or Stepper")
	}
	if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
		if handler != nil && !n.app.SupportsSelectionChangeCallbacks() {
			return ErrSelectionChangeCallbacksUnavailable
		}
	}
	n.setSelectionChangeHandler(handler)
	return nil
}

func (n *Node) setSelectionChangeHandler(handler func(SelectionChangeNotificationV1)) {
	if n.app != nil {
		switch {
		case n.selectionChangeHandler == nil && handler != nil:
			n.app.selectionChangeHandlers++
		case n.selectionChangeHandler != nil && handler == nil:
			n.app.selectionChangeHandlers--
		}
	}
	n.selectionChangeHandler = handler
}

// OnSelectionChange is the fluent form of SetSelectionChangeHandler.
func (n *Node) OnSelectionChange(handler func(SelectionChangeNotificationV1)) *Node {
	if n != nil && n.err == nil {
		n.err = n.SetSelectionChangeHandler(handler)
	}
	return n
}
