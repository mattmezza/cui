package cui

import "errors"

// ErrDialogCompositionUnavailable indicates a provider without the retained dialog API.
var ErrDialogCompositionUnavailable = errors.New("dialog composition requires a newer CUI bridge")

// DialogOptions configures the opt-in layout for Dialog and AlertDialog.
// Zero width, height and margin mean 420 logical units, automatic height and
// 16 logical units, respectively. ShowClose and OutsideDismiss enable features
// that AlertDialog suppresses by default and apply only to AlertDialog.
type DialogOptions struct {
	Width, Height, Margin                       float32
	Centered, NoEscapeDismiss, NoOutsideDismiss bool
	HideClose, ShowClose, OutsideDismiss        bool
}

// DialogSlotRole identifies one independent child region.
type DialogSlotRole uint32

const (
	DialogHeader DialogSlotRole = iota + 1
	DialogTitle
	DialogDescription
	DialogContent
	DialogBody
	DialogFooter
)

// DialogAction identifies the role of a direct Footer Button.
type DialogAction uint32

const (
	DialogActionNone DialogAction = iota
	DialogActionConfirm
	DialogActionCancel
	DialogActionClose
)

// ActivationSourceV1 records the source of accepted input when available.
type ActivationSourceV1 uint16

const (
	ActivationSourceUnknownV1       ActivationSourceV1 = 0
	ActivationSourcePointerV1       ActivationSourceV1 = 2
	ActivationSourceKeyboardV1      ActivationSourceV1 = 3
	ActivationSourceAccessibilityV1 ActivationSourceV1 = 4
)

// DialogActionNotificationV1 owns the captured role, handles and evidence.
// Node and Dialog are optional live references. EventIndex is local to Frame
// and nil when unavailable. The Surface CLOSE carries the dismissal result.
type DialogActionNotificationV1 struct {
	Handle       Handle
	Node         *Node
	DialogHandle Handle
	Dialog       *Node
	Role         DialogAction
	Source       ActivationSourceV1
	EventIndex   *uint32
	Frame        uint64
	Legacy       LegacySnapshotV1
}

// DialogNotificationV1 contains either an ordinary value notification or a
// named Footer action. Exactly one field is nonnil after a successful poll.
type DialogNotificationV1 struct {
	Value  *ValueNotificationV1
	Action *DialogActionNotificationV1
}

// ErrDialogActionNotificationsUnavailable indicates a provider without the
// matching named Footer action poll capability.
var ErrDialogActionNotificationsUnavailable = errors.New("typed Dialog action notifications require a compatible CUI bridge")

// DialogCloseCause identifies the built-in action or request that closed an owner.
type DialogCloseCause uint32

const (
	DialogCloseConfirm DialogCloseCause = iota + 1
	DialogCloseCancel
	DialogCloseIcon
	DialogCloseEscape
	DialogCloseOutsidePress
	DialogCloseRequest
)

// DialogCloseNotificationV1 owns the result, cause and available input evidence.
// Node is an optional live reference. EventIndex is local to Frame and nil
// when unavailable. A programmatic request has unknown Source and no EventIndex.
type DialogCloseNotificationV1 struct {
	Handle     Handle
	Node       *Node
	Result     uint32
	Cause      DialogCloseCause
	Source     ActivationSourceV1
	EventIndex *uint32
	Frame      uint64
	Legacy     LegacySnapshotV1
}

// DialogCompletedCloseNotificationV1 is delivered to a completed-close handler.
// Cause is nil for a result-only close, which also has unknown Source and no
// EventIndex. Node can become stale; the handle and copied fields remain usable.
type DialogCompletedCloseNotificationV1 struct {
	Handle     Handle
	Node       *Node
	Result     uint32
	Cause      *DialogCloseCause
	Source     ActivationSourceV1
	EventIndex *uint32
	Frame      uint64
	Legacy     LegacySnapshotV1
}

// DialogInteractionNotificationV1 contains one nonnil field after a
// successful poll. Named Footer activations use Action. Built-in dismissals
// with known causes use Close. Other records use Value.
type DialogInteractionNotificationV1 struct {
	Value  *ValueNotificationV1
	Action *DialogActionNotificationV1
	Close  *DialogCloseNotificationV1
}

// ErrDialogCloseNotificationsUnavailable indicates a provider without the
// matching built-in close poll capability.
var ErrDialogCloseNotificationsUnavailable = errors.New("typed Dialog close notifications require a compatible CUI bridge")

func (n *Node) isDialog() bool { return n.kind == 24 || n.kind == 25 }

// DialogOptions copies options. Pass nil while closed after removing named
// slots to restore legacy presentation. Apply options before mounting slots.
func (n *Node) DialogOptions(o *DialogOptions) *Node {
	if n.err != nil {
		return n
	}
	if !n.isDialog() {
		n.err = errors.New("options require Dialog or AlertDialog")
		return n
	}
	if o != nil {
		for _, value := range []float32{o.Width, o.Height, o.Margin} {
			if !finite(value) || value < 0 || value > 4096 {
				n.err = errors.New("invalid dialog dimension")
				return n
			}
		}
		if n.kind != 25 && (o.ShowClose || o.OutsideDismiss) {
			n.err = errors.New("ShowClose and OutsideDismiss require AlertDialog")
			return n
		}
		copy := *o
		o = &copy
	}
	if n.app != nil {
		if e := n.configureDialog(o); e != nil {
			n.err = e
			return n
		}
	}
	n.dialogOptions = o
	return n
}

// DialogSlot creates one container to mount directly under a configured dialog.
// Footer is a row; the other regions are columns. Set an accessible title and
// description on the dialog even when using visual Title and Description slots.
func DialogSlot(key string, role DialogSlotRole) *Node {
	n := Column(key)
	if role == DialogFooter {
		n = Row(key)
		n.gap = 8
	}
	if role < DialogHeader || role > DialogFooter {
		n.err = errors.New("invalid dialog slot role")
	}
	n.dialogSlot = role
	return n
}

// DialogAction preserves the Button click and queues the corresponding close
// result on its owning dialog. Use an ordinary Button for app validation.
func (n *Node) DialogAction(action DialogAction) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 4 || action > DialogActionClose {
		n.err = errors.New("invalid dialog action or non-Button node")
		return n
	}
	if n.app != nil {
		if e := n.setDialogAction(action); e != nil {
			n.err = e
			return n
		}
	}
	n.dialogAction = action
	return n
}

type dialogCallbackCategories uint8

const (
	dialogActionCallbacks dialogCallbackCategories = 1 << iota
	dialogCloseCallbacks
)

// SetDialogActionHandler registers a handler for captured activations of a
// named Footer Button. Passing nil restores legacy Click dispatch.
func (n *Node) SetDialogActionHandler(handler func(DialogActionNotificationV1)) error {
	if n == nil || n.removed || n.kind != 4 {
		return errors.New("Dialog action handler requires a live Button")
	}
	if handler != nil && n.dialogAction == DialogActionNone {
		return errors.New("configure the Button's DialogAction before registering a handler")
	}
	if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
		if handler != nil {
			if err := n.app.requireDialogCallbacks(dialogActionCallbacks); err != nil {
				return err
			}
			n.app.dialogCallbacks |= dialogActionCallbacks
		}
	}
	n.dialogActionHandler = handler
	return nil
}

// OnDialogAction is the fluent form of SetDialogActionHandler. It dispatches
// after Step. Manual polling consumes the same records without invoking it.
func (n *Node) OnDialogAction(handler func(DialogActionNotificationV1)) *Node {
	if n.err == nil {
		n.err = n.SetDialogActionHandler(handler)
	}
	return n
}

// SetCloseNotificationHandler registers a completed-close handler on a Dialog
// or AlertDialog. Passing nil restores legacy Close dispatch.
func (n *Node) SetCloseNotificationHandler(handler func(DialogCompletedCloseNotificationV1)) error {
	if n == nil || n.removed || !n.isDialog() {
		return errors.New("close notification handler requires a live Dialog or AlertDialog")
	}
	if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
		if handler != nil {
			if err := n.app.requireDialogCallbacks(dialogCloseCallbacks); err != nil {
				return err
			}
			n.app.dialogCallbacks |= dialogCloseCallbacks
		}
	}
	n.closeNotificationHandler = handler
	return nil
}

// OnCloseNotification is the fluent form of SetCloseNotificationHandler. The
// handler observes an already completed close and cannot veto it.
func (n *Node) OnCloseNotification(handler func(DialogCompletedCloseNotificationV1)) *Node {
	if n.err == nil {
		n.err = n.SetCloseNotificationHandler(handler)
	}
	return n
}

func (n *Node) dialogHandlerCategories() dialogCallbackCategories {
	var categories dialogCallbackCategories
	if n.dialogActionHandler != nil {
		categories |= dialogActionCallbacks
	}
	if n.closeNotificationHandler != nil {
		categories |= dialogCloseCallbacks
	}
	return categories
}

func (a *App) requireDialogCallbacks(categories dialogCallbackCategories) error {
	if categories&dialogActionCallbacks != 0 {
		supported, err := a.SupportsDialogActionNotifications()
		if err != nil {
			return err
		}
		if !supported {
			return ErrDialogActionNotificationsUnavailable
		}
	}
	if categories&dialogCloseCallbacks != 0 {
		supported, err := a.SupportsDialogCloseNotifications()
		if err != nil {
			return err
		}
		if !supported {
			return ErrDialogCloseNotificationsUnavailable
		}
	}
	return nil
}

func (a *App) validateDialogComposition(n, parent *Node) error {
	if n.dialogSlot != 0 && (parent == nil || parent.dialogOptions == nil) {
		return errors.New("dialog slot requires a configured direct Dialog or AlertDialog parent")
	}
	if n.dialogAction != DialogActionNone && (parent == nil || parent.dialogSlot != DialogFooter) {
		return errors.New("dialog action Button requires a direct Footer parent")
	}
	if n.dialogOptions == nil {
		return nil
	}
	supported, err := a.SupportsDialogComposition()
	if err != nil {
		return err
	}
	if !supported {
		return ErrDialogCompositionUnavailable
	}
	var seen [DialogFooter + 1]bool
	for _, child := range n.children {
		if child == nil || child.err != nil {
			continue // Validated when visiting the child.
		}
		role := child.dialogSlot
		if role == 0 {
			if n.kind == 25 {
				return errors.New("configured AlertDialog children must be dialog slots")
			}
			continue
		}
		if seen[role] {
			return errors.New("duplicate dialog slot role")
		}
		seen[role] = true
	}
	return nil
}
