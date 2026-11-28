package cui

import "errors"

// SetComboBoxChangeHandler observes aggregate query edits and applied selections
// after Step. Passing nil restores the ordinary Change callback.
func (n *Node) SetComboBoxChangeHandler(handler func(ComboBoxChangeNotificationV1)) error {
	if n == nil || n.removed || n.kind != comboboxKind {
		return errors.New("ComboBox callback requires a live ComboBox")
	}
	if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
		if handler != nil {
			if err := n.app.requireComboBoxCallbacks(); err != nil {
				return err
			}
			n.app.comboboxEvents = true
		}
	}
	n.comboboxChangeHandler = handler
	return nil
}

// OnComboBoxChange is the fluent form of SetComboBoxChangeHandler.
func (n *Node) OnComboBoxChange(handler func(ComboBoxChangeNotificationV1)) *Node {
	if n.err == nil {
		n.err = n.SetComboBoxChangeHandler(handler)
	}
	return n
}

func (a *App) requireComboBoxCallbacks() error {
	supported, err := a.SupportsComboBoxNotifications()
	if err != nil {
		return err
	}
	if !supported {
		return ErrComboBoxNotificationsUnavailable
	}
	return nil
}
