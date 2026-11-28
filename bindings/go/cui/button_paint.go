package cui

import "errors"

// ButtonPaintPhase selects one retained Button paint layer.
type ButtonPaintPhase uint32

const (
	ButtonPaintInstance ButtonPaintPhase = iota
	ButtonPaintHover
	ButtonPaintActive
	ButtonPaintSelected
	ButtonPaintDisabled
	ButtonPaintFocus
)

// ButtonPaint replaces only the present fields. Colors use 0xRRGGBBAA.
// Nil fields inherit. An explicit empty Shadows slice suppresses inherited
// shadows. A zero ButtonPaint clears the whole phase. Explicit Corners win
// over a uniform Radius in the same phase.
type ButtonPaint struct {
	BackgroundRGBA *uint32
	BorderRGBA     *uint32
	ForegroundRGBA *uint32
	Radius         *float64
	Corners        *CornerRadii
	Opacity        *float64
	Shadows        []BoxShadow
}

var ErrButtonPaintUnavailable = errors.New("Button paint requires cui_bridge_button_set_paint_v1")

// ButtonPaint copies one phase, before or after Mount, and records errors for Err.
func (n *Node) ButtonPaint(phase ButtonPaintPhase, paint ButtonPaint) *Node {
	if n != nil && n.err == nil {
		n.err = n.SetButtonPaint(phase, paint)
	}
	return n
}
