package cui

import (
	"errors"
	"os"
	"testing"
)

func TestRetainedEditShortcuts(t *testing.T) {
	a := app(t)
	supported, err := a.SupportsEditShortcuts()
	check(t, err)
	if supported == (os.Getenv("CUI_EXPECT_LEGACY_EDIT_SHORTCUTS") == "1") {
		t.Fatalf("shortcut support = %v", supported)
	}
	chords := []EditKeyChord{{Key: KeyA, Modifiers: ModCtrl}, {Key: Left, Modifiers: ModCtrl}}
	field := Input("title")
	root := Column("root").Children(field)
	if !supported {
		check(t, field.SetSuppressedEditKeys(chords))
		if err := a.Mount(root); !errors.Is(err, ErrEditShortcutsUnavailable) {
			t.Fatalf("legacy preflight: %v", err)
		}
		check(t, field.SetSuppressedEditKeys(nil))
		check(t, a.Mount(root))
		check(t, a.Step(.016))
		press(t, a, field)
		if err := field.SetSuppressedEditKeys(chords); !errors.Is(err, ErrEditShortcutsUnavailable) {
			t.Fatalf("legacy live override: %v", err)
		}
		if err := a.QueueKey(KeyDown, End, 0, false); !errors.Is(err, ErrEditShortcutsUnavailable) {
			t.Fatalf("legacy extended key: %v", err)
		}
		check(t, a.QueueText("Legacy"))
		check(t, a.QueueKey(KeyDown, Left, 0, false))
		check(t, a.QueueText("!"))
		check(t, a.Step(.016))
		requireEditShortcutText(t, a, field, "Legac!y")
		return
	}

	fields := []struct {
		name string
		make func() *Node
	}{
		{"input", func() *Node { return Input("subject").Text("Release notes") }},
		{"textarea", func() *Node { return Textarea("subject").Text("Release notes") }},
		{"editor", func() *Node { return Editor("subject", "Release notes", "") }},
		{"input group", func() *Node { return InputGroup("subject").Text("Release notes") }},
	}
	for _, tc := range fields {
		t.Run(tc.name, func(t *testing.T) {
			a := app(t)
			var changes []Event
			config := append([]EditKeyChord(nil), chords...)
			subject := tc.make().SuppressEditKeys(config).OnChange(func(e Event) {
				changes = append(changes, e)
			})
			check(t, subject.Err())
			config[0] = EditKeyChord{Key: End}
			ordinary := Input("ordinary").Text("Ordinary")
			check(t, a.Mount(Column("form").Children(subject, ordinary)))
			check(t, a.Step(.016))
			press(t, a, subject)
			if err := subject.SetSuppressedEditKeys([]EditKeyChord{{Key: KeyA}}); err == nil {
				t.Fatal("accepted a bare editing letter")
			}
			check(t, a.QueueKey(KeyDown, End, 0, false))
			check(t, a.QueueKey(KeyDown, Left, ModCtrl, true))
			check(t, a.QueueKey(KeyDown, KeyA, ModCtrl, true))
			check(t, a.QueueText(" updated"))
			check(t, a.Step(.016))
			requireEditShortcutText(t, a, subject, "Release notes updated")
			dispatchEdits(t, a, 1)
			if len(changes) != 1 || changes[0].Node != subject || changes[0].Text != "Release notes updated" {
				t.Fatalf("unexpected changes: %+v", changes)
			}

			press(t, a, ordinary)
			check(t, a.QueueKey(KeyDown, KeyA, ModCtrl, false))
			check(t, a.QueueText("default"))
			check(t, a.Step(.016))
			requireEditShortcutText(t, a, ordinary, "default")

			press(t, a, subject)
			check(t, a.QueueKey(KeyDown, KeyA, ModCtrl|ModShift, false))
			check(t, a.QueueText("exact"))
			check(t, a.Step(.016))
			requireEditShortcutText(t, a, subject, "exact")

			check(t, subject.SetSuppressedEditKeys(nil))
			check(t, a.QueueKey(KeyDown, KeyA, ModCtrl, false))
			check(t, a.QueueText("restored"))
			check(t, a.Step(.016))
			requireEditShortcutText(t, a, subject, "restored")
			check(t, subject.Remove())
			if err := subject.SetSuppressedEditKeys(chords); err == nil {
				t.Fatal("removed field accepted a shortcut override")
			}
		})
	}

	number := NumberInput("quantity").Range(0, 99, 1).Value(12).
		SuppressEditKeys([]EditKeyChord{{Key: Up}})
	settingsField := Input("settings-name").SuppressEditKeys(chords)
	settings := Settings("settings").Children(Item("page", "General").
		Children(Item("group", "Information").Children(settingsField)))
	if err := a.Mount(Column("invalid").Children(settings)); !errors.Is(err, errSettingsEditShortcuts) {
		t.Fatalf("Settings preflight: %v", err)
	}
	check(t, settingsField.SetSuppressedEditKeys(nil))
	check(t, a.Mount(Column("numeric").Children(number, settings)))
	if err := settingsField.SetSuppressedEditKeys(chords); err == nil {
		t.Fatal("mounted Settings field accepted a shortcut override")
	}
	check(t, a.Step(.016))
	press(t, a, number)
	check(t, a.QueueKey(KeyDown, Up, 0, false))
	check(t, a.Step(.016))
	value, err := a.Value(number)
	check(t, err)
	if value != 12 {
		t.Fatalf("suppressed Up stepped to %v", value)
	}
	check(t, number.SetSuppressedEditKeys(nil))
	check(t, a.QueueKey(KeyDown, Up, 0, false))
	check(t, a.Step(.016))
	value, err = a.Value(number)
	check(t, err)
	if value != 13 {
		t.Fatalf("restored Up stepped to %v", value)
	}
}

func requireEditShortcutText(t *testing.T, a *App, field *Node, want string) {
	t.Helper()
	got, err := a.Text(field)
	check(t, err)
	if got != want {
		t.Fatalf("text = %q, want %q", got, want)
	}
}
