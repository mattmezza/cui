package cui

import (
	"errors"
	"os"
	"slices"
	"testing"
)

func TestDialogCallbacksOrderAndManualPolling(t *testing.T) {
	a := app(t)
	var order []string
	var actions []DialogActionNotificationV1
	var saved DialogCompletedCloseNotificationV1
	owner := Dialog("report", "Publish the report?", "").
		OnClose(func(Event) { t.Fatal("typed close also invoked legacy Close") }).
		OnCloseNotification(func(e DialogCompletedCloseNotificationV1) {
			order = append(order, "close")
			saved = e
		})
	button := Button("publish").Text("Publish").DialogAction(DialogActionConfirm).
		OnClick(func(Event) { order = append(order, "click") }).
		OnDialogAction(func(e DialogActionNotificationV1) {
			order = append(order, "action")
			actions = append(actions, e)
		})
	owner.DialogOptions(&DialogOptions{Centered: true}).
		Children(DialogSlot("footer", DialogFooter).Children(button)).Open(true)
	check(t, a.Mount(Column("root").Children(owner)))
	check(t, a.Step(0))
	queueDialogClick(t, a, button)
	queueDialogClick(t, a, button)
	check(t, a.Step(0))
	check(t, button.DialogAction(DialogActionNone).Err())
	if len(order) != 0 {
		t.Fatal("Step dispatched callbacks")
	}
	dispatchEdits(t, a, 3)
	if !slices.Equal(order, []string{"action", "action", "close"}) {
		t.Fatalf("callback order: %v", order)
	}
	for _, e := range actions {
		if e.Node != button || e.Dialog != owner || e.Role != DialogActionConfirm ||
			e.Frame == 0 || e.Frame != saved.Frame || e.Source != ActivationSourcePointerV1 ||
			e.EventIndex == nil || e.Handle == (Handle{}) || e.DialogHandle != saved.Handle {
			t.Fatalf("lost captured action: %+v", e)
		}
	}
	if *actions[0].EventIndex >= *actions[1].EventIndex || saved.Node != owner ||
		saved.Result != SurfaceAccepted || saved.Cause != nil || saved.Source != ActivationSourceUnknownV1 ||
		saved.EventIndex != nil || saved.Legacy.Value != SurfaceAccepted {
		t.Fatalf("expected result-only close after both activations: %+v", saved)
	}

	check(t, owner.Open(true).Err())
	check(t, a.Step(0))
	press(t, a, button)
	dispatchEdits(t, a, 1)
	if order[len(order)-1] != "click" {
		t.Fatal("ordinary activation lost its legacy Click")
	}
	check(t, button.DialogAction(DialogActionCancel).Err())
	press(t, a, button)
	legacy, ok, err := a.PollEvent()
	check(t, err)
	if !ok || legacy.Type != 1 || legacy.Node != button {
		t.Fatalf("ordinary poll changed with typed callbacks active: %+v", legacy)
	}
	generic := nextDialogInteraction(t, a).Value
	if generic == nil || generic.Node != owner || generic.Surface == nil ||
		generic.Surface.Result != SurfaceCancelled {
		t.Fatalf("expected the independent owner result: %+v", generic)
	}
	dispatchEdits(t, a, 0)
	if len(order) != 4 {
		t.Fatalf("manual polling replayed callbacks: %v", order)
	}
	check(t, a.Close())
	if button.dialogActionHandler != nil || owner.closeNotificationHandler != nil ||
		*actions[0].EventIndex >= *actions[1].EventIndex || saved.Result != SurfaceAccepted {
		t.Fatal("app teardown retained handlers or altered copied evidence")
	}
}

func TestDialogCallbacksRegistrationDuringDispatch(t *testing.T) {
	a := app(t)
	var order []string
	var closes []DialogCompletedCloseNotificationV1
	owner := AlertDialog("report", "Discard the draft?", "").
		OnClose(func(Event) { order = append(order, "legacy close") })
	button := Button("cancel").Text("Cancel").DialogAction(DialogActionCancel).
		OnClick(func(Event) { order = append(order, "legacy click") })
	button.OnDialogAction(func(DialogActionNotificationV1) {
		order = append(order, "action")
		check(t, button.SetDialogActionHandler(nil))
		check(t, owner.SetCloseNotificationHandler(func(e DialogCompletedCloseNotificationV1) {
			order = append(order, "close")
			closes = append(closes, e)
			if e.Cause != nil && *e.Cause == DialogCloseEscape {
				check(t, owner.Open(true).Err())
			}
		}))
	})
	owner.DialogOptions(&DialogOptions{Centered: true}).
		Children(DialogSlot("footer", DialogFooter).Children(button)).Open(true)
	check(t, a.Mount(Column("root").Children(owner)))
	check(t, a.Step(0))
	queueDialogClick(t, a, button)
	queueDialogClick(t, a, button)
	check(t, a.Step(0))
	dispatchEdits(t, a, 3)
	if !slices.Equal(order, []string{"action", "legacy click", "legacy close"}) {
		t.Fatalf("category snapshot or live handler mutation: %v", order)
	}

	check(t, owner.Open(true).Err())
	check(t, a.Step(0))
	check(t, a.QueueKey(KeyDown, Escape, 0, false))
	check(t, a.QueueKey(KeyUp, Escape, 0, false))
	check(t, a.Step(0))
	dispatchEdits(t, a, 1)
	open, err := a.Open(owner)
	check(t, err)
	if !open || len(closes) != 1 {
		t.Fatal("typed close did not reopen the dialog")
	}
	escape := closes[0]
	if escape.Cause == nil || *escape.Cause != DialogCloseEscape || escape.Result != SurfaceCancelled ||
		escape.Source != ActivationSourceKeyboardV1 || escape.EventIndex == nil || *escape.EventIndex != 0 {
		t.Fatalf("missing Escape evidence: %+v", escape)
	}
	check(t, a.Step(0))
	check(t, owner.Open(false).Err())
	check(t, a.Step(0))
	dispatchEdits(t, a, 1)
	if len(closes) != 2 {
		t.Fatalf("expected a second typed close, received %d", len(closes))
	}
	request := closes[1]
	if request.Cause == nil || *request.Cause != DialogCloseRequest || request.Result != SurfaceClosed ||
		request.Source != ActivationSourceUnknownV1 || request.EventIndex != nil || request.Frame <= escape.Frame {
		t.Fatalf("unexpected programmatic request evidence: %+v", request)
	}
}

func TestDialogCallbacksCoexistWithSubmitAndGroup(t *testing.T) {
	a := app(t)
	var order []string
	field := Input("query").Text("Audit").OnSubmit(func(e InputSubmitNotificationV1) {
		if e.Text == nil || *e.Text != "Audit" {
			t.Fatalf("Submit lost its captured value: %+v", e)
		}
		order = append(order, "submit")
	})
	option := Button("grid").Text("Grid").OnClick(func(Event) { order = append(order, "click") })
	entry := Item("csv", "CSV")
	menu := Menu("export").Text("Export").Children(entry).OnMenuCommand(func(event MenuCommandNotificationV1) {
		if event.CommandNode != entry {
			t.Fatalf("unexpected menu command: %+v", event)
		}
		order = append(order, "command")
	})
	group := ButtonGroup("layout").Children(option).ButtonGroupSelection(ButtonGroupSingle).
		OnButtonGroupChange(func(e ButtonGroupChange) {
			if !slices.Equal(e.SelectedButtons, []*Node{option}) {
				t.Fatalf("unexpected selection: %+v", e)
			}
			order = append(order, "selection")
		})
	owner := Dialog("report", "Publish?", "").DialogOptions(&DialogOptions{Centered: true}).
		OnCloseNotification(func(DialogCompletedCloseNotificationV1) {
			order = append(order, "close")
			check(t, a.Close())
		})
	button := Button("publish").Text("Publish").DialogAction(DialogActionConfirm).
		OnDialogAction(func(e DialogActionNotificationV1) {
			order = append(order, "action")
			check(t, e.Node.Remove())
		})
	owner.Children(DialogSlot("footer", DialogFooter).Children(button))
	check(t, a.Mount(Column("root").Children(field, group, menu, owner)))
	check(t, a.Step(0))
	press(t, a, field)
	check(t, a.QueueKey(KeyDown, Enter, 0, false))
	check(t, a.Step(0))
	press(t, a, option)
	invokeMenuCommand(t, a, menu)
	check(t, owner.Open(true).Err())
	check(t, a.Step(0))
	queueDialogClick(t, a, button)
	queueDialogClick(t, a, button)
	check(t, a.Step(0))
	press(t, a, option) // Queue a later Click that the close must prevent from dispatching.
	dispatchEdits(t, a, 6)
	if !slices.Equal(order, []string{"submit", "click", "selection", "command", "action", "close"}) ||
		!a.closed || !button.removed || button.dialogActionHandler != nil || owner.closeNotificationHandler != nil {
		t.Fatalf("unexpected shared drain or teardown: %v", order)
	}
}

func TestDialogCallbacksLegacyProvider(t *testing.T) {
	noAction := os.Getenv("CUI_EXPECT_LEGACY_DIALOG_ACTIONS") == "1"
	if !noAction && os.Getenv("CUI_EXPECT_LEGACY_DIALOG_CLOSE") != "1" {
		t.Skip("older composed Dialog provider required")
	}
	a := app(t)
	var order []string
	action := func(DialogActionNotificationV1) { order = append(order, "action") }
	close := func(DialogCompletedCloseNotificationV1) { t.Fatal("older provider invoked typed Close") }
	button := Button("publish").Text("Publish").DialogAction(DialogActionConfirm).
		OnDialogAction(action).OnClick(func(Event) { order = append(order, "click") })
	owner := Dialog("report", "Publish?", "").DialogOptions(&DialogOptions{Centered: true}).
		Children(DialogSlot("footer", DialogFooter).Children(button)).
		OnClose(func(Event) { order = append(order, "close") }).Open(true)
	root := Column("root").Children(owner)
	if noAction {
		if err := a.Mount(root); !errors.Is(err, ErrDialogActionNotificationsUnavailable) || a.root != nil || len(a.nodes) != 0 {
			t.Fatalf("action preflight left partial state: %v", err)
		}
		check(t, button.SetDialogActionHandler(nil))
	}
	check(t, owner.SetCloseNotificationHandler(close))
	if err := a.Mount(root); !errors.Is(err, ErrDialogCloseNotificationsUnavailable) || a.root != nil || len(a.nodes) != 0 {
		t.Fatalf("close preflight left partial state: %v", err)
	}
	check(t, owner.SetCloseNotificationHandler(nil))
	check(t, a.Mount(root))
	check(t, a.Step(0))
	press(t, a, button)
	if err := owner.SetCloseNotificationHandler(close); !errors.Is(err, ErrDialogCloseNotificationsUnavailable) {
		t.Fatalf("mounted close setter: %v", err)
	}
	first := "action"
	if noAction {
		first = "click"
		if err := button.SetDialogActionHandler(action); !errors.Is(err, ErrDialogActionNotificationsUnavailable) {
			t.Fatalf("mounted action setter: %v", err)
		}
	}
	dispatchEdits(t, a, 2)
	if !slices.Equal(order, []string{first, "close"}) {
		t.Fatalf("failed registration changed pending delivery: %v", order)
	}
}
