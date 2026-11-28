package cui

import (
	"errors"
	"os"
	"testing"
)

func deploymentComboBox() (region, europe, americas *Node) {
	europe = Item("eu", "Europe")
	americas = Item("us", "Americas")
	region = ComboBox("region", "Choose a region").Children(europe, americas).Selected(europe)
	return
}

func chooseAmericas(t *testing.T, a *App, region *Node) {
	t.Helper()
	press(t, a, region)
	check(t, a.QueueText("A"))
	check(t, a.QueueText("m"))
	check(t, a.QueueKey(KeyDown, Enter, 0, false))
	check(t, a.QueueKey(KeyUp, Enter, 0, false))
	check(t, a.Step(.016))
}

func TestComboBoxCallbacksOrderAndCopiedSelection(t *testing.T) {
	if os.Getenv("CUI_EXPECT_OLD_COMBOBOX") != "" {
		t.Skip("uses typed ComboBox changes")
	}
	a := app(t)
	region, europe, americas := deploymentComboBox()
	var changes []ComboBoxChangeNotificationV1
	region.OnChange(func(Event) { t.Fatal("legacy Change duplicated") }).
		OnComboBoxChange(func(change ComboBoxChangeNotificationV1) {
			changes = append(changes, change)
		})
	check(t, a.Mount(Column("deployment").Children(region)))
	check(t, a.Step(.016))
	chooseAmericas(t, a, region)
	if len(changes) != 0 {
		t.Fatal("callback ran during Step")
	}
	handle := Handle{uint32(americas.handle.slot), uint32(americas.handle.generation)}
	check(t, americas.Remove())
	count, err := a.Dispatch()
	check(t, err)
	if count != 2 || len(changes) != 2 {
		t.Fatalf("dispatch count %d, changes %+v", count, changes)
	}
	query, selection := changes[0], changes[1]
	if query.Reason != ComboBoxQueryChange || selection.Reason != ComboBoxSelectionChange ||
		query.Query != "Am" || selection.Query != "Am" || query.Frame != selection.Frame ||
		query.Node != region || selection.Node != region || query.SelectedNode != europe ||
		selection.SelectedNode != nil || selection.SelectedHandle != handle {
		t.Fatalf("query %+v; selection %+v", query, selection)
	}
	check(t, region.SetText("programmatic"))
	region.Disabled(true)
	check(t, a.Step(.016))
	check(t, a.QueueText("ignored"))
	check(t, a.Step(.016))
	count, err = a.Dispatch()
	check(t, err)
	if count != 0 {
		t.Fatal("a setter or disabled input emitted a record")
	}
	check(t, a.Close())
	if selection.Query != "Am" || selection.SelectedHandle != handle {
		t.Fatal("copied payload changed after closing")
	}
}

func TestComboBoxCallbacksClearInASharedDrainAndManualPoll(t *testing.T) {
	if os.Getenv("CUI_EXPECT_OLD_COMBOBOX") != "" {
		t.Skip("uses typed ComboBox changes")
	}
	a := app(t)
	region, europe, americas := deploymentComboBox()
	status := Label("Ready")
	var reason []string
	region.OnChange(func(change Event) {
		if change.Text != "Am" || change.Selected != americas {
			t.Fatalf("unexpected ordinary change %+v", change)
		}
		reason = append(reason, "selection")
	})
	export := Item("export", "Export report")
	command := Command("actions").Children(export).OnCommandActivate(func(event CommandNotificationV1) {
		if event.Node != export {
			t.Fatalf("unexpected command %+v", event)
		}
		reason = append(reason, "command")
	})
	check(t, a.Mount(Column("deployment").Children(region, command, status)))
	check(t, a.Step(.016))
	check(t, region.SetComboBoxChangeHandler(func(change ComboBoxChangeNotificationV1) {
		if change.Reason != ComboBoxQueryChange || change.SelectedNode != europe {
			t.Fatalf("unexpected typed change %+v", change)
		}
		reason = append(reason, "query")
		check(t, region.SetComboBoxChangeHandler(nil))
		check(t, status.SetText(change.Query))
	}))
	chooseAmericas(t, a, region)
	bounds, err := a.CommandItemBounds(command, export)
	check(t, err)
	check(t, a.QueuePointer(PointerDown, bounds.X+bounds.Width/2, bounds.Y+bounds.Height/2))
	check(t, a.QueuePointer(PointerUp, bounds.X+bounds.Width/2, bounds.Y+bounds.Height/2))
	check(t, a.Step(.016))
	count, err := a.Dispatch()
	check(t, err)
	if count != 3 || len(reason) != 3 || reason[0] != "query" || reason[1] != "selection" || reason[2] != "command" {
		t.Fatalf("dispatch count %d, changes %q", count, reason)
	}

	check(t, region.SetComboBoxChangeHandler(func(ComboBoxChangeNotificationV1) {
		t.Fatal("manual poll replayed")
	}))
	region.Selected(europe)
	check(t, region.SetText(""))
	check(t, a.Step(.016))
	chooseAmericas(t, a, region)
	for _, want := range []ComboBoxChangeReason{ComboBoxQueryChange, ComboBoxSelectionChange} {
		event, ok, err := a.PollComboBoxNotificationV1()
		check(t, err)
		if !ok || event.Change == nil || event.Change.Reason != want {
			t.Fatalf("unexpected manual record %+v", event)
		}
	}
	count, err = a.Dispatch()
	check(t, err)
	if count != 0 {
		t.Fatal("manual poll left events queued")
	}
	region.Selected(europe)
	check(t, region.SetText(""))
	check(t, a.Step(.016))
	chooseAmericas(t, a, region)
	check(t, region.Remove())
	count, err = a.Dispatch()
	check(t, err)
	if count != 0 || region.comboboxChangeHandler != nil {
		t.Fatal("removing the owner retained callback or events")
	}
}

func TestComboBoxCallbacksLegacyProvider(t *testing.T) {
	if os.Getenv("CUI_EXPECT_OLD_COMBOBOX") == "" {
		t.Skip("requires a provider without typed ComboBox changes")
	}
	a := app(t)
	region, _, americas := deploymentComboBox()
	var ordinary []Event
	reject := func(ComboBoxChangeNotificationV1) { t.Fatal("unexpected typed delivery") }
	root := Column("deployment").Children(region.OnChange(func(event Event) {
		ordinary = append(ordinary, event)
	}).OnComboBoxChange(reject))
	if err := a.Mount(root); !errors.Is(err, ErrComboBoxNotificationsUnavailable) || region.app != nil {
		t.Fatalf("preflight error %v, mounted %v", err, region.app != nil)
	}
	check(t, region.SetComboBoxChangeHandler(nil))
	check(t, a.Mount(root))
	check(t, a.Step(.016))
	chooseAmericas(t, a, region)
	if err := region.SetComboBoxChangeHandler(reject); !errors.Is(err, ErrComboBoxNotificationsUnavailable) {
		t.Fatalf("registration error: %v", err)
	}
	count, err := a.Dispatch()
	check(t, err)
	if count != 2 || len(ordinary) != 2 || ordinary[1].Selected != americas || ordinary[1].Text != "Am" {
		t.Fatalf("legacy count %d, records %+v", count, ordinary)
	}
}
