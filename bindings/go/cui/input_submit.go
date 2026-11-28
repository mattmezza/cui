package cui

import "errors"

// ErrInputSubmitUnavailable indicates a bridge without retained Submit capture.
var ErrInputSubmitUnavailable = errors.New("Input submit notifications require a compatible CUI bridge")

var errSettingsInputSubmit = errors.New("Submit capture is unavailable for built-in Settings fields")

// InputSubmitNotificationV1 owns the value captured at one eligible Enter.
// Text is nil when unavailable and points to an empty string for an available
// empty value. Modifiers use the ModShift, ModCtrl, ModAlt and ModMeta bits of
// the key identified by EventIndex. Node can become stale after delivery.
type InputSubmitNotificationV1 struct {
	Handle     Handle
	Node       *Node
	NodeKind   uint32
	Frame      uint64
	Legacy     LegacySnapshotV1
	Text       *string
	Source     ActivationSourceV1
	EventIndex *uint32
	Modifiers  *uint32
}

// SetCaptureSubmit enables or disables capture on an Input or InputGroup,
// including a Form's actual field. Capture is off by default. Disabling it
// leaves queued snapshots intact.
func (n *Node) SetCaptureSubmit(enabled bool) error {
	if n == nil || n.removed || !n.acceptsInputSubmit() {
		return errors.New("Submit capture requires a live Input or InputGroup")
	}
	if n.app != nil && (enabled || n.captureSubmit) {
		if err := n.applyCaptureSubmit(enabled); err != nil {
			return err
		}
		if enabled {
			n.app.inputSubmitEvents = true
		}
	}
	n.captureSubmit = enabled
	return nil
}

// CaptureSubmit sets the field's capture using the fluent error convention.
func (n *Node) CaptureSubmit(enabled bool) *Node {
	if n.err == nil {
		n.err = n.SetCaptureSubmit(enabled)
	}
	return n
}

// OnSubmit enables capture and registers a handler invoked during Dispatch
// after Step. Manual polling consumes the same records without calling it.
func (n *Node) OnSubmit(handler func(InputSubmitNotificationV1)) *Node {
	if n.err != nil {
		return n
	}
	if handler == nil {
		n.err = errors.New("OnSubmit requires a handler")
		return n
	}
	if n.err = n.SetCaptureSubmit(true); n.err == nil {
		n.onSubmit = handler
	}
	return n
}
