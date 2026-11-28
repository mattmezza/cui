package cui

import "errors"

// ErrScalarChangeCallbacksUnavailable indicates a missing or incompatible
// V1 scalar notification provider.
var ErrScalarChangeCallbacksUnavailable = errors.New("V1 scalar change callbacks unavailable")

// ScalarChangeNotificationV1 owns the applied value and its metadata.
// Node is a live wrapper and can become stale after removal or shutdown.
type ScalarChangeNotificationV1 struct {
	Handle   Handle
	Node     *Node
	NodeKind uint32
	Frame    uint64
	HasFrame bool
	Legacy   LegacySnapshotV1
	Value    float64
}

// SetScalarChangeHandler observes the applied value of a Slider, NumberInput,
// Rating or Pagination during dispatch after Step. Passing nil restores
// ordinary Change.
func (n *Node) SetScalarChangeHandler(handler func(ScalarChangeNotificationV1)) error {
	if n == nil || n.removed || !n.supportsScalarChangeHandler() {
		return errors.New("scalar change handler requires a live Slider, NumberInput, Rating or Pagination")
	}
	if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
		if handler != nil && !n.app.SupportsScalarChangeCallbacks() {
			return ErrScalarChangeCallbacksUnavailable
		}
	}
	n.setScalarChangeHandler(handler)
	return nil
}

func (n *Node) supportsScalarChangeHandler() bool {
	switch n.kind {
	case sliderKind, numberInputKind, ratingKind, paginationKind:
		return true
	default:
		return false
	}
}

func (n *Node) setScalarChangeHandler(handler func(ScalarChangeNotificationV1)) {
	if n.app != nil {
		switch {
		case n.scalarChangeHandler == nil && handler != nil:
			n.app.scalarChangeHandlers++
		case n.scalarChangeHandler != nil && handler == nil:
			n.app.scalarChangeHandlers--
		}
	}
	n.scalarChangeHandler = handler
}

// OnScalarChange is the fluent form of SetScalarChangeHandler.
func (n *Node) OnScalarChange(handler func(ScalarChangeNotificationV1)) *Node {
	if n != nil && n.err == nil {
		n.err = n.SetScalarChangeHandler(handler)
	}
	return n
}
