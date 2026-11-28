package cui

import (
	"errors"
	"os"
	"slices"
	"testing"
)

func queueTreeClick(t *testing.T, a *App, node *Node, offset float32) {
	t.Helper()
	rect, err := a.Bounds(node)
	check(t, err)
	if rect.Width <= 0 || rect.Height <= 0 {
		t.Fatalf("Tree row has no bounds: %+v", rect)
	}
	if offset == 0 {
		offset = rect.Width / 2
	}
	x, y := rect.X+offset, rect.Y+rect.Height/2
	check(t, a.QueuePointer(PointerDown, x, y))
	check(t, a.QueuePointer(PointerUp, x, y))
}

func TestTreeCallbacksOrderAndCopiedEvidence(t *testing.T) {
	a := app(t)
	var order []string
	var changes []TreeChangeNotificationV1
	var activations []TreeActivationNotificationV1
	folder := Item("docs", "Documents").Checked(true).OnChange(func(Event) { t.Fatal("duplicate branch Change") })
	notes := Item("notes", "Release notes").Depth(1)
	overview := Item("overview", "Overview").OnClick(func(Event) { t.Fatal("duplicate Item Click") })
	listing := Tree("files").Children(folder, notes, overview).Selected(folder).
		OnChange(func(Event) { t.Fatal("duplicate selection Change") }).
		OnTreeChange(func(event TreeChangeNotificationV1) {
			order = append(order, "change")
			changes = append(changes, event)
		}).OnTreeActivate(func(event TreeActivationNotificationV1) {
		order = append(order, "invoke")
		activations = append(activations, event)
	})
	supportsChange, err := a.SupportsTreeChangeNotifications()
	check(t, err)
	supportsActivation, err := a.SupportsTreeRowActivation()
	check(t, err)
	if !supportsChange || !supportsActivation {
		t.Fatal("Tree notification capability missing")
	}
	check(t, a.Mount(Column("root").Children(listing)))
	check(t, a.Step(.016))
	queueTreeClick(t, a, folder, 12)
	queueTreeClick(t, a, overview, 0)
	check(t, a.QueueKey(KeyDown, Enter, 0, false))
	check(t, a.QueueKey(KeyUp, Enter, 0, false))
	check(t, a.Step(.016))
	if len(order) != 0 {
		t.Fatal("Step invoked a handler")
	}
	dispatchEdits(t, a, 4)
	if !slices.Equal(order, []string{"change", "change", "invoke", "invoke"}) {
		t.Fatalf("Tree callback order: %v", order)
	}
	selection, expansion := changes[0], changes[1]
	if selection.Selection == nil || selection.Node != listing ||
		selection.Selection.PreviousNode != folder || selection.Selection.SelectedNode != overview ||
		selection.Source != ActivationSourcePointerV1 || selection.EventIndex == nil || *selection.EventIndex != 3 {
		t.Fatalf("selection: %+v", selection)
	}
	if expansion.Expansion == nil || expansion.Node != folder || expansion.Expansion.TreeNode != listing ||
		expansion.Expansion.Expanded || expansion.Source != ActivationSourcePointerV1 ||
		expansion.EventIndex == nil || *expansion.EventIndex != 1 || expansion.Frame != selection.Frame {
		t.Fatalf("expansion: %+v", expansion)
	}
	for i, source := range []ActivationSourceV1{ActivationSourcePointerV1, ActivationSourceKeyboardV1} {
		event := activations[i]
		if event.Node != overview || event.TreeHandle != selection.Handle || event.TreeNode != listing ||
			event.Frame != selection.Frame || event.Source != source || event.EventIndex == nil ||
			*event.EventIndex != uint32(3+i) {
			t.Fatalf("invocation %d: %+v", i, event)
		}
	}
	queueTreeClick(t, a, folder, 0)
	queueTreeClick(t, a, overview, 0)
	check(t, a.Step(.016))
	dispatchEdits(t, a, 2)
	if len(changes) != 2 || activations[2].Node != folder || activations[3].Node != overview {
		t.Fatal("a net-zero selection did not preserve both invocations")
	}
	press(t, a, overview)
	typed, ok, err := a.PollInteractionNotificationV1()
	check(t, err)
	if !ok || typed.TreeActivation == nil || typed.TreeActivation.Handle != activations[0].Handle {
		t.Fatalf("manual poll: %+v", typed)
	}
	dispatchEdits(t, a, 0)
	check(t, a.QueueText("d"))
	check(t, a.Step(.016))
	dispatchEdits(t, a, 1)
	typeahead := changes[2]
	if typeahead.Selection == nil || typeahead.Selection.SelectedNode != folder ||
		typeahead.Source != ActivationSourceUnknownV1 || typeahead.EventIndex == nil || *typeahead.EventIndex != 0 {
		t.Fatalf("typeahead evidence: %+v", typeahead)
	}
}

func TestTreeCallbacksMixedDrainAndIndependentCapture(t *testing.T) {
	a := app(t)
	var order []string
	record := func(name string) { order = append(order, name) }
	folder := Item("folder", "Documents").Checked(true).OnChange(func(Event) { record("ordinary expansion") })
	notes := Item("notes", "Release notes").Depth(1)
	overview := Item("overview", "Overview").OnClick(func(Event) { record("ordinary click") })
	blocked := Item("blocked", "Blocked").Disabled(true)
	status := Label("Select a document")
	listing := Tree("files").Children(folder, notes, overview, blocked).Selected(folder).
		OnChange(func(Event) { record("ordinary selection") })
	enable := Button("enable").Text("Enable").OnClick(func(Event) {
		record("enable")
		check(t, listing.SetTreeChangeHandler(func(event TreeChangeNotificationV1) {
			if event.Expansion != nil {
				record("expansion")
			} else {
				record("selection")
			}
		}))
	})
	menu := Menu("formats").Text("Formats").Children(Item("csv", "CSV")).
		OnMenuCommand(func(MenuCommandNotificationV1) { record("menu") })
	field := Input("note").Text("Notes").OnSubmit(func(InputSubmitNotificationV1) { record("submit") })
	check(t, a.Mount(Column("root").Children(enable, listing, menu, status, field)))
	check(t, a.Step(.016))
	press(t, a, enable)
	queueTreeClick(t, a, folder, 12)
	check(t, a.Step(.016))
	dispatchEdits(t, a, 2)
	if !slices.Equal(order, []string{"enable", "ordinary expansion"}) {
		t.Fatalf("first registration mid-drain: %v", order)
	}
	order = nil
	check(t, listing.SetTreeActivateHandler(func(event TreeActivationNotificationV1) {
		if event.Node != overview || event.TreeNode != listing {
			t.Fatalf("wrong activation owner: %+v", event)
		}
		record("activate")
		check(t, status.SetText("Opened Overview"))
		check(t, listing.SetTreeActivateHandler(nil))
	}))
	invokeMenuCommand(t, a, menu)
	queueTreeClick(t, a, folder, 12)
	queueTreeClick(t, a, overview, 0)
	queueTreeClick(t, a, overview, 0)
	check(t, a.Step(.016))
	check(t, listing.RowActivation(false).Err())
	press(t, a, field)
	queueCommandKeys(t, a, Enter)
	dispatchEdits(t, a, 6)
	if !slices.Equal(order, []string{"menu", "selection", "expansion", "activate", "ordinary click", "submit"}) {
		t.Fatalf("mixed FIFO: %v", order)
	}
	press(t, a, overview)
	press(t, a, blocked)
	dispatchEdits(t, a, 0)
	check(t, listing.SetTreeChangeHandler(nil))
	check(t, listing.RowActivation(true).Err())
	queueTreeClick(t, a, folder, 12)
	check(t, a.Step(.016))
	press(t, a, overview)
	dispatchEdits(t, a, 2)
	if !slices.Equal(order[6:], []string{"ordinary expansion", "ordinary click"}) {
		t.Fatalf("ordinary branches after clearing: %v", order)
	}
}

func TestTreeCallbacksOwnerRemovalAndClose(t *testing.T) {
	a := app(t)
	row := Item("notes", "Notes")
	listing := Tree("files").Children(row).Selected(row).
		OnTreeActivate(func(TreeActivationNotificationV1) { t.Fatal("stale row invoked") })
	remove := Button("remove").Text("Remove").OnClick(func(Event) { check(t, listing.Remove()) })
	check(t, a.Mount(Column("root").Children(remove, listing)))
	check(t, a.Step(.016))
	press(t, a, remove)
	press(t, a, row)
	dispatchEdits(t, a, 1)
	if listing.treeActivateHandler != nil || listing.SetTreeActivateHandler(nil) == nil {
		t.Fatal("removed Tree retained a handler or accepted registration")
	}

	a = app(t)
	item := Item("row", "Row")
	var historic TreeActivationNotificationV1
	active := Tree("active").Children(item).Selected(item).OnTreeActivate(func(event TreeActivationNotificationV1) {
		historic = event
		check(t, a.Close())
	})
	check(t, a.Mount(Column("root").Children(active)))
	check(t, a.Step(.016))
	press(t, a, item)
	press(t, a, item)
	dispatchEdits(t, a, 1)
	if !a.closed || active.treeActivateHandler != nil || historic.Node != item ||
		historic.TreeNode != active || historic.TreeHandle.Slot == 0 {
		t.Fatalf("shutdown or copied identity: %+v", historic)
	}
}

func TestTreeCallbacksLegacyProvider(t *testing.T) {
	if os.Getenv("CUI_EXPECT_OLD_TREE_CALLBACKS") == "" {
		t.Skip("requires an older Tree provider")
	}
	a := app(t)
	changeSupported, err := a.SupportsTreeChangeNotifications()
	check(t, err)
	activationSupported, err := a.SupportsTreeRowActivation()
	check(t, err)
	if changeSupported || activationSupported {
		t.Fatal("fixture advertises typed Tree capabilities")
	}
	legacyChanges := 0
	first := Item("first", "First")
	second := Item("second", "Second").OnClick(func(Event) { t.Fatal("default capture enabled") })
	change := func(TreeChangeNotificationV1) { t.Fatal("unsupported typed change") }
	activate := func(TreeActivationNotificationV1) { t.Fatal("unsupported typed activation") }
	listing := Tree("files").Children(first, second).Selected(first).
		OnChange(func(Event) { legacyChanges++ }).OnTreeChange(change)
	root := Column("root").Children(listing)
	if err := a.Mount(root); !errors.Is(err, ErrTreeChangeNotificationsUnavailable) || len(a.nodes) != 0 {
		t.Fatalf("unsupported change mount: %v", err)
	}
	check(t, listing.SetTreeChangeHandler(nil))
	check(t, listing.SetTreeActivateHandler(activate))
	check(t, listing.RowActivation(false).Err())
	if err := a.Mount(root); !errors.Is(err, ErrTreeRowActivationUnavailable) || len(a.nodes) != 0 {
		t.Fatalf("unsupported activation mount: %v", err)
	}
	check(t, listing.SetTreeActivateHandler(nil))
	check(t, a.Mount(root))
	check(t, a.Step(.016))
	if err := listing.SetTreeActivateHandler(activate); !errors.Is(err, ErrTreeRowActivationUnavailable) {
		t.Fatalf("unsupported mounted activation: %v", err)
	}
	if err := listing.SetTreeChangeHandler(change); !errors.Is(err, ErrTreeChangeNotificationsUnavailable) {
		t.Fatalf("unsupported mounted change: %v", err)
	}
	press(t, a, second)
	dispatchEdits(t, a, 1)
	if legacyChanges != 1 || listing.treeRowActivation || a.treeChangeEvents || a.treeActivationEvents {
		t.Fatal("failed opt-in changed ordinary delivery")
	}
}
