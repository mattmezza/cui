package cui

import (
	"errors"
	"slices"
)

// ButtonGroupOrientation controls how direct Buttons are joined.
type ButtonGroupOrientation uint32

const (
	ButtonGroupHorizontal ButtonGroupOrientation = iota
	ButtonGroupVertical
)

// ButtonGroupMode controls how the group responds to Button activation.
type ButtonGroupMode uint32

const (
	ButtonGroupAction ButtonGroupMode = iota
	ButtonGroupSingle
	ButtonGroupMultiple
)

// ButtonGroupSource identifies available evidence for a committed Change.
type ButtonGroupSource uint32

const (
	ButtonGroupSourceUnknown       ButtonGroupSource = 0
	ButtonGroupSourcePointer       ButtonGroupSource = 2
	ButtonGroupSourceKeyboard      ButtonGroupSource = 3
	ButtonGroupSourceAccessibility ButtonGroupSource = 4
)

// ButtonGroupSelection is the current mode and selected Buttons in child order.
type ButtonGroupSelection struct {
	Mode            ButtonGroupMode
	SelectedButtons []*Node
}

// ButtonGroupChange owns the selection captured at commit. Removed Buttons may
// be nil at delivery time. Their captured handles remain in SelectedHandles.
// Source and EventIndex apply only when their respective presence flags are set.
type ButtonGroupChange struct {
	Event
	Mode            ButtonGroupMode
	SelectedHandles []Handle
	SelectedButtons []*Node
	ActivatedHandle Handle
	ActivatedButton *Node
	Source          ButtonGroupSource
	HasSource       bool
	EventIndex      uint32
	HasEventIndex   bool
}

// ButtonGroupEvent is an ordinary event or an event with a typed group Change.
type ButtonGroupEvent struct {
	Event
	Change *ButtonGroupChange
}

var (
	ErrButtonGroupUnavailable          = errors.New("ButtonGroup requires a newer CUI bridge")
	ErrButtonGroupSelectionUnavailable = errors.New("ButtonGroup selection requires a newer CUI bridge")
)

type buttonGroupState struct {
	orientation ButtonGroupOrientation
	focus       ButtonFocusMode
	mode        ButtonGroupMode
	selected    []*Node
	change      func(ButtonGroupChange)
}

// ButtonGroup joins direct Buttons. The default is horizontal Action mode.
func ButtonGroup(key string) *Node {
	return &Node{kind: buttonGroupKind, key: key, buttonGroup: &buttonGroupState{}}
}

// ButtonGroupLayout configures the join and common keyboard focus paint.
func (n *Node) ButtonGroupLayout(orientation ButtonGroupOrientation, focus ButtonFocusMode) *Node {
	if n.err == nil {
		n.err = n.SetButtonGroupLayout(orientation, focus)
	}
	return n
}

// SetButtonGroupLayout replaces the group layout and focus paint.
func (n *Node) SetButtonGroupLayout(orientation ButtonGroupOrientation, focus ButtonFocusMode) error {
	if n == nil || n.buttonGroup == nil || n.removed ||
		orientation > ButtonGroupVertical || focus > ButtonFocusOuterRing {
		return errors.New("invalid ButtonGroup layout or node")
	}
	if n.app != nil {
		if err := n.applyButtonGroupLayout(orientation, focus); err != nil {
			return err
		}
	}
	n.buttonGroup.orientation, n.buttonGroup.focus = orientation, focus
	return nil
}

// ButtonGroupSelection configures the initial or live mode and selection.
// Add the group's direct Buttons before calling this method.
func (n *Node) ButtonGroupSelection(mode ButtonGroupMode, selected ...*Node) *Node {
	if n.err == nil {
		n.err = n.SetButtonGroupSelection(mode, selected...)
	}
	return n
}

// SetButtonGroupSelection atomically replaces the mode and value without events.
// Action requires no selections and Single permits zero or one.
func (n *Node) SetButtonGroupSelection(mode ButtonGroupMode, selected ...*Node) error {
	if n == nil || n.buttonGroup == nil || n.removed {
		return errors.New("selection requires a live or detached ButtonGroup")
	}
	if !buttonGroupCountValid(mode, len(selected)) {
		return errors.New("selection count does not fit ButtonGroup mode")
	}
	for i, child := range selected {
		if child == nil || child.kind != buttonKind || child.removed ||
			child.app != n.app || !slices.Contains(n.children, child) ||
			slices.Contains(selected[:i], child) {
			return errors.New("selection requires distinct direct ButtonGroup children")
		}
	}
	if n.app != nil {
		if err := n.applyButtonGroupSelection(mode, selected); err != nil {
			return err
		}
		if mode != ButtonGroupAction {
			n.app.buttonGroupEvents = true
		}
	} else {
		n.buttonGroup.selected = slices.Clone(selected)
	}
	n.buttonGroup.mode = mode
	return nil
}

// CurrentButtonGroupSelection reads the live value, which may be newer than a
// queued Change. Before mounting it returns the authored value.
func (n *Node) CurrentButtonGroupSelection() (ButtonGroupSelection, error) {
	if n == nil || n.buttonGroup == nil || n.removed {
		return ButtonGroupSelection{}, errors.New("selection requires a live or detached ButtonGroup")
	}
	if n.app != nil {
		return n.nativeButtonGroupSelection()
	}
	state := n.buttonGroup
	out := ButtonGroupSelection{Mode: state.mode}
	for _, child := range n.children {
		if slices.Contains(state.selected, child) {
			out.SelectedButtons = append(out.SelectedButtons, child)
		}
	}
	return out, nil
}

// OnButtonGroupChange registers a post-step callback for committed selections.
// It takes precedence over OnChange for this group. Pass nil to clear it.
func (n *Node) OnButtonGroupChange(fn func(ButtonGroupChange)) *Node {
	if n.err != nil {
		return n
	}
	if n.buttonGroup == nil || n.removed {
		n.err = errors.New("change callback requires a live or detached ButtonGroup")
		return n
	}
	if n.app != nil {
		if err := n.app.check(); err != nil {
			n.err = err
			return n
		}
	}
	n.buttonGroup.change = fn
	return n
}

func buttonGroupCountValid(mode ButtonGroupMode, count int) bool {
	switch mode {
	case ButtonGroupAction:
		return count == 0
	case ButtonGroupSingle:
		return count <= 1
	case ButtonGroupMultiple:
		return count <= buttonGroupMaxChildren
	default:
		return false
	}
}
