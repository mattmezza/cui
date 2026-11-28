package cui

import "errors"

// ErrTextChangeCallbacksUnavailable indicates a missing or incompatible
// V1 plain-text notification provider.
var ErrTextChangeCallbacksUnavailable = errors.New("V1 text change callbacks unavailable")

// TextChangeNotificationV1 owns the applied text and its metadata. Node is a
// live wrapper and can become stale after removal or shutdown.
type TextChangeNotificationV1 struct {
	Handle   Handle
	Node     *Node
	NodeKind uint32
	Frame    uint64
	HasFrame bool
	Legacy   LegacySnapshotV1
	Text     string
}

// SetTextChangeHandler observes applied plain text on an Input, Textarea,
// Editor or InputGroup during Dispatch after Step. Passing nil restores
// ordinary Change.
func (n *Node) SetTextChangeHandler(handler func(TextChangeNotificationV1)) error {
	if n == nil || n.removed || !n.supportsTextChangeHandler() {
		return errors.New("text change handler requires a live Input, Textarea, Editor or InputGroup")
	}
	if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
		if handler != nil && !n.app.SupportsTextChangeCallbacks() {
			return ErrTextChangeCallbacksUnavailable
		}
	}
	n.setTextChangeHandler(handler)
	return nil
}

func (n *Node) supportsTextChangeHandler() bool {
	switch n.kind {
	case inputKind, textareaKind, editorKind, inputGroupKind:
		return true
	default:
		return false
	}
}

func (n *Node) setTextChangeHandler(handler func(TextChangeNotificationV1)) {
	if n.app != nil {
		switch {
		case n.textChangeHandler == nil && handler != nil:
			n.app.textChangeHandlers++
		case n.textChangeHandler != nil && handler == nil:
			n.app.textChangeHandlers--
		}
	}
	n.textChangeHandler = handler
}

// OnTextChange is the fluent form of SetTextChangeHandler.
func (n *Node) OnTextChange(handler func(TextChangeNotificationV1)) *Node {
	if n != nil && n.err == nil {
		n.err = n.SetTextChangeHandler(handler)
	}
	return n
}
