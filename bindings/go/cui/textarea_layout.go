package cui

import "errors"

// ErrTextareaLayoutUnavailable means the loaded provider predates Textarea layout V1.
var ErrTextareaLayoutUnavailable = errors.New("Textarea options require cui_bridge_textarea_configure_layout_v1")

// TextareaLayout describes the retained viewport and editing policy.
// Width -1 fills the available space and zero uses 280 logical pixels.
// Height zero sizes by rows. Zero Rows uses three when AutoGrow is off.
// With AutoGrow, zero MinRows uses one. Zero MaxRows uses ten or MinRows,
// whichever is greater.
// NoIndent makes Tab move focus. ReadOnly still allows selecting text.
type TextareaLayout struct {
	Width, Height                        float32
	Rows, MinRows, MaxRows               uint32
	AutoGrow, NoWrap, ReadOnly, NoIndent bool
}

// SetTextareaLayout copies replacement options. Nil restores default layout.
// Successful calls preserve text, selection, history and pending edit events.
func (n *Node) SetTextareaLayout(layout *TextareaLayout) error {
	if n.kind != textareaKind || n.removed {
		return errors.New("Textarea layout requires a live Textarea")
	}
	if layout != nil {
		next := *layout
		if !finite(next.Width) || (next.Width != -1 && next.Width < 0) || next.Width > 4096 ||
			!finite(next.Height) || next.Height < 0 || next.Height > 4096 {
			return errors.New("invalid Textarea dimensions")
		}
		if next.Rows > 512 || next.MinRows > 512 || next.MaxRows > 512 ||
			(next.MaxRows != 0 && next.MaxRows < next.MinRows) {
			return errors.New("invalid Textarea row counts")
		}
		layout = &next
	}
	if n.app != nil && (layout != nil || n.textareaLayout != nil) {
		if err := n.configureTextareaLayout(layout); err != nil {
			return err
		}
	}
	n.textareaLayout = layout
	return nil
}

// TextareaLayout copies options using the fluent builder's error convention.
func (n *Node) TextareaLayout(layout *TextareaLayout) *Node {
	if n.err == nil {
		n.err = n.SetTextareaLayout(layout)
	}
	return n
}
