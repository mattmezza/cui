package cui

import (
	"errors"
	"os"
	"slices"
	"strings"
	"testing"
)

func nextDialogInteraction(t *testing.T, a *App) DialogInteractionNotificationV1 {
	t.Helper()
	event, ok, err := a.PollDialogNotificationV1()
	check(t, err)
	alternatives := 0
	for _, present := range []bool{event.Action != nil, event.Close != nil, event.Value != nil} {
		if present {
			alternatives++
		}
	}
	if !ok || alternatives != 1 {
		t.Fatalf("expected one notification payload: %+v", event)
	}
	return event
}

func TestDialogCloseNotificationQueue(t *testing.T) {
	a := app(t)
	supported, err := a.SupportsDialogCloseNotifications()
	check(t, err)
	if !supported {
		t.Fatal("current provider lacks typed close causes")
	}

	var callbacks []int
	owner := AlertDialog("report", "Publish the report?", "").
		DialogOptions(&DialogOptions{Centered: true, OutsideDismiss: true}).
		OnClose(func(event Event) { callbacks = append(callbacks, int(event.CloseResult)) })
	check(t, a.Mount(Column("root").Children(owner)))
	open := func() {
		check(t, owner.Open(true).Err())
		check(t, a.Step(.016))
	}
	escape := func() {
		check(t, a.QueueKey(KeyDown, Escape, 0, false))
		check(t, a.QueueKey(KeyUp, Escape, 0, false))
	}
	tests := []struct {
		cause  DialogCloseCause
		result uint32
		source ActivationSourceV1
		input  func()
	}{
		{DialogCloseEscape, SurfaceCancelled, ActivationSourceKeyboardV1, escape},
		{DialogCloseOutsidePress, SurfaceCancelled, ActivationSourcePointerV1, func() {
			check(t, a.QueuePointer(PointerDown, 2, 2))
			check(t, a.QueuePointer(PointerUp, 2, 2))
		}},
		{DialogCloseRequest, SurfaceClosed, ActivationSourceUnknownV1, func() {
			check(t, owner.Open(false).Err())
			escape()
		}},
	}
	var saved *DialogCloseNotificationV1
	var previousFrame uint64
	for _, data := range tests {
		open()
		data.input()
		check(t, a.Step(.016))
		close := nextDialogInteraction(t, a).Close
		if close == nil || close.Node != owner || close.Frame <= previousFrame ||
			close.Handle == (Handle{}) || close.Cause != data.cause ||
			close.Result != data.result || close.Source != data.source ||
			close.Legacy.Value != float64(close.Result) || close.Legacy.Frame != close.Frame ||
			close.Legacy.Handle != close.Handle {
			t.Fatalf("unexpected close: %+v", close)
		}
		if data.cause == DialogCloseRequest && close.EventIndex != nil ||
			data.cause != DialogCloseRequest && (close.EventIndex == nil || *close.EventIndex != 0) {
			t.Fatalf("unexpected event index for cause %v: %v", data.cause, close.EventIndex)
		}
		opened, err := a.Open(owner)
		check(t, err)
		if opened {
			t.Fatal("owner remains open after the completed close")
		}
		previousFrame = close.Frame
		if saved == nil {
			saved = close
		}
	}
	n, err := a.Dispatch()
	check(t, err)
	if n != 0 || len(callbacks) != 0 {
		t.Fatal("typed polling replayed callbacks")
	}

	open()
	check(t, owner.Open(false).Err())
	check(t, a.Step(.016))
	ordinary := nextDialogNotice(t, a).Value
	if ordinary == nil || ordinary.Kind != ValueNotificationSurfaceCloseV1 || ordinary.Surface.Result != SurfaceClosed {
		t.Fatalf("prior poll changed its projection: %+v", ordinary)
	}
	open()
	check(t, owner.Open(false).Err())
	check(t, a.Step(.016))
	n, err = a.Dispatch()
	check(t, err)
	if n != 1 || !slices.Equal(callbacks, []int{SurfaceClosed}) {
		t.Fatalf("ordinary callback delivery changed: %v (%d)", callbacks, n)
	}
	_, present, err := a.PollDialogNotificationV1()
	check(t, err)
	if present {
		t.Fatal("poll did not exhaust the shared FIFO")
	}
	check(t, a.Close())
	if saved.Cause != DialogCloseEscape || saved.Frame == 0 || *saved.EventIndex != 0 {
		t.Fatal("app teardown changed the copied record")
	}
}

func TestDialogCloseNotificationNamedAction(t *testing.T) {
	a := app(t)
	owner := Dialog("report", "Publish the report?", "")
	_, button, callbacks := mountDialogAction(t, a, owner, DialogActionConfirm)
	queueDialogClick(t, a, button)
	check(t, a.Step(.016))
	first, second := nextDialogInteraction(t, a), nextDialogInteraction(t, a)
	if first.Action == nil || first.Action.Role != DialogActionConfirm || first.Action.Dialog != owner ||
		first.Action.Node != button || second.Value == nil || second.Value.Kind != ValueNotificationSurfaceCloseV1 ||
		second.Value.Node != owner || second.Value.Surface.Result != SurfaceAccepted ||
		second.Value.Frame != first.Action.Frame || len(*callbacks) != 0 {
		t.Fatalf("unexpected combined delivery: %+v %+v", first, second)
	}
}

func TestDialogCloseNotificationLegacyProvider(t *testing.T) {
	if os.Getenv("CUI_EXPECT_LEGACY_DIALOG_CLOSE") != "1" {
		t.Skip("actual provider with named actions and no close causes required")
	}
	a := app(t)
	actions, err := a.SupportsDialogActionNotifications()
	check(t, err)
	close, err := a.SupportsDialogCloseNotifications()
	check(t, err)
	if !actions || close {
		t.Fatal("expected named actions only")
	}
	owner := Dialog("report", "Publish the report?", "")
	_, button, callbacks := mountDialogAction(t, a, owner, DialogActionConfirm)
	queueDialogClick(t, a, button)
	check(t, a.Step(.016))
	if _, present, err := a.PollDialogNotificationV1(); present || !errors.Is(err, ErrDialogCloseNotificationsUnavailable) {
		t.Fatalf("legacy provider accepted close polling: %v", err)
	}
	action := nextDialogNotice(t, a).Action
	if action == nil || action.Node != button {
		t.Fatalf("new poll consumed a pending named action: %+v", action)
	}
	n, err := a.Dispatch()
	check(t, err)
	if n != 1 || !slices.Equal(*callbacks, []int{SurfaceAccepted}) {
		t.Fatalf("legacy delivery: %v (%d)", *callbacks, n)
	}
}

func TestDialogCloseNotificationProtocol(t *testing.T) {
	mode := os.Getenv("CUI_DIALOG_CLOSE_FIXTURE")
	if mode == "" {
		t.Skip("synthetic test provider required")
	}
	a := app(t)
	close, err := a.SupportsDialogCloseNotifications()
	check(t, err)
	actions, err := a.SupportsDialogActionNotifications()
	check(t, err)
	if !close || actions != (mode != "close-only") {
		t.Fatal("unexpected provider categories")
	}
	if mode == "unrequested" {
		_, ok, err := a.PollDialogActionNotificationV1()
		if ok || err == nil || !strings.Contains(err.Error(), "unnegotiated") {
			t.Fatalf("unexpected result for unnegotiated close tag: got %t, %v", ok, err)
		}
		return
	}
	switch mode {
	case "valid", "close-only", "index-only", "source-only", "request":
	default:
		_, ok, err := a.PollDialogNotificationV1()
		if ok || err == nil || !strings.Contains(err.Error(), "invalid Dialog close V1") {
			t.Fatalf("unexpected result for %s: got %t, %v", mode, ok, err)
		}
		return
	}
	const max = ^uint32(0)
	a.nodes[uint64(max)<<32|uint64(max-2)] = &Node{}
	event := nextDialogInteraction(t, a).Close
	if event == nil || event.Handle != (Handle{max, max - 1}) || event.Node != nil ||
		event.Frame != ^uint64(0) || event.Result != SurfaceClosed {
		t.Fatalf("unexpected wire conversion: %+v", event)
	}
	source, cause := ActivationSourceAccessibilityV1, DialogCloseIcon
	index := uint32(0)
	wantIndex := &index
	switch mode {
	case "index-only":
		source, index = ActivationSourceUnknownV1, max
	case "source-only":
		wantIndex = nil
	case "request":
		source, cause, wantIndex = ActivationSourceUnknownV1, DialogCloseRequest, nil
	}
	if event.Cause != cause || event.Source != source || (event.EventIndex == nil) != (wantIndex == nil) ||
		wantIndex != nil && *event.EventIndex != *wantIndex {
		t.Fatalf("unexpected cause or input evidence: %+v", event)
	}
}
