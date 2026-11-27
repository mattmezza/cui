package cui

import (
	"errors"
	"os"
	"testing"
)

func TestMenuCommandNotificationV1(t *testing.T) {
	old := os.Getenv("CUI_EXPECT_OLD_MENU_COMMAND") != ""
	if os.Getenv("CUI_VALUE_REAL") == "" && !old {
		t.Skip("explicit bridge library required")
	}
	a := app(t)
	first := Item("first", "First")
	var callbacks []Event
	menu := Menu("menu").Text("Commands").Children(first).Selected(first).
		OnChange(func(event Event) { callbacks = append(callbacks, event) })
	check(t, a.Mount(Column("root").Children(menu)))
	check(t, a.Step(.016))
	press(t, a, menu)
	press(t, a, first)

	supported, err := a.SupportsMenuCommandNotifications()
	check(t, err)
	if supported == old {
		t.Fatalf("unexpected Menu capability %v", supported)
	}
	if old {
		_, ok, err := a.PollMenuCommandNotificationV1()
		if ok || !errors.Is(err, ErrMenuCommandNotificationsUnavailable) {
			t.Fatalf("old provider returned %v, %v", ok, err)
		}
		count, err := a.Dispatch()
		check(t, err)
		if count != 1 || len(callbacks) != 1 || callbacks[0].Selected != first {
			t.Fatalf("legacy Menu callback: %+v", callbacks)
		}
		return
	}

	handle := Handle{uint32(first.handle.slot), uint32(first.handle.generation)}
	check(t, first.Remove())
	notification, ok, err := a.PollMenuCommandNotificationV1()
	check(t, err)
	command := notification.Command
	if !ok || command == nil || notification.Value != nil || command.CommandNode != nil ||
		command.Node != menu || command.CommandHandle != handle ||
		command.Legacy.SelectedHandle != handle || command.Source != ActivationSourcePointerV1 ||
		command.EventIndex == nil || *command.EventIndex != 1 || command.Frame == 0 {
		t.Fatalf("unexpected typed Menu command: %+v", command)
	}
	count, err := a.Dispatch()
	check(t, err)
	if count != 0 || len(callbacks) != 0 {
		t.Fatal("manual poll replayed callbacks")
	}
	check(t, a.Close())
	if command.CommandHandle != handle {
		t.Fatal("historical Item handle was lost after closing")
	}
}

func TestComboBoxNotificationV1(t *testing.T) {
	old := os.Getenv("CUI_EXPECT_OLD_COMBOBOX") != ""
	if os.Getenv("CUI_VALUE_REAL") == "" && !old {
		t.Skip("explicit bridge library required")
	}
	a := app(t)
	first, second := Item("first", "First"), Item("second", "Second")
	var callbacks []Event
	group := ComboBox("region", "").Children(first, second).Selected(first).
		OnChange(func(event Event) { callbacks = append(callbacks, event) })
	check(t, a.Mount(Column("root").Children(group)))
	check(t, a.Step(.016))
	press(t, a, group)
	check(t, a.QueueText("S"))
	check(t, a.QueueText("ec"))
	check(t, a.QueueKey(KeyDown, Enter, 0, false))
	check(t, a.Step(.016))

	supported, err := a.SupportsComboBoxNotifications()
	check(t, err)
	if supported == old {
		t.Fatalf("unexpected capability %v", supported)
	}
	firstHandle := Handle{uint32(first.handle.slot), uint32(first.handle.generation)}
	secondHandle := Handle{uint32(second.handle.slot), uint32(second.handle.generation)}
	if old {
		_, ok, err := a.PollComboBoxNotificationV1()
		if ok || !errors.Is(err, ErrComboBoxNotificationsUnavailable) {
			t.Fatalf("old bridge gave %v, %v", ok, err)
		}
		query, ok, err := a.PollValueNotificationV1()
		check(t, err)
		if !ok || query.Kind != ValueNotificationLegacyV1 ||
			query.Legacy.Text != "Sec" || query.Legacy.SelectedHandle != firstHandle {
			t.Fatalf("old queue lost its query record: %+v", query)
		}
		_, err = a.Dispatch()
		check(t, err)
		if len(callbacks) != 1 || callbacks[0].Selected != second || callbacks[0].Text != "Sec" {
			t.Fatalf("old selection callback: %+v", callbacks)
		}
		return
	}

	check(t, group.SetText("later"))
	check(t, second.Remove())
	query, ok, err := a.PollComboBoxNotificationV1()
	check(t, err)
	if !ok || query.Change == nil || query.Value != nil ||
		query.Change.Reason != ComboBoxQueryChange || query.Change.Query != "Sec" ||
		query.Change.Node != group || query.Change.SelectedNode != first ||
		query.Change.SelectedHandle != firstHandle {
		t.Fatalf("unexpected typed query: %+v", query.Change)
	}
	selection, ok, err := a.PollComboBoxNotificationV1()
	check(t, err)
	if !ok || selection.Change == nil || selection.Value != nil ||
		selection.Change.Reason != ComboBoxSelectionChange ||
		selection.Change.Frame != query.Change.Frame || selection.Change.SelectedNode != nil ||
		selection.Change.SelectedHandle != secondHandle ||
		selection.Change.SelectedHandle != selection.Change.Legacy.SelectedHandle {
		t.Fatalf("unexpected typed selection: %+v", selection.Change)
	}
	count, err := a.Dispatch()
	check(t, err)
	if count != 0 || len(callbacks) != 0 {
		t.Fatal("manual polls replayed callbacks")
	}
	check(t, a.Close())
	if selection.Change.Query != "Sec" {
		t.Fatal("query was not retained after close")
	}
}

func TestValueNotificationV1RealQueue(t *testing.T) {
	if os.Getenv("CUI_VALUE_REAL") == "" {
		t.Skip("explicit current library required")
	}
	a := app(t)
	number := NumberInput("number").Range(0, 100000000, .25).Value(16777216.25)
	calls := 0
	number.OnChange(func(Event) { calls++ })
	check(t, a.Mount(Column("root").Children(number)))
	check(t, a.Step(.016))
	press(t, a, number)
	check(t, a.QueueKey(KeyDown, Up, 0, false))
	check(t, a.Step(.016))
	scalar, ok, e := a.PollValueNotificationV1()
	check(t, e)
	if !ok || scalar.Kind != ValueNotificationScalarChangeV1 || scalar.Scalar.Value != 16777216.5 || calls != 0 {
		t.Fatalf("scalar %+v", scalar)
	}
	number.Value(42)
	check(t, a.Step(.016))
	_, ok, e = a.PollValueNotificationV1()
	check(t, e)
	if ok {
		t.Fatal("setter emitted notification")
	}
	number.Disabled(true)
	press(t, a, number)
	check(t, a.QueueKey(KeyDown, Up, 0, false))
	check(t, a.Step(.016))
	_, ok, e = a.PollValueNotificationV1()
	check(t, e)
	if ok {
		t.Fatal("disabled control emitted notification")
	}
	check(t, a.Close())
	if scalar.Scalar.Value != 16777216.5 {
		t.Fatal("copy")
	}
}
func TestValueNotificationV1TextFIFO(t *testing.T) {
	if os.Getenv("CUI_VALUE_REAL") == "" && os.Getenv("CUI_VALUE_OLD") == "" {
		t.Skip("explicit library required")
	}
	a := app(t)
	field := Input("text")
	check(t, a.Mount(Column("root").Children(field)))
	check(t, a.Step(.016))
	press(t, a, field)
	check(t, a.QueueText("héllo ✓"))
	check(t, a.Step(.016))
	if os.Getenv("CUI_VALUE_OLD") != "" {
		_, _, e := a.PollValueNotificationV1()
		if e == nil {
			t.Fatal("expected unavailable")
		}
		old, ok, e := a.PollNotificationV1()
		check(t, e)
		if !ok || old.Legacy.Text != "héllo ✓" {
			t.Fatal("unavailable drained queue")
		}
		return
	}
	old, ok, e := a.PollNotificationV1()
	check(t, e)
	if !ok || old.Kind != NotificationLegacyV1 || old.Legacy.Text != "héllo ✓" {
		t.Fatal("old view")
	}
	check(t, a.QueueText("!"))
	check(t, a.Step(.016))
	check(t, a.QueueText("?"))
	check(t, a.Step(.016))
	n, ok, e := a.PollValueNotificationV1()
	check(t, e)
	if !ok || n.Kind != ValueNotificationTextChangeV1 || n.Text.Text != "héllo ✓!" {
		t.Fatal("text")
	}
	old, ok, e = a.PollNotificationV1()
	check(t, e)
	if !ok || old.Legacy.Text != "héllo ✓!?" {
		t.Fatal("FIFO")
	}
	check(t, a.Close())
	if n.Text.Text != "héllo ✓!" {
		t.Fatal("copy")
	}
}
func TestValueNotificationV1Selection(t *testing.T) {
	if os.Getenv("CUI_VALUE_REAL") == "" {
		t.Skip("explicit current library required")
	}
	a := app(t)
	first, second := Item("first", "First"), Item("second", "Second")
	group := RadioGroup("group").Children(first, second).Selected(first)
	check(t, a.Mount(Column("root").Children(group)))
	check(t, a.Step(.016))
	press(t, a, second)
	live, ok, e := a.PollValueNotificationV1()
	check(t, e)
	if !ok || live.Kind != ValueNotificationSelectionChangeV1 || live.Selection.Node != second {
		t.Fatal("live selection")
	}
	press(t, a, first)
	_, _, e = a.PollNotificationV1()
	check(t, e)
	press(t, a, second)
	handle := live.Selection.Handle
	check(t, second.Remove())
	// Actual removal leaves a copied historical identity. Public Go cannot append replacements after mount.
	n, ok, e := a.PollValueNotificationV1()
	check(t, e)
	if !ok || n.Selection.Handle != handle || n.Selection.Node != nil {
		t.Fatal("historical handle")
	}
}
func TestValueNotificationV1Protocol(t *testing.T) {
	mode := os.Getenv("CUI_VALUE_FIXTURE")
	if mode == "" {
		t.Skip("synthetic provider required")
	}
	a := app(t)
	if mode != "edges" && mode != "capacity" {
		_, _, e := a.PollValueNotificationV1()
		if e == nil {
			t.Fatal("invalid protocol accepted")
		}
		return
	}
	// Synthetic registry replacement: same slot, different generation must not resolve.
	a.nodes[uint64(^uint32(0))<<32|uint64(^uint32(0)-1)] = &Node{key: "replacement-generation"}
	for i, f := range []uint64{9007199254740991, 9007199254740992, 9007199254740993, ^uint64(0)} {
		n, ok, e := a.PollValueNotificationV1()
		check(t, e)
		if !ok || n.Frame != f || n.Handle.Slot != ^uint32(0) {
			t.Fatal("precision")
		}
		if i == 0 && (n.Kind != ValueNotificationScalarChangeV1 || n.Scalar.Value != 16777216.5) {
			t.Fatal("scalar")
		}
		if i == 1 {
			length := 3
			if mode == "capacity" {
				length = 8192
			}
			if n.Kind != ValueNotificationTextChangeV1 || len(n.Text.Text) != length {
				t.Fatal("text")
			}
		}
		if i >= 2 && (n.Selection.Handle.Slot != ^uint32(0) || n.Selection.Node != nil) {
			t.Fatal("selection")
		}
	}
}
