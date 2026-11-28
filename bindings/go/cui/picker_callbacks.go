package cui

import "errors"

// ErrPickerCallbacksUnavailable indicates that the bridge cannot dispatch an
// opted-in date, time or color category.
var ErrPickerCallbacksUnavailable = errors.New("typed picker callbacks unavailable")

type pickerCallbackMask uint32

type pickerCallbacks struct {
	date  func(DateChangeNotificationV1)
	time  func(TimeChangeNotificationV1)
	color func(ColorChangeNotificationV1)
}

func (callbacks pickerCallbacks) categories() pickerCallbackMask {
	var mask pickerCallbackMask
	if callbacks.date != nil {
		mask |= pickerDateMask
	}
	if callbacks.time != nil {
		mask |= pickerTimeMask
	}
	if callbacks.color != nil {
		mask |= pickerColorMask
	}
	return mask
}

func (n *Node) preparePickerCallback(category pickerCallbackMask, set bool) error {
	if n.app == nil {
		return nil
	}
	if err := n.app.check(); err != nil {
		return err
	}
	if set {
		if err := n.app.requirePickerCallbacks(category); err != nil {
			return err
		}
		n.app.pickerEvents |= category
	}
	return nil
}

// SetDateChangeHandler observes Calendar or DatePicker dates after Step.
// Passing nil restores ordinary Change.
func (n *Node) SetDateChangeHandler(handler func(DateChangeNotificationV1)) error {
	if n == nil || n.removed || (n.kind != calendarKind && n.kind != datePickerKind) {
		return errors.New("date callback requires a live Calendar or DatePicker")
	}
	if err := n.preparePickerCallback(pickerDateMask, handler != nil); err != nil {
		return err
	}
	n.pickerCallbacks.date = handler
	return nil
}

// OnDateChange is the fluent form of SetDateChangeHandler.
func (n *Node) OnDateChange(handler func(DateChangeNotificationV1)) *Node {
	if n != nil && n.err == nil {
		n.err = n.SetDateChangeHandler(handler)
	}
	return n
}

// SetTimeValueChangeHandler observes default TimeField values after Step.
// Passing nil restores ordinary Change. Configured localized TimeFields have
// their own OnTimeFieldChange handler.
func (n *Node) SetTimeValueChangeHandler(handler func(TimeChangeNotificationV1)) error {
	if n == nil || n.removed || n.kind != timeFieldKind || n.timeLocalized != nil {
		return errors.New("time callback requires a live default TimeField")
	}
	if err := n.preparePickerCallback(pickerTimeMask, handler != nil); err != nil {
		return err
	}
	n.pickerCallbacks.time = handler
	return nil
}

// OnTimeValueChange is the fluent form of SetTimeValueChangeHandler.
func (n *Node) OnTimeValueChange(handler func(TimeChangeNotificationV1)) *Node {
	if n != nil && n.err == nil {
		n.err = n.SetTimeValueChangeHandler(handler)
	}
	return n
}

// SetColorChangeHandler observes ColorPicker RGBA values after Step.
// Passing nil restores ordinary Change.
func (n *Node) SetColorChangeHandler(handler func(ColorChangeNotificationV1)) error {
	if n == nil || n.removed || n.kind != colorPickerKind {
		return errors.New("color callback requires a live ColorPicker")
	}
	if err := n.preparePickerCallback(pickerColorMask, handler != nil); err != nil {
		return err
	}
	n.pickerCallbacks.color = handler
	return nil
}

// OnColorChange is the fluent form of SetColorChangeHandler.
func (n *Node) OnColorChange(handler func(ColorChangeNotificationV1)) *Node {
	if n != nil && n.err == nil {
		n.err = n.SetColorChangeHandler(handler)
	}
	return n
}
