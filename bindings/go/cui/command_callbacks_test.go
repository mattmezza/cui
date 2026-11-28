package cui

import (
	"errors"
	"os"
	"slices"
	"testing"
)

func queueCommandKeys(t *testing.T, app *App, keys ...Key) {
	t.Helper()
	for _, key := range keys {
		check(t, app.QueueKey(KeyDown, key, 0, false))
		check(t, app.QueueKey(KeyUp, key, 0, false))
	}
	check(t, app.Step(.016))
}

func clickCommandItem(t *testing.T, app *App, palette, item *Node) {
	t.Helper()
	bounds, err := app.CommandItemBounds(palette, item)
	check(t, err)
	clickRect(t, app, bounds)
}

func TestCommandCallbacksOrderAndSnapshot(t *testing.T) {
	a := app(t)
	open := Item("open", "Open report")
	export := Item("export", "Export report").OnClick(func(Event) { t.Fatal("duplicate Click") })
	var received []CommandNotificationV1
	record := func(event CommandNotificationV1) { received = append(received, event) }
	palette := Command("actions").Children(open, export).
		OnChange(func(Event) { t.Fatal("duplicate Change") }).
		OnCommandChange(record).OnCommandActivate(record)
	supported, err := a.SupportsCommandNotifications()
	check(t, err)
	if !supported {
		t.Fatal("Command category not advertised")
	}
	check(t, a.Mount(Column("root").Children(palette)))
	check(t, a.Step(.016))
	queueCommandKeys(t, a, Tab)
	queueCommandKeys(t, a, Down, Enter, Enter)
	if len(received) != 0 {
		t.Fatal("Step dispatched callbacks")
	}
	dispatchEdits(t, a, 3)
	if len(received) != 3 {
		t.Fatalf("expected three callbacks, got %d", len(received))
	}
	for i, want := range []CommandReasonV1{CommandSelectionV1, CommandActivateV1, CommandActivateV1} {
		event := received[i]
		if event.Reason != want || event.Frame != received[0].Frame ||
			event.Source != CommandSourceKeyboardV1 || event.EventIndex == nil ||
			*event.EventIndex != uint32(2*i) {
			t.Fatalf("record %d: %+v", i, event)
		}
	}
	selection, confirmation := received[0], received[1]
	if selection.Node != palette || selection.RelatedNode != export || selection.Query == nil ||
		*selection.Query != "" || confirmation.Node != export || confirmation.RelatedNode != palette ||
		confirmation.Query != nil || confirmation.Handle != received[2].Handle {
		t.Fatalf("origins and contents: %+v / %+v", selection, confirmation)
	}
	queueCommandKeys(t, a, Enter)
	manual, ok, err := a.PollInteractionNotificationV1()
	check(t, err)
	if !ok || manual.Command == nil || manual.Command.Handle != confirmation.Handle {
		t.Fatalf("manual confirmation: %+v", manual)
	}
	dispatchEdits(t, a, 0)
	check(t, palette.Disabled(true).Err())
	check(t, a.Step(.016))
	queueCommandKeys(t, a, Enter)
	dispatchEdits(t, a, 0)
	if len(received) != 3 {
		t.Fatal("callback replay or disabled delivery")
	}
}

func TestCommandCallbacksFallbackAndMixedDrain(t *testing.T) {
	a := app(t)
	var order []string
	record := func(name string) { order = append(order, name) }
	export := Item("export", "Résumé export").OnClick(func(Event) { record("click") })
	status := Label("Ready")
	palette := Command("actions").Children(Item("open", "Open"), export).
		OnChange(func(Event) { record("change") })
	enable := Button("enable").Text("Enable").OnClick(func(Event) {
		record("enable")
		check(t, palette.SetCommandChangeHandler(func(event CommandNotificationV1) {
			if event.Reason != CommandQueryV1 || event.Query == nil || *event.Query != "résumé" ||
				event.EventIndex != nil || event.Source != CommandSourceProgrammaticV1 {
				t.Fatalf("unexpected query snapshot: %+v", event)
			}
			record("query")
		}))
		check(t, palette.SetCommandActivateHandler(func(event CommandNotificationV1) {
			if event.Node != export || event.RelatedNode != palette ||
				event.Source != CommandSourcePointerV1 || event.EventIndex == nil || *event.EventIndex != 1 {
				t.Fatalf("unexpected pointer confirmation: %+v", event)
			}
			record("activate")
			check(t, status.SetText("Exported"))
			check(t, palette.SetCommandActivateHandler(nil))
		}))
	})
	menu := Menu("formats").Text("Formats").Children(Item("csv", "CSV")).
		OnMenuCommand(func(MenuCommandNotificationV1) { record("menu") })
	field := Input("field").Text("Notes").OnSubmit(func(event InputSubmitNotificationV1) { record("submit") })
	check(t, a.Mount(Column("root").Children(enable, palette, status, menu, field)))
	check(t, a.Step(.016))
	press(t, a, enable)
	check(t, palette.SetText("  résumé "))
	check(t, a.Step(.016))
	clickCommandItem(t, a, palette, export)
	dispatchEdits(t, a, 4)
	if !slices.Equal(order, []string{"enable", "change", "change", "click"}) {
		t.Fatalf("category enabled mid-drain: %v", order)
	}
	order = nil
	invokeMenuCommand(t, a, menu)
	check(t, palette.SetText("résumé"))
	check(t, a.Step(.016))
	clickCommandItem(t, a, palette, export)
	clickCommandItem(t, a, palette, export)
	press(t, a, field)
	queueCommandKeys(t, a, Enter)
	dispatchEdits(t, a, 5)
	if !slices.Equal(order, []string{"menu", "query", "activate", "click", "submit"}) {
		t.Fatalf("mixed FIFO: %v", order)
	}
	message, err := a.Text(status)
	check(t, err)
	if message != "Exported" {
		t.Fatalf("callback could not update widget: %q", message)
	}
}

func TestCommandCallbacksRemoval(t *testing.T) {
	a := app(t)
	first := Item("first", "Open")
	retired := Command("retired").Children(first).OnCommandActivate(func(CommandNotificationV1) {
		t.Fatal("stale activation reached retired palette")
	})
	remove := Button("remove").Text("Remove").OnClick(func(Event) { check(t, retired.Remove()) })
	check(t, a.Mount(Column("root").Children(remove, retired)))
	check(t, a.Step(.016))
	press(t, a, remove)
	clickCommandItem(t, a, retired, first)
	dispatchEdits(t, a, 1)
	if retired.commandActivateHandler != nil || retired.SetCommandActivateHandler(nil) == nil {
		t.Fatal("removed palette kept a handler or accepted registration")
	}
}

func TestCommandCallbacksClose(t *testing.T) {
	a := app(t)
	last := Item("export", "Export")
	var snapshot CommandNotificationV1
	active := Command("active").Children(last).OnCommandActivate(func(event CommandNotificationV1) {
		snapshot = event
		check(t, a.Close())
	})
	check(t, a.Mount(Column("root").Children(active)))
	check(t, a.Step(.016))
	clickCommandItem(t, a, active, last)
	clickCommandItem(t, a, active, last)
	dispatchEdits(t, a, 1)
	if !a.closed || active.commandActivateHandler != nil || snapshot.Node != last ||
		snapshot.RelatedNode != active || snapshot.Handle.Slot == 0 {
		t.Fatalf("shutdown or copied snapshot: %+v", snapshot)
	}
}

func TestCommandCallbacksLegacyProvider(t *testing.T) {
	if os.Getenv("CUI_EXPECT_OLD_COMMAND_CALLBACKS") == "" {
		t.Skip("requires an older Command provider")
	}
	a := app(t)
	supported, err := a.SupportsCommandNotifications()
	check(t, err)
	if supported {
		t.Fatal("fixture advertises Command notifications")
	}
	var order []string
	item := Item("export", "Export").OnClick(func(Event) { order = append(order, "click") })
	typed := func(CommandNotificationV1) { t.Fatal("unexpected typed callback") }
	palette := Command("actions").Children(Item("open", "Open"), item).
		OnChange(func(Event) { order = append(order, "change") }).
		OnCommandChange(typed).OnCommandActivate(typed)
	root := Column("root").Children(palette)
	if err := a.Mount(root); !errors.Is(err, ErrCommandNotificationsUnavailable) ||
		a.root != nil || len(a.nodes) != 0 || a.commandEvents {
		t.Fatalf("unsupported mount changed state: %v", err)
	}
	check(t, palette.SetCommandChangeHandler(nil))
	check(t, palette.SetCommandActivateHandler(nil))
	check(t, a.Mount(root))
	check(t, a.Step(.016))
	check(t, palette.SetText("export"))
	check(t, a.Step(.016))
	clickCommandItem(t, a, palette, item)
	for _, register := range []func(func(CommandNotificationV1)) error{
		palette.SetCommandChangeHandler, palette.SetCommandActivateHandler,
	} {
		if err := register(typed); !errors.Is(err, ErrCommandNotificationsUnavailable) {
			t.Fatalf("unsupported handler registration: %v", err)
		}
	}
	dispatchEdits(t, a, 3)
	if !slices.Equal(order, []string{"change", "change", "click"}) {
		t.Fatalf("legacy delivery: %v", order)
	}
}
