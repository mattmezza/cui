package cui

import (
	"errors"
	"os"
	"slices"
	"testing"
)

func invokeMenuCommand(t *testing.T, a *App, menu *Node) {
	t.Helper()
	press(t, a, menu)
	check(t, a.QueueKey(KeyDown, Enter, 0, false))
	check(t, a.QueueKey(KeyUp, Enter, 0, false))
	check(t, a.Step(.016))
}

func TestMenuCallbacksTimingAndLifetimes(t *testing.T) {
	a := app(t)
	item := Item("csv", "CSV")
	status := Label("Ready")
	var order []string
	var captured MenuCommandNotificationV1
	menu := Menu("menu").Text("Export").Children(item).
		OnChange(func(Event) { order = append(order, "legacy") })
	enable := Button("enable").Text("Enable").OnClick(func(Event) {
		order = append(order, "enable")
		check(t, menu.SetMenuCommandHandler(func(event MenuCommandNotificationV1) {
			order = append(order, "typed")
			captured = event
			check(t, status.SetText("CSV"))
			check(t, menu.SetMenuCommandHandler(nil))
		}))
	})
	check(t, a.Mount(Column("root").Children(enable, status, menu)))
	check(t, a.Step(.016))
	press(t, a, enable)
	invokeMenuCommand(t, a, menu)
	if len(order) != 0 {
		t.Fatal("Step invoked callbacks")
	}
	dispatchEdits(t, a, 2)
	invokeMenuCommand(t, a, menu)
	invokeMenuCommand(t, a, menu)
	dispatchEdits(t, a, 2)
	if !slices.Equal(order, []string{"enable", "legacy", "typed", "legacy"}) {
		t.Fatalf("callback delivery: %v", order)
	}
	value, err := a.Text(status)
	check(t, err)
	if value != "CSV" || captured.CommandNode != item || captured.Node != menu ||
		captured.Source != ActivationSourceKeyboardV1 || captured.EventIndex == nil ||
		*captured.EventIndex != 0 || captured.Frame == 0 ||
		captured.Legacy.SelectedHandle != captured.CommandHandle || captured.Legacy.Type != 2 {
		t.Fatalf("unexpected command or UI update: %+v, %s", captured, value)
	}

	var historic MenuCommandNotificationV1
	check(t, menu.SetMenuCommandHandler(func(event MenuCommandNotificationV1) { historic = event }))
	check(t, menu.Selected(item).Err())
	check(t, a.Step(.016))
	dispatchEdits(t, a, 0)
	check(t, menu.Disabled(true).Err())
	check(t, a.Step(.016))
	press(t, a, menu)
	dispatchEdits(t, a, 0)
	check(t, menu.Disabled(false).Err())
	check(t, a.Step(.016))
	invokeMenuCommand(t, a, menu)
	notice, ok, err := a.PollMenuCommandNotificationV1()
	check(t, err)
	if !ok || notice.Command == nil || notice.Command.CommandHandle != captured.CommandHandle {
		t.Fatalf("manual poll: %+v", notice)
	}
	dispatchEdits(t, a, 0)
	if historic.Frame != 0 {
		t.Fatal("manual polling invoked a handler")
	}

	press(t, a, menu)
	press(t, a, item)
	check(t, item.Remove())
	dispatchEdits(t, a, 1)
	if historic.CommandNode != nil || historic.CommandHandle != captured.CommandHandle ||
		historic.EventIndex == nil || *historic.EventIndex != 1 ||
		historic.Source != ActivationSourcePointerV1 || historic.Frame <= captured.Frame {
		t.Fatalf("historical command: %+v", historic)
	}
	check(t, menu.Remove())
	if menu.menuCommandHandler != nil || menu.SetMenuCommandHandler(nil) == nil {
		t.Fatal("removed Menu kept its handler or accepted registration")
	}
}

func TestMenuCallbacksDropdownPrimaryAndTeardown(t *testing.T) {
	a := app(t)
	var order []string
	entry := Item("csv", "CSV")
	button := DropdownButton("export", "Run", "More").Children(entry).
		OnClick(func(Event) { order = append(order, "primary") }).
		OnChange(func(Event) { t.Fatal("typed command also reached Change") }).
		OnMenuCommand(func(event MenuCommandNotificationV1) {
			order = append(order, "command")
			if event.CommandNode != entry || event.Source != ActivationSourcePointerV1 {
				t.Fatalf("unexpected split command: %+v", event)
			}
			check(t, a.Close())
		})
	check(t, a.Mount(Column("root").Children(button)))
	check(t, a.Step(.016))
	pressPart := func(menu bool) {
		rect, err := a.DropdownPartBounds(button, menu)
		check(t, err)
		x, y := rect.X+rect.Width/2, rect.Y+rect.Height/2
		check(t, a.QueuePointer(PointerDown, x, y))
		check(t, a.QueuePointer(PointerUp, x, y))
		check(t, a.Step(.016))
	}
	pressPart(false)
	pressPart(true)
	press(t, a, entry)
	pressPart(false)
	dispatchEdits(t, a, 2)
	if !slices.Equal(order, []string{"primary", "command"}) || !a.closed || button.menuCommandHandler != nil {
		t.Fatalf("split action or shutdown: %v", order)
	}
}

func TestMenuCallbacksLegacyProvider(t *testing.T) {
	if os.Getenv("CUI_EXPECT_OLD_MENU_COMMAND") == "" {
		t.Skip("older shared provider required")
	}
	a := app(t)
	entry := Item("csv", "CSV")
	typed := func(MenuCommandNotificationV1) { t.Fatal("older provider invoked typed handler") }
	var selected *Node
	menu := Menu("menu").Text("Export").Children(entry).OnMenuCommand(typed).
		OnChange(func(event Event) { selected = event.Selected })
	root := Column("root").Children(menu)
	if err := a.Mount(root); !errors.Is(err, ErrMenuCommandNotificationsUnavailable) ||
		a.root != nil || len(a.nodes) != 0 || a.menuCommandEvents {
		t.Fatalf("invalid capability preflight: %v", err)
	}
	check(t, menu.SetMenuCommandHandler(nil))
	check(t, a.Mount(root))
	check(t, a.Step(.016))
	invokeMenuCommand(t, a, menu)
	if err := menu.SetMenuCommandHandler(typed); !errors.Is(err, ErrMenuCommandNotificationsUnavailable) {
		t.Fatalf("unexpected mounted registration: %v", err)
	}
	dispatchEdits(t, a, 1)
	if selected != entry || menu.menuCommandHandler != nil {
		t.Fatal("failed registration changed legacy delivery")
	}
}
