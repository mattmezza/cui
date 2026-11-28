package cui

import "errors"

// ErrBooleanChangeCallbacksUnavailable indicates a missing or incompatible
// initial V1 notification provider.
var ErrBooleanChangeCallbacksUnavailable = errors.New("V1 boolean change callbacks unavailable")

// BooleanChangeNotificationV1 owns the value applied by a Checkbox, Switch or
// Toggle. Node is a live wrapper and can become stale after removal or shutdown.
type BooleanChangeNotificationV1 struct {
	Handle   Handle
	Node     *Node
	NodeKind uint32
	Frame    uint64
	HasFrame bool
	Legacy   LegacySnapshotV1
	Value    bool
}

// SetBooleanChangeHandler observes an applied boolean during dispatch after Step.
// Passing nil restores ordinary Change. The handler cannot reject the change.
func (n *Node) SetBooleanChangeHandler(handler func(BooleanChangeNotificationV1)) error {
	if n == nil || n.removed || (n.kind != checkboxKind && n.kind != switchKind && n.kind != toggleKind) {
		return errors.New("boolean change handler requires a live Checkbox, Switch or Toggle")
	}
	if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
		if handler != nil {
			if !n.app.SupportsBooleanChangeCallbacks() {
				return ErrBooleanChangeCallbacksUnavailable
			}
			n.app.booleanChangeEvents = true
		}
	}
	n.booleanChangeHandler = handler
	return nil
}

// OnBooleanChange is the fluent form of SetBooleanChangeHandler.
func (n *Node) OnBooleanChange(handler func(BooleanChangeNotificationV1)) *Node {
	if n != nil && n.err == nil {
		n.err = n.SetBooleanChangeHandler(handler)
	}
	return n
}
