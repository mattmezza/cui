package cui

import (
	"errors"
	"os"
	"slices"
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
		if os.Getenv("CUI_VALUE_FIXTURE") != "unavailable" {
			if _, err := a.InteractionNotificationCategoriesV1(); err == nil {
				t.Fatal("incompatible provider reported interaction capabilities")
			}
			if _, present, err := a.PollInteractionNotificationV1(); present || err == nil {
				t.Fatal("incompatible provider allowed interaction polling")
			}
		}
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

func TestCommandInteractionV1(t *testing.T) {
	partial := os.Getenv("CUI_EXPECT_PARTIAL_INTERACTIONS") != ""
	if os.Getenv("CUI_VALUE_REAL") == "" && !partial {
		t.Skip("explicit bridge library required")
	}
	a := app(t)
	first, second := Item("open", "Open"), Item("resume", "Résumé")
	clicks, changes := 0, 0
	second.OnClick(func(Event) { clicks++ })
	palette := Command("actions").Children(first, second).OnChange(func(Event) { changes++ })
	save := Button("save").Text("Save")
	check(t, a.Mount(Column("root").Children(palette, save)))
	check(t, a.Step(0))
	check(t, palette.SetText("  résumé "))
	check(t, a.Step(0))
	bounds, err := a.CommandItemBounds(palette, second)
	check(t, err)
	clickRect(t, a, bounds)
	press(t, a, save)
	next := func() InteractionNotificationV1 {
		t.Helper()
		n, ok, err := a.PollInteractionNotificationV1()
		check(t, err)
		if !ok {
			t.Fatal("missing interaction record")
		}
		return n
	}
	categories, err := a.InteractionNotificationCategoriesV1()
	check(t, err)
	if slices.Contains(categories, InteractionCommandV1) == partial {
		t.Fatalf("Command category: %v", categories)
	}

	firstRecord, secondRecord, thirdRecord, other := next(), next(), next(), next()
	if partial {
		for _, record := range []InteractionNotificationV1{firstRecord, secondRecord} {
			if record.Value == nil || record.Value.Kind != ValueNotificationLegacyV1 ||
				record.Value.Legacy.Text != "  résumé " || record.Value.Node != palette {
				t.Fatalf("legacy Command change: %+v", record)
			}
		}
		if thirdRecord.Value == nil || thirdRecord.Value.Kind != ValueNotificationActivationV1 ||
			thirdRecord.Value.Node != second {
			t.Fatalf("legacy Command Item Click: %+v", thirdRecord)
		}
	} else {
		selection, query, activation := firstRecord.Command, secondRecord.Command, thirdRecord.Command
		if selection == nil || selection.Reason != CommandSelectionV1 || selection.Source != CommandSourceProgrammaticV1 ||
			selection.Query == nil || *selection.Query != "  résumé " || selection.Node != palette ||
			selection.RelatedNode != second || selection.EventIndex != nil {
			t.Fatalf("typed Command selection: %+v", selection)
		}
		if query == nil || query.Reason != CommandQueryV1 || query.Frame != selection.Frame ||
			query.Query == nil || *query.Query != *selection.Query || query.RelatedHandle != selection.RelatedHandle {
			t.Fatalf("typed Command query: %+v", query)
		}
		if activation == nil || activation.Reason != CommandActivateV1 || activation.Node != second ||
			activation.RelatedNode != palette || activation.Handle != selection.RelatedHandle ||
			activation.Source != CommandSourcePointerV1 || activation.EventIndex == nil ||
			*activation.EventIndex != 1 || activation.Query != nil || activation.Frame <= query.Frame {
			t.Fatalf("typed Command activation: %+v", activation)
		}
	}
	if other.Value == nil || other.Value.Kind != ValueNotificationActivationV1 || other.Value.Node != save {
		t.Fatalf("ordinary Click in mixed queue: %+v", other)
	}
	count, err := a.Dispatch()
	check(t, err)
	if count != 0 || changes != 0 || clicks != 0 {
		t.Fatal("manual poll replayed handlers")
	}
	clickRect(t, a, bounds)
	count, err = a.Dispatch()
	check(t, err)
	if count != 1 || clicks != 1 {
		t.Fatal("legacy callback did not receive fresh Item Click")
	}
	if !partial {
		check(t, a.Close())
		if *secondRecord.Command.Query != "  résumé " {
			t.Fatal("copied query lost after closing")
		}
	}
}

func TestCommandNotificationV1Protocol(t *testing.T) {
	if os.Getenv("CUI_VALUE_FIXTURE") != "command-bad-index" {
		t.Skip("requires synthetic Command protocol fixture")
	}
	a := app(t)
	got, err := a.InteractionNotificationCategoriesV1()
	check(t, err)
	if !slices.Equal(got, []InteractionNotificationCategoryV1{InteractionCommandV1}) {
		t.Fatalf("synthetic categories: %v", got)
	}
	if _, ok, err := a.PollInteractionNotificationV1(); ok || err == nil {
		t.Fatal("accepted programmatic Command evidence with an input index")
	}
}

func TestTreeInteractionV1(t *testing.T) {
	partial := os.Getenv("CUI_EXPECT_PARTIAL_INTERACTIONS") != ""
	if os.Getenv("CUI_VALUE_REAL") == "" && !partial {
		t.Skip("explicit bridge library required")
	}
	a := app(t)
	changes := 0
	alpha := Item("alpha", "Alpha").Checked(true).OnChange(func(event Event) {
		if !event.Checked {
			t.Error("legacy callback lost expanded state")
		}
		changes++
	})
	child := Item("child", "Child").StepStatus(1)
	beta := Item("beta", "Beta")
	tree := Tree("files").Children(alpha, child, beta).Selected(alpha).OnChange(func(Event) {
		t.Error("manual poll replayed Tree selection")
	})
	check(t, a.Mount(Column("root").Children(tree)))
	check(t, a.Step(0))
	categories, err := a.InteractionNotificationCategoriesV1()
	check(t, err)
	if slices.Contains(categories, InteractionTreeChangeV1) == partial {
		t.Fatalf("Tree category: %v", categories)
	}
	poll := func(want bool) InteractionNotificationV1 {
		t.Helper()
		event, present, err := a.PollInteractionNotificationV1()
		check(t, err)
		if present != want {
			t.Fatalf("unexpected Tree record presence: %t", present)
		}
		return event
	}
	poll(false)
	toggle := func() {
		t.Helper()
		bounds, err := a.Bounds(alpha)
		check(t, err)
		x, y := bounds.X+12, bounds.Y+bounds.Height/2
		check(t, a.QueuePointer(PointerDown, x, y))
		check(t, a.QueuePointer(PointerUp, x, y))
	}
	toggle()
	press(t, a, beta)
	first, second := poll(true), poll(true)
	poll(false)
	if partial {
		selection, expansion := first.Value, second.Value
		if selection == nil || selection.Kind != ValueNotificationLegacyV1 || selection.Node != tree ||
			selection.Legacy.SelectedHandle.Slot == 0 || expansion == nil ||
			expansion.Kind != ValueNotificationLegacyV1 || expansion.Node != alpha ||
			expansion.Legacy.CheckedRaw != 0 || selection.Frame != expansion.Frame {
			t.Fatalf("legacy Tree projection: %+v, %+v", selection, expansion)
		}
	} else {
		selection, expansion := first.TreeChange, second.TreeChange
		if selection == nil || selection.Selection == nil || selection.Expansion != nil ||
			selection.Node != tree || selection.Selection.PreviousNode != alpha ||
			selection.Selection.SelectedNode != beta || selection.Source != ActivationSourcePointerV1 ||
			selection.EventIndex == nil || *selection.EventIndex != 3 {
			t.Fatalf("typed Tree selection: %+v", selection)
		}
		if expansion == nil || expansion.Expansion == nil || expansion.Selection != nil ||
			expansion.Node != alpha || expansion.Expansion.Expanded || expansion.Expansion.TreeNode != tree ||
			expansion.Expansion.TreeHandle != selection.Handle || expansion.Frame != selection.Frame ||
			expansion.Source != ActivationSourcePointerV1 || expansion.EventIndex == nil || *expansion.EventIndex != 1 {
			t.Fatalf("typed Tree expansion: %+v", expansion)
		}
		check(t, a.QueueText("a"))
		check(t, a.Step(0))
		check(t, beta.Remove())
		typeahead := poll(true).TreeChange
		if typeahead == nil || typeahead.Selection == nil ||
			typeahead.Selection.PreviousHandle != selection.Selection.SelectedHandle ||
			typeahead.Selection.PreviousNode != nil || typeahead.Selection.SelectedNode != alpha ||
			typeahead.Source != ActivationSourceUnknownV1 || typeahead.EventIndex == nil ||
			*typeahead.EventIndex != 0 {
			t.Fatalf("typed Tree typeahead: %+v", typeahead)
		}
		poll(false)
	}
	count, err := a.Dispatch()
	check(t, err)
	if count != 0 || changes != 0 {
		t.Fatal("manual poll replayed a callback")
	}
	toggle()
	check(t, a.Step(0))
	count, err = a.Dispatch()
	check(t, err)
	if count != 1 || changes != 1 {
		t.Fatal("legacy callback did not receive a fresh expansion change")
	}
}

func TestTreeNotificationV1Protocol(t *testing.T) {
	if os.Getenv("CUI_VALUE_FIXTURE") != "tree-bad-expansion" {
		t.Skip("requires synthetic Tree protocol fixture")
	}
	a := app(t)
	got, err := a.InteractionNotificationCategoriesV1()
	check(t, err)
	if !slices.Equal(got, []InteractionNotificationCategoryV1{InteractionTreeChangeV1}) {
		t.Fatalf("synthetic categories: %v", got)
	}
	if _, ok, err := a.PollInteractionNotificationV1(); ok || err == nil {
		t.Fatal("accepted an expansion with non-boolean checked data")
	}
}

func TestTreeRowActivationV1(t *testing.T) {
	partial := os.Getenv("CUI_EXPECT_PARTIAL_INTERACTIONS") != ""
	if os.Getenv("CUI_VALUE_REAL") == "" && !partial {
		t.Skip("requires real Tree notifications")
	}
	a := app(t)
	supported, err := a.SupportsTreeRowActivation()
	check(t, err)
	categories, err := a.InteractionNotificationCategoriesV1()
	check(t, err)
	if supported == partial || slices.Contains(categories, InteractionTreeActivationV1) != supported {
		t.Fatalf("Tree row activation: supported=%t categories=%v", supported, categories)
	}
	first := Item("first", "First")
	second := Item("second", "Second")
	var calls []Event
	second.OnClick(func(e Event) { calls = append(calls, e) })
	tree := Tree("files").Children(first, second).Selected(first).RowActivation(true)
	root := Column("root").Children(tree)
	if Item("other", "Other").RowActivation(true).Err() == nil {
		t.Fatal("Item accepted Tree row activation settings")
	}
	if partial {
		if err := a.Mount(root); !errors.Is(err, ErrTreeRowActivationUnavailable) {
			t.Fatalf("preflight returned %v", err)
		}
		tree.RowActivation(false)
	}
	check(t, a.Mount(root))
	check(t, a.Step(0))
	poll := func(expect bool) InteractionNotificationV1 {
		t.Helper()
		value, ok, err := a.PollInteractionNotificationV1()
		check(t, err)
		if ok != expect {
			t.Fatalf("Tree record presence: got %t want %t", ok, expect)
		}
		return value
	}
	if partial {
		press(t, a, second)
		if legacy := poll(true).Value; legacy == nil || legacy.Kind != ValueNotificationLegacyV1 ||
			legacy.Node != tree {
			t.Fatalf("old Tree selection: %+v", legacy)
		}
		press(t, a, second)
		poll(false)
		tree.RowActivation(true)
		if !errors.Is(tree.Err(), ErrTreeRowActivationUnavailable) {
			t.Fatalf("mounted old Tree opt-in: %v", tree.Err())
		}
		return
	}
	bounds, err := a.Bounds(second)
	check(t, err)
	x, y := bounds.X+bounds.Width/2, bounds.Y+bounds.Height/2
	check(t, a.QueuePointer(PointerDown, x, y))
	check(t, a.QueuePointer(PointerUp, x, y))
	press(t, a, second)
	change := poll(true).TreeChange
	if change == nil || change.Selection == nil {
		t.Fatal("expected Tree selection before activations")
	}
	for _, index := range []uint32{1, 3} {
		event := poll(true).TreeActivation
		if event == nil || event.Node != second || event.TreeNode != tree ||
			event.Handle != change.Selection.SelectedHandle || event.TreeHandle != change.Handle ||
			event.Frame != change.Frame || event.Source != ActivationSourcePointerV1 ||
			event.EventIndex == nil || *event.EventIndex != index {
			t.Fatalf("Tree invocation %d: %+v", index, event)
		}
	}
	count, err := a.Dispatch()
	check(t, err)
	if count != 0 || len(calls) != 0 {
		t.Fatal("manual poll replayed callbacks")
	}
	check(t, a.QueueKey(KeyDown, Enter, 0, false))
	check(t, a.Step(0))
	keyboard := poll(true).TreeActivation
	if keyboard == nil || keyboard.Node != second || keyboard.Source != ActivationSourceKeyboardV1 ||
		keyboard.EventIndex == nil || *keyboard.EventIndex != 0 {
		t.Fatalf("Tree keyboard invocation: %+v", keyboard)
	}
	press(t, a, second)
	check(t, tree.RowActivation(false).Err())
	count, err = a.Dispatch()
	check(t, err)
	if count != 1 || len(calls) != 1 || calls[0].Node != second {
		t.Fatal("queued Tree invocation did not dispatch the existing Item callback")
	}
	press(t, a, second)
	poll(false)
	check(t, tree.RowActivation(true).Err())
	press(t, a, second)
	plain, ok, err := a.PollNotificationV1()
	check(t, err)
	if !ok || plain.Kind != NotificationActivationV1 || plain.Node != second {
		t.Fatalf("unnegotiated Tree invocation: %+v", plain)
	}
	press(t, a, second)
	check(t, second.Remove())
	poll(false)
}

func TestTreeActivationV1Protocol(t *testing.T) {
	if os.Getenv("CUI_VALUE_FIXTURE") != "tree-activation-bad-owner" {
		t.Skip("requires synthetic Tree protocol fixture")
	}
	a := app(t)
	categories, err := a.InteractionNotificationCategoriesV1()
	check(t, err)
	if !slices.Equal(categories, []InteractionNotificationCategoryV1{InteractionTreeActivationV1}) {
		t.Fatalf("synthetic activation categories: %v", categories)
	}
	if _, ok, err := a.PollInteractionNotificationV1(); ok || err == nil {
		t.Fatal("accepted an activation with a malformed owner handle")
	}
}

func TestInteractionNotificationV1MixedFIFO(t *testing.T) {
	partial := os.Getenv("CUI_EXPECT_PARTIAL_INTERACTIONS") != ""
	if os.Getenv("CUI_VALUE_REAL") == "" && !partial {
		t.Skip("explicit bridge library required")
	}
	a := app(t)
	categories, err := a.InteractionNotificationCategoriesV1()
	check(t, err)
	base := []InteractionNotificationCategoryV1{
		InteractionScalarV1, InteractionTextV1, InteractionSelectionV1,
	}
	field := Input("filter")
	if partial {
		if !slices.Equal(categories, base) {
			t.Fatalf("partial provider categories: %v", categories)
		}
		check(t, a.Mount(Column("root").Children(field)))
		check(t, a.Step(0))
		press(t, a, field)
		check(t, a.QueueText("Quarterly ✓"))
		check(t, a.Step(0))
		n, ok, err := a.PollInteractionNotificationV1()
		check(t, err)
		if !ok || n.Value == nil || n.Value.Kind != ValueNotificationTextChangeV1 ||
			n.Value.Text.Text != "Quarterly ✓" {
			t.Fatalf("partial provider: %+v", n)
		}
		return
	}
	want := append(base, InteractionAttachmentActionV1, InteractionDialogActionV1,
		InteractionDialogCloseV1, InteractionComboBoxChangeV1, InteractionMenuCommandV1,
		InteractionDateChangeV1, InteractionTimeChangeV1, InteractionColorChangeV1,
		InteractionCommandV1, InteractionTreeChangeV1, InteractionTreeActivationV1,
		InteractionInputSubmitV1, InteractionDisclosureChangeV1, InteractionDataTableV1, InteractionDataTableColumnV1,
		InteractionDataTableRowHeaderV1, InteractionDataTableSelectionSetV1, InteractionButtonGroupChangeV1)
	if !slices.Equal(categories, want) {
		t.Fatalf("current provider categories: %v", categories)
	}

	menuCallbacks, groupCallbacks := 0, 0
	refresh := Item("refresh", "Refresh")
	menu := Menu("commands").Text("Commands").Children(refresh).Selected(refresh).
		OnChange(func(event Event) {
			if event.Selected != refresh {
				t.Errorf("legacy menu command: %+v", event)
			}
			menuCallbacks++
		})
	day := Button("day").Text("Day")
	week := Button("week").Text("Week")
	group := ButtonGroup("range").Children(day, week).ButtonGroupSelection(ButtonGroupSingle, day).
		OnButtonGroupChange(func(ButtonGroupChange) { groupCallbacks++ })
	check(t, a.Mount(Column("root").GapPx(12).Children(menu, field, group)))
	check(t, a.Step(0))
	press(t, a, menu)
	press(t, a, refresh)
	press(t, a, field)
	check(t, a.QueueText("Quarterly ✓"))
	check(t, a.Step(0))
	press(t, a, week)

	next := func() InteractionNotificationV1 {
		t.Helper()
		n, ok, err := a.PollInteractionNotificationV1()
		check(t, err)
		if !ok {
			t.Fatal("interaction missing")
		}
		return n
	}
	command := next().MenuCommand
	edit := next().Value
	click := next().Value
	check(t, week.Remove())
	change := next().ButtonGroupChange
	if command == nil || command.Node != menu || command.CommandNode != refresh ||
		command.Legacy.Type != 2 || command.Source != ActivationSourcePointerV1 {
		t.Fatalf("unexpected Menu command: %+v", command)
	}
	if edit == nil || edit.Kind != ValueNotificationTextChangeV1 || edit.Node != field ||
		edit.Text.Text != "Quarterly ✓" || edit.Frame <= command.Frame {
		t.Fatalf("unexpected Input change: %+v", edit)
	}
	if click == nil || click.Kind != ValueNotificationActivationV1 || click.Node != week ||
		click.Frame <= edit.Frame {
		t.Fatalf("unexpected Button activation: %+v", click)
	}
	if change == nil || change.Node != group || change.Handle != change.Legacy.Handle ||
		change.Frame != click.Frame || change.Mode != ButtonGroupSingle ||
		change.ActivatedButton != nil || change.ActivatedHandle != click.Handle ||
		!slices.Equal(change.SelectedButtons, []*Node{nil}) ||
		!slices.Equal(change.SelectedHandles, []Handle{click.Handle}) ||
		change.Legacy.SelectedHandle != click.Handle || !change.HasSource ||
		change.Source != ButtonGroupSourcePointer || !change.HasEventIndex {
		t.Fatalf("unexpected ButtonGroup change: %+v", change)
	}
	_, ok, err := a.PollInteractionNotificationV1()
	check(t, err)
	if ok {
		t.Fatal("the mixed queue should be empty")
	}
	count, err := a.Dispatch()
	check(t, err)
	if count != 0 || menuCallbacks != 0 || groupCallbacks != 0 {
		t.Fatal("manual polling replayed handlers")
	}
	press(t, a, menu)
	press(t, a, refresh)
	count, err = a.Dispatch()
	check(t, err)
	if count != 1 || menuCallbacks != 1 || groupCallbacks != 0 {
		t.Fatal("manual polling changed legacy callback dispatch")
	}
	check(t, a.Close())
	if edit.Text.Text != "Quarterly ✓" || change.SelectedHandles[0] != click.Handle {
		t.Fatal("copied payload changed after close")
	}
}

func TestPickerInteractionV1(t *testing.T) {
	partial := os.Getenv("CUI_EXPECT_PARTIAL_INTERACTIONS") != ""
	if os.Getenv("CUI_VALUE_REAL") == "" && !partial {
		t.Skip("explicit bridge library required")
	}
	a, err := New(Options{Width: 800, Height: 800})
	check(t, err)
	defer func() { check(t, a.Close()) }()
	calendar := Calendar("calendar").Date(Date{2024, 2, 27})
	timeField := TimeField("opens").Time(Time{9, 45, 30})
	color := ColorPicker("accent").ColorRGBA(0xff0000ff)
	date := DatePicker("launch").Date(Date{2024, 2, 27})
	saved := Button("save").Text("Save")
	for _, node := range []*Node{calendar, timeField, color, date} {
		node.OnChange(func(Event) { t.Error("manual polling replayed a picker handler") })
	}
	check(t, a.Mount(Column("root").Children(calendar, timeField, color, date, saved)))
	check(t, a.Step(.016))
	click := func(rect Rect, fraction float32) {
		x, y := rect.X+rect.Width*fraction, rect.Y+rect.Height/2
		check(t, a.QueuePointer(PointerDown, x, y))
		check(t, a.QueuePointer(PointerUp, x, y))
		check(t, a.Step(.016))
	}
	rect, err := a.CalendarDayBounds(calendar, Date{2024, 2, 29})
	check(t, err)
	click(rect, .5)
	press(t, a, saved)
	rect, err = a.Bounds(timeField)
	check(t, err)
	click(rect, .22)
	queueKey := func(key Key) {
		check(t, a.QueueKey(KeyDown, key, 0, false))
		check(t, a.QueueKey(KeyUp, key, 0, false))
	}
	queueKey(Up)
	queueKey(Up)
	check(t, a.Step(.016))
	rect, err = a.ColorPartBounds(color, 3)
	check(t, err)
	click(rect, .5)
	press(t, a, date)
	for _, key := range []Key{Right, Enter} {
		queueKey(key)
		check(t, a.Step(.016))
	}
	check(t, calendar.SetDate(Date{2024, 1, 1}))
	check(t, timeField.SetTime(Time{18, 0, 0}))
	check(t, color.SetColorRGBA(0x12345678))
	check(t, date.SetDate(Date{2024, 1, 1}))
	check(t, a.Step(.016))
	next := func() InteractionNotificationV1 {
		n, ok, err := a.PollInteractionNotificationV1()
		check(t, err)
		if !ok {
			t.Fatal("missing interaction notification")
		}
		return n
	}
	day, activation, clock, accent, chosen := next(), next(), next(), next(), next()
	if activation.Value == nil || activation.Value.Kind != ValueNotificationActivationV1 ||
		activation.Value.Node != saved {
		t.Fatalf("unexpected activation: %+v", activation.Value)
	}
	if partial {
		for i, event := range []InteractionNotificationV1{day, clock, accent, chosen} {
			want := []string{"2024-02-29", "11:45:30", "#FF000080", "2024-02-28"}[i]
			if event.Value == nil || event.Value.Kind != ValueNotificationLegacyV1 ||
				event.Value.Legacy.Text != want {
				t.Fatalf("legacy picker %d: %+v", i, event.Value)
			}
		}
	} else {
		if day.DateChange == nil || clock.TimeChange == nil || accent.ColorChange == nil ||
			chosen.DateChange == nil {
			t.Fatal("missing typed picker payload")
		}
		d, h, rgba, last := day.DateChange, clock.TimeChange, accent.ColorChange, chosen.DateChange
		if d.Date != (Date{2024, 2, 29}) || h.Time != (Time{11, 45, 30}) ||
			rgba.RGBA != 0xff000080 || last.Date != (Date{2024, 2, 28}) {
			t.Fatalf("unexpected values: %v %v %x %v", d.Date, h.Time, rgba.RGBA, last.Date)
		}
		if d.Node != calendar || h.Node != timeField || rgba.Node != color || last.Node != date ||
			!(d.Frame < activation.Value.Frame && activation.Value.Frame < h.Frame &&
				h.Frame < rgba.Frame && rgba.Frame < last.Frame) {
			t.Fatal("picker notification identity or FIFO order changed")
		}
	}
	count, err := a.Dispatch()
	check(t, err)
	if count != 0 {
		t.Fatal("manual polling left replayable notifications")
	}
}

func TestPickerNotificationV1Protocol(t *testing.T) {
	mode := os.Getenv("CUI_VALUE_FIXTURE")
	category, ok := map[string]InteractionNotificationCategoryV1{
		"picker-subset":       InteractionTimeChangeV1,
		"picker-bad-date":     InteractionDateChangeV1,
		"picker-bad-time":     InteractionTimeChangeV1,
		"picker-bad-color":    InteractionColorChangeV1,
		"picker-unadvertised": InteractionTimeChangeV1,
	}[mode]
	if !ok {
		t.Skip("explicit picker protocol fixture required")
	}
	a := app(t)
	categories, err := a.InteractionNotificationCategoriesV1()
	check(t, err)
	if !slices.Equal(categories, []InteractionNotificationCategoryV1{category}) {
		t.Fatalf("picker categories %v", categories)
	}
	first, present, err := a.PollInteractionNotificationV1()
	if mode != "picker-subset" {
		if err == nil || present {
			t.Fatal("accepted malformed or unadvertised picker record")
		}
		return
	}
	check(t, err)
	if !present || first.TimeChange == nil || first.TimeChange.Time != (Time{23, 59, 59}) {
		t.Fatalf("typed picker fixture: %+v", first)
	}
	second, present, err := a.PollInteractionNotificationV1()
	check(t, err)
	if !present || second.Value == nil || second.Value.Kind != ValueNotificationLegacyV1 ||
		second.Value.Legacy.Value != 0xffabcd80 || second.Value.Frame <= first.TimeChange.Frame {
		t.Fatalf("legacy picker fixture: %+v", second)
	}
	_, present, err = a.PollInteractionNotificationV1()
	check(t, err)
	if present {
		t.Fatal("fixture queue should be empty")
	}
}

func TestInteractionNotificationV1Negotiation(t *testing.T) {
	mode := os.Getenv("CUI_VALUE_FIXTURE")
	if mode != "unavailable" && mode != "no-v1" {
		t.Skip("synthetic provider required")
	}
	a := app(t)
	activations := 0
	button := Button("save").Text("Save").OnClick(func(Event) { activations++ })
	check(t, a.Mount(Column("root").Children(button)))
	check(t, a.Step(0))
	press(t, a, button)
	categories, err := a.InteractionNotificationCategoriesV1()
	if mode == "no-v1" {
		if err == nil || categories != nil {
			t.Fatal("incompatible provider reported categories")
		}
		if _, present, err := a.PollInteractionNotificationV1(); err == nil || present {
			t.Fatal("incompatible provider allowed polling")
		}
		count, err := a.Dispatch()
		check(t, err)
		if count != 1 || activations != 1 {
			t.Fatal("the pending activation did not reach the legacy callback")
		}
		return
	}
	check(t, err)
	if categories == nil || len(categories) != 0 {
		t.Fatalf("unexpected known categories: %v", categories)
	}
	n, ok, err := a.PollInteractionNotificationV1()
	check(t, err)
	if !ok || n.Value == nil || n.Value.Node != button || n.Value.Kind != ValueNotificationActivationV1 {
		t.Fatalf("zero optional mask lost ordinary activation: %+v", n)
	}
}
