package cui

import (
	"errors"
	"strings"
	"unicode/utf8"
)

// NotificationCloseStyle replaces the built-in Close button's appearance.
// Nil fields inherit defaults. Colors use numeric 0xRRGGBBAA.
type NotificationCloseStyle struct {
	FillRGBA, HoverRGBA, PressedRGBA, IconRGBA, FocusRGBA *uint32
	Cursor                                                *Cursor
	FocusMode                                             *ButtonFocusMode
	Corners                                               *CornerRadii
	// Icon is an embedded SVG catalog name or path of at most 63 UTF-8 bytes.
	Icon *string
}

// ErrNotificationCloseStyleUnavailable indicates that the provider lacks compatible Close styling.
var ErrNotificationCloseStyleUnavailable = errors.New("Notification Close style requires a newer CUI bridge")

type notificationCloseStyleWire struct {
	fields, cursor, focusMode uint32
	colors                    [5]uint32
	corners                   CornerRadii
	icon                      string
}

func (style NotificationCloseStyle) wire() (notificationCloseStyleWire, error) {
	var w notificationCloseStyleWire
	for i, color := range []*uint32{style.FillRGBA, style.HoverRGBA, style.PressedRGBA, style.IconRGBA, style.FocusRGBA} {
		if color != nil {
			w.fields |= 1 << i
			w.colors[i] = *color
		}
	}
	if style.Cursor != nil {
		if *style.Cursor > CursorHelp {
			return w, errors.New("invalid Notification Close cursor")
		}
		w.fields |= 1 << 5
		w.cursor = uint32(*style.Cursor)
	}
	if style.FocusMode != nil {
		if *style.FocusMode > ButtonFocusOuterRing {
			return w, errors.New("invalid Notification Close focus mode")
		}
		w.fields |= 1 << 6
		w.focusMode = uint32(*style.FocusMode)
	}
	if style.Corners != nil {
		if !shadowRadii(*style.Corners) {
			return w, errors.New("invalid Notification Close corner radius")
		}
		w.fields |= 1 << 7
		w.corners = *style.Corners
	}
	if style.Icon != nil {
		icon := *style.Icon
		if len(icon) == 0 || len(icon) > 63 || strings.IndexByte(icon, 0) >= 0 || !utf8.ValidString(icon) {
			return w, errors.New("Notification Close icon requires 1 to 63 UTF-8 bytes without NUL")
		}
		w.fields |= 1 << 8
		w.icon = icon
	}
	return w, nil
}

// NotificationCloseStyle copies a Close appearance override in a builder chain.
func (n *Node) NotificationCloseStyle(style NotificationCloseStyle) *Node {
	if n.err == nil {
		n.err = n.SetNotificationCloseStyle(&style)
	}
	return n
}

// SetNotificationCloseStyle replaces the Close appearance. Nil or an empty
// style restores the defaults.
func (n *Node) SetNotificationCloseStyle(style *NotificationCloseStyle) error {
	if n == nil || n.removed || n.kind != 62 {
		return errors.New("Close style requires a live Notification")
	}
	var wire *notificationCloseStyleWire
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
		if wire != nil || n.notificationCloseStyle != nil {
			if err := n.app.applyNotificationCloseStyle(n.handle, wire); err != nil {
				return err
			}
		}
	}
	n.notificationCloseStyle = wire
	return nil
}
