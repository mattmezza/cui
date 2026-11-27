package cui

import "errors"

// NotificationCardStyle replaces the painted card surface options. Nil fields
// inherit the theme. Colors use numeric 0xRRGGBBAA and width uses logical pixels.
type NotificationCardStyle struct {
	FillRGBA    *uint32
	BorderRGBA  *uint32
	BorderWidth *uint32
	Corners     *CornerRadii
}

// ErrNotificationCardStyleUnavailable indicates that the provider lacks compatible card styling.
var ErrNotificationCardStyleUnavailable = errors.New("Notification card style requires a newer CUI bridge")

type notificationCardStyleWire struct {
	fields, fillRGBA, borderRGBA, borderWidth uint32
	corners                                   CornerRadii
}

func (style NotificationCardStyle) wire() (notificationCardStyleWire, error) {
	var w notificationCardStyleWire
	if style.FillRGBA != nil {
		w.fields |= 1 << 0
		w.fillRGBA = *style.FillRGBA
	}
	if style.BorderRGBA != nil {
		w.fields |= 1 << 1
		w.borderRGBA = *style.BorderRGBA
	}
	if style.BorderWidth != nil {
		if *style.BorderWidth > 4096 {
			return w, errors.New("Notification border width exceeds 4096 logical pixels")
		}
		w.fields |= 1 << 2
		w.borderWidth = *style.BorderWidth
	}
	if style.Corners != nil {
		if !shadowRadii(*style.Corners) {
			return w, errors.New("invalid Notification card corner radius")
		}
		w.fields |= 1 << 3
		w.corners = *style.Corners
	}
	return w, nil
}

// NotificationCardStyle copies a card surface override in a builder chain.
func (n *Node) NotificationCardStyle(style NotificationCardStyle) *Node {
	if n.err == nil {
		n.err = n.SetNotificationCardStyle(&style)
	}
	return n
}

// SetNotificationCardStyle replaces a Notification's copied appearance. Nil
// or an empty style restores current theme defaults.
func (n *Node) SetNotificationCardStyle(style *NotificationCardStyle) error {
	if n == nil || n.removed || n.kind != 62 {
		return errors.New("card style requires a live Notification")
	}
	var wire *notificationCardStyleWire
	if style != nil {
		record, err := style.wire()
		if err != nil {
			return err
		}
		if record.fields != 0 {
			wire = &record
		}
	}
	if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
		if wire != nil || n.notificationCardStyle != nil {
			if err := n.app.applyNotificationCardStyle(n.handle, wire); err != nil {
				return err
			}
		}
	}
	n.notificationCardStyle = wire
	return nil
}
