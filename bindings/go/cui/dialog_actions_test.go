package cui

import (
	"errors"
	"os"
	"slices"
	"testing"
)

func mountDialogAction(t *testing.T, a *App, dialog *Node, role DialogAction) (*Node, *Node, *[]int) {
	t.Helper()
	events := []int{}
	button := Button("continue").Text("Continue").DialogAction(role).OnClick(func(Event) {
		events = append(events, 0)
	})
	footer := DialogSlot("footer", DialogFooter).Children(button)
	dialog.DialogOptions(&DialogOptions{Centered: true}).Children(footer).OnClose(func(event Event) {
		events = append(events, int(event.CloseResult))
	}).Open(true)
	check(t, a.Mount(Column("root").Children(dialog)))
	check(t, a.Step(.016))
	return footer, button, &events
}

func queueDialogClick(t *testing.T, a *App, node *Node) {
	t.Helper()
	rect, err := a.Bounds(node)
	check(t, err)
	if rect.Width <= 0 || rect.Height <= 0 {
		t.Fatalf("Button has no bounds: %+v", rect)
	}
	x, y := rect.X+rect.Width/2, rect.Y+rect.Height/2
	check(t, a.QueuePointer(PointerDown, x, y))
	check(t, a.QueuePointer(PointerUp, x, y))
}

func nextDialogNotice(t *testing.T, a *App) DialogNotificationV1 {
	t.Helper()
	event, ok, err := a.PollDialogActionNotificationV1()
	check(t, err)
	if !ok || (event.Action == nil) == (event.Value == nil) {
		t.Fatalf("expected one notification payload: %+v", event)
	}
	return event
}

func TestDialogActionNotificationQueue(t *testing.T) {
	a := app(t)
	ok, err := a.SupportsDialogActionNotifications()
	check(t, err)
	if !ok {
		t.Fatal("current provider lacks named Footer activations")
	}
	dialog := Dialog("publish", "Publish the report?", "")
	_, button, callbacks := mountDialogAction(t, a, dialog, DialogActionConfirm)
	queueDialogClick(t, a, button)
	queueDialogClick(t, a, button)
	check(t, a.Step(.016))
	check(t, button.DialogAction(DialogActionClose).Err())
	open, err := a.Open(dialog)
	check(t, err)
	if open {
		t.Fatal("dialog remains open after confirmation")
	}

	first, second := nextDialogNotice(t, a).Action, nextDialogNotice(t, a).Action
	for _, event := range []*DialogActionNotificationV1{first, second} {
		if event == nil || event.Role != DialogActionConfirm || event.Source != ActivationSourcePointerV1 ||
			event.Node != button || event.Dialog != dialog || event.EventIndex == nil ||
			event.Handle == (Handle{}) || event.DialogHandle == (Handle{}) || event.DialogHandle == event.Handle ||
			event.Frame == 0 || event.Legacy.Type != 1 || event.Legacy.Value != 0 ||
			event.Legacy.Handle != event.Handle || event.Legacy.Frame != event.Frame {
			t.Fatalf("unexpected action: %+v", event)
		}
	}
	if first.Frame != second.Frame || *first.EventIndex >= *second.EventIndex || len(*callbacks) != 0 {
		t.Fatal("unexpected ordering or callback replay")
	}
	count, err := a.Dispatch()
	check(t, err)
	if count != 1 || !slices.Equal(*callbacks, []int{SurfaceAccepted}) {
		t.Fatalf("dispatch did not retain the distinct Close: %v (%d)", *callbacks, count)
	}
	_, ok, err = a.PollDialogActionNotificationV1()
	check(t, err)
	if ok {
		t.Fatal("the shared FIFO was not exhausted")
	}
	check(t, a.Close())
	if first.Role != DialogActionConfirm || first.DialogHandle == (Handle{}) || *first.EventIndex >= *second.EventIndex {
		t.Fatal("disposing the app changed the captured data")
	}
}

func TestDialogActionNotificationKeyboardAndProjections(t *testing.T) {
	a := app(t)
	dialog := AlertDialog("publish", "Publish the report?", "")
	footer, button, callbacks := mountDialogAction(t, a, dialog, DialogActionCancel)
	check(t, footer.Disabled(true).Err())
	check(t, a.Step(.016))
	queueDialogClick(t, a, button)
	check(t, a.Step(.016))
	_, ok, err := a.PollDialogActionNotificationV1()
	check(t, err)
	open, err := a.Open(dialog)
	check(t, err)
	if ok || !open {
		t.Fatal("disabled Footer accepted input")
	}

	check(t, footer.Disabled(false).Err())
	check(t, a.Step(.016))
	for _, key := range []Key{Tab, Enter} {
		check(t, a.QueueKey(KeyDown, key, 0, false))
		check(t, a.QueueKey(KeyUp, key, 0, false))
		check(t, a.Step(.016))
	}
	action := nextDialogNotice(t, a).Action
	if action == nil || action.Role != DialogActionCancel || action.Source != ActivationSourceKeyboardV1 ||
		action.EventIndex == nil || *action.EventIndex != 0 {
		t.Fatalf("unexpected keyboard action: %+v", action)
	}
	old, ok, err := a.PollNotificationV1()
	check(t, err)
	if !ok || old.Kind != NotificationSurfaceCloseV1 || old.Surface.Result != SurfaceCancelled ||
		old.Frame != action.Frame {
		t.Fatalf("unexpected close: %+v", old)
	}

	check(t, dialog.Open(true).Err())
	check(t, a.Step(.016))
	queueDialogClick(t, a, button)
	check(t, a.Step(.016))
	value, ok, err := a.PollValueNotificationV1()
	check(t, err)
	if !ok || value.Kind != ValueNotificationActivationV1 || value.Node != button {
		t.Fatalf("existing value projection differs: %+v", value)
	}
	close := nextDialogNotice(t, a).Value
	if close == nil || close.Kind != ValueNotificationSurfaceCloseV1 || close.Surface.Result != SurfaceCancelled {
		t.Fatalf("unexpected close: %+v", close)
	}
	check(t, button.DialogAction(DialogActionNone).Err())
	check(t, dialog.Open(true).Err())
	check(t, a.Step(.016))
	queueDialogClick(t, a, button)
	check(t, a.Step(.016))
	ordinary := nextDialogNotice(t, a).Value
	if ordinary == nil || ordinary.Kind != ValueNotificationActivationV1 || len(*callbacks) != 0 {
		t.Fatal("ordinary Button activation or manual delivery changed")
	}
}

func TestDialogActionNotificationRemovedButton(t *testing.T) {
	a := app(t)
	dialog := Dialog("publish", "Publish the report?", "")
	_, button, _ := mountDialogAction(t, a, dialog, DialogActionClose)
	queueDialogClick(t, a, button)
	check(t, a.Step(.016))
	check(t, button.Remove())
	close := nextDialogNotice(t, a).Value
	if close == nil || close.Kind != ValueNotificationSurfaceCloseV1 || close.Surface.Result != SurfaceClosed ||
		close.Node != dialog {
		t.Fatalf("expected only the owner's pending Close: %+v", close)
	}
	_, ok, err := a.PollDialogActionNotificationV1()
	check(t, err)
	if ok {
		t.Fatal("removed Button left a pending activation")
	}
}

func TestDialogActionNotificationLegacyProvider(t *testing.T) {
	if os.Getenv("CUI_EXPECT_LEGACY_DIALOG_ACTIONS") != "1" {
		t.Skip("actual older composed Dialog provider required")
	}
	a := app(t)
	composition, err := a.SupportsDialogComposition()
	check(t, err)
	actionNotices, err := a.SupportsDialogActionNotifications()
	check(t, err)
	if !composition || actionNotices {
		t.Fatal("expected composition support with the older notification projection")
	}
	dialog := Dialog("publish", "Publish the report?", "")
	_, button, callbacks := mountDialogAction(t, a, dialog, DialogActionConfirm)
	queueDialogClick(t, a, button)
	check(t, a.Step(.016))
	_, ok, err := a.PollDialogActionNotificationV1()
	if ok || !errors.Is(err, ErrDialogActionNotificationsUnavailable) || len(*callbacks) != 0 {
		t.Fatalf("old provider accepted typed polling or invoked a callback: %v", err)
	}
	n, err := a.Dispatch()
	check(t, err)
	if n != 2 || !slices.Equal(*callbacks, []int{0, SurfaceAccepted}) {
		t.Fatalf("legacy delivery: %v (%d)", *callbacks, n)
	}
}

func TestDialogActionNotificationProtocol(t *testing.T) {
	mode := os.Getenv("CUI_DIALOG_ACTION_FIXTURE")
	if mode == "" {
		t.Skip("synthetic test provider required")
	}
	a := app(t)
	if mode == "unrequested" {
		if _, ok, err := a.PollValueNotificationV1(); ok || err == nil {
			t.Fatal("unnegotiated typed tag was accepted")
		}
		return
	}
	if mode != "valid" && mode != "source-only" && mode != "index-only" {
		if _, ok, err := a.PollDialogActionNotificationV1(); ok || err == nil {
			t.Fatalf("invalid Dialog metadata was accepted: %s", mode)
		}
		return
	}
	const max = ^uint32(0)
	// A different generation for the synthetic owner must not resolve.
	a.nodes[uint64(max-2)<<32|uint64(max-4)] = &Node{}
	action := nextDialogNotice(t, a).Action
	if action == nil || action.Role != DialogActionClose || action.Frame != ^uint64(0) ||
		action.Handle != (Handle{max, max - 1}) || action.DialogHandle != (Handle{max - 2, max - 3}) ||
		action.Node != nil || action.Dialog != nil {
		t.Fatalf("unexpected copied action: %+v", action)
	}
	if mode == "index-only" {
		if action.Source != ActivationSourceUnknownV1 || action.EventIndex == nil || *action.EventIndex != max {
			t.Fatalf("index-only evidence: %+v", action)
		}
	} else if action.Source != ActivationSourceAccessibilityV1 ||
		(mode == "source-only" && action.EventIndex != nil) ||
		(mode == "valid" && (action.EventIndex == nil || *action.EventIndex != 0)) {
		t.Fatalf("source evidence or index presence: %+v", action)
	}
}
