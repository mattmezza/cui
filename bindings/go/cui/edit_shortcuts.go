package cui

import "errors"

// ErrEditShortcutsUnavailable means the provider predates per-field shortcut
// overrides and the extended headless editing keys.
var ErrEditShortcutsUnavailable = errors.New("editing shortcuts require cui_bridge_set_suppressed_edit_keys_v1")

var errSettingsEditShortcuts = errors.New("Settings fields use their own editing shortcuts")

// EditKeyChord identifies a key-down with exactly these ModShift, ModCtrl,
// ModAlt and ModMeta bits. Repeated key-downs match the same chord.
type EditKeyChord struct {
	Key       Key
	Modifiers uint32
}

// SetSuppressedEditKeys copies up to 32 chords and replaces this field's
// previous list. Pass nil or an empty list to restore defaults. Input,
// Textarea, Editor, InputGroup and NumberInput support this option, including
// standalone controls inside a Form. Settings owns its own field behavior.
func (n *Node) SetSuppressedEditKeys(chords []EditKeyChord) error {
	if n.removed || !n.acceptsEditShortcuts() {
		return errors.New("editing shortcuts require a live editable field")
	}
	if len(chords) > maxSuppressedEditKeys {
		return errors.New("too many suppressed editing shortcuts")
	}
	for _, chord := range chords {
		if chord.Key < Left || chord.Key > PageDown ||
			chord.Modifiers > ModShift|ModCtrl|ModAlt|ModMeta ||
			(chord.Key >= KeyA && chord.Key <= KeyV && chord.Modifiers&(ModCtrl|ModMeta) == 0) {
			return errors.New("invalid editing shortcut")
		}
	}
	if n.app != nil && (len(chords) != 0 || len(n.suppressedEditKeys) != 0) {
		if err := n.applySuppressedEditKeys(chords); err != nil {
			return err
		}
	}
	n.suppressedEditKeys = append([]EditKeyChord(nil), chords...)
	return nil
}

// SuppressEditKeys sets the field's overrides using the fluent builder's error convention.
func (n *Node) SuppressEditKeys(chords []EditKeyChord) *Node {
	if n.err == nil {
		n.err = n.SetSuppressedEditKeys(chords)
	}
	return n
}
