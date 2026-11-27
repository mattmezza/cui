package cui

import "errors"

// ErrInputLayoutUnavailable means the provider predates retained Input options.
var ErrInputLayoutUnavailable = errors.New("Input options require cui_bridge_input_configure_layout_v1 and cui_bridge_input_set_placeholder_v1")

// InputTextAlign controls the alignment of the value and the placeholder.
type InputTextAlign uint32

const (
	InputAlignStart InputTextAlign = iota
	InputAlignCenter
	InputAlignEnd
)

// InputLayout describes single-line retained Input presentation.
// Width -1 fills the available space and zero uses 280 logical pixels.
// Height zero follows DesignSize. ReadOnly still allows selecting text.
type InputLayout struct {
	Width, Height float32
	DesignSize    DesignSize
	TextAlign     InputTextAlign
	ReadOnly      bool
}

// SetInputLayout copies replacement options. Nil restores the defaults and
// leaves the placeholder in place. Settings text fields use their own layout.
func (n *Node) SetInputLayout(layout *InputLayout) error {
	if n.kind != inputKind || n.removed {
		return errors.New("Input layout requires a live Input")
	}
	if layout != nil {
		next := *layout
		if !finite(next.Width) || (next.Width != -1 && next.Width < 0) || next.Width > 4096 ||
			!finite(next.Height) || next.Height < 0 || next.Height > 4096 {
			return errors.New("invalid Input dimensions")
		}
		if next.DesignSize < Inherit || next.DesignSize > Size9XL || next.TextAlign > InputAlignEnd {
			return errors.New("invalid Input size or alignment")
		}
		layout = &next
		if next == (InputLayout{}) {
			layout = nil
		}
	}
	if n.app != nil && (layout != nil || n.inputLayout != nil) {
		if err := n.configureInputLayout(layout); err != nil {
			return err
		}
	}
	n.inputLayout = layout
	return nil
}

// InputLayout copies options using the fluent builder's error convention.
func (n *Node) InputLayout(layout *InputLayout) *Node {
	if n.err == nil {
		n.err = n.SetInputLayout(layout)
	}
	return n
}

// SetPlaceholder copies an Input hint. Empty text clears it.
func (n *Node) SetPlaceholder(text string) error {
	if n.kind != inputKind || n.removed {
		return errors.New("placeholder requires a live Input")
	}
	if err := valid(text); err != nil {
		return err
	}
	if n.app != nil && (text != "" || n.inputHint != "") {
		if err := n.configureInputPlaceholder(text); err != nil {
			return err
		}
	}
	n.inputHint = text
	return nil
}

// Placeholder sets the hint using the fluent builder's error convention.
func (n *Node) Placeholder(text string) *Node {
	if n.err == nil {
		n.err = n.SetPlaceholder(text)
	}
	return n
}
