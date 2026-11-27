package cui

import (
	"errors"
	"os"
	"testing"
)

func TestNotificationCompositionPreflight(t *testing.T) {
	for _, slot := range []*Node{
		NotificationSlot("", NotificationSlotBody),
		NotificationSlot("invalid", 0),
		NotificationSlot("invalid", 3),
		NotificationSlot("broken\x00key", NotificationSlotBody),
	} {
		if slot.Err() == nil {
			t.Fatal("accepted an invalid slot")
		}
	}
	a := app(t)
	supported, err := a.SupportsNotificationSlots()
	check(t, err)
	if !supported {
		t.Skip("provider lacks Notification slots")
	}
	actionSlot := NotificationSlot("actions", NotificationSlotActions).Children(Button("review"))
	if Notification("card", "", "").Children(actionSlot).Action(Button("legacy")).Err() == nil {
		t.Fatal("accepted conflicting actions on the builder")
	}
	for _, tree := range []*Node{
		Column("root").Children(NotificationSlot("misplaced", NotificationSlotBody)),
		Column("root").Children(Notification("card", "", "").Children(
			NotificationSlot("body-1", NotificationSlotBody),
			NotificationSlot("body-2", NotificationSlotBody))),
		Column("root").Children(Notification("card", "", "").Action(Button("legacy")).Children(actionSlot)),
		Column("root").Children(Notification("card", "", "").Children(
			NotificationSlot("body", NotificationSlotBody).
				Children(Row("nested").Children(Dialog("portal", "Modal", ""))))),
	} {
		if err := a.Mount(tree); err == nil {
			t.Fatal("mounted an invalid Notification tree")
		}
		if tree.app != nil || a.root != nil || len(a.nodes) != 0 {
			t.Fatal("invalid preflight mounted nodes")
		}
	}
	check(t, a.Mount(Column("root").Children(Label("App is reusable"))))
}

func queueNotificationClick(t *testing.T, a *App, node *Node) {
	t.Helper()
	bounds, err := a.Bounds(node)
	check(t, err)
	if bounds.Width <= 0 || bounds.Height <= 0 {
		t.Fatalf("missing bounds: %+v", bounds)
	}
	check(t, a.QueuePointer(PointerDown, bounds.X+bounds.Width/2, bounds.Y+bounds.Height/2))
	check(t, a.QueuePointer(PointerUp, bounds.X+bounds.Width/2, bounds.Y+bounds.Height/2))
	check(t, a.Step(.016))
}

func TestNotificationCompositionChildren(t *testing.T) {
	a, err := New(Options{Width: 300, Height: 450})
	check(t, err)
	defer a.Close()
	supported, err := a.SupportsNotificationSlots()
	check(t, err)
	if !supported {
		t.Skip("provider lacks Notification slots")
	}

	var events []Event
	record := func(e Event) { events = append(events, e) }
	pin := Checkbox("pin").Text("Pin").OnChange(record)
	review := Button("review").Text("Review").OnClick(record)
	archive := Button("archive").Text("Archive").OnClick(record)
	body := NotificationSlot("body", NotificationSlotBody).Children(Label("Private"), pin)
	actions := NotificationSlot("actions", NotificationSlotActions).GapPx(6).Children(review, archive)
	card := Notification("draft", "Weekly report ready", "Your team's draft is ready.").
		Children(actions, body).OnClick(record).OnClose(record).Open(true)
	check(t, a.Mount(Column("reports").Children(card)))
	check(t, a.Step(.4))
	check(t, a.Step(.016))

	pinBounds, err := a.Bounds(pin)
	check(t, err)
	reviewBounds, err := a.Bounds(review)
	check(t, err)
	archiveBounds, err := a.Bounds(archive)
	check(t, err)
	if pinBounds.Y+pinBounds.Height > reviewBounds.Y ||
		reviewBounds.Y+reviewBounds.Height+5 > archiveBounds.Y {
		t.Fatalf("unexpected slot geometry: %+v %+v %+v", pinBounds, reviewBounds, archiveBounds)
	}
	dispatch := func(node *Node, count int) {
		t.Helper()
		n, err := a.Dispatch()
		check(t, err)
		if n != count || (count > 0 && (len(events) == 0 || events[len(events)-1].Node != node)) {
			t.Fatalf("expected %d deliveries ending with %v, got %d", count, node, n)
		}
	}
	queueNotificationClick(t, a, pin)
	if len(events) != 0 {
		t.Fatal("Step dispatched before the caller drained the queue")
	}
	dispatch(pin, 1)
	if !events[0].Checked {
		t.Fatal("missing checked value")
	}
	queueNotificationClick(t, a, review)
	dispatch(review, 1)
	open, err := a.Open(card)
	check(t, err)
	if !open {
		t.Fatal("Review dismissed the card")
	}

	check(t, actions.Disabled(true).Err())
	check(t, a.Step(.016))
	queueNotificationClick(t, a, archive)
	// The slot no longer claims the pointer. The card can still receive a body click.
	dispatch(card, 1)
	check(t, a.Step(.4))
	dispatch(card, 1)
	if events[len(events)-2].Type != 1 || events[len(events)-1].Type != 3 {
		t.Fatal("missing ordinary card Click and Close")
	}
	check(t, actions.Disabled(false).Err())
	check(t, card.Open(true).Err())
	check(t, a.Step(.4))
	check(t, a.Step(.016))
	queueNotificationClick(t, a, archive)
	check(t, actions.Remove())
	dispatch(nil, 0)
	if _, err := a.Bounds(archive); err == nil {
		t.Fatal("removed slot retained a child handle")
	}
	check(t, card.Remove())
	if _, err := a.Bounds(pin); err == nil {
		t.Fatal("removed card retained the Body")
	}
}

func TestNotificationCompositionCoexistence(t *testing.T) {
	a := app(t)
	supported, err := a.SupportsNotificationSlots()
	check(t, err)
	if !supported {
		t.Skip("provider lacks Notification slots")
	}
	button := Button("review").Text("Review")
	status := Label("Private")
	card := Notification("draft", "Draft ready", "").Open(true).
		Children(NotificationSlot("body", NotificationSlotBody).Children(status)).Action(button)
	check(t, a.Mount(Column("root").Children(card)))
	check(t, a.Step(.4))
	check(t, a.Step(.016))
	bounds, err := a.Bounds(status)
	check(t, err)
	if bounds.Height <= 0 {
		t.Fatal("missing Body beside the single action")
	}
	queueNotificationClick(t, a, button)
	event, present, err := a.PollEvent()
	check(t, err)
	if !present || event.Node != button || event.Type != 1 {
		t.Fatal("missing single action Click")
	}
}

func TestNotificationCompositionProvider(t *testing.T) {
	a := app(t)
	supported, err := a.SupportsNotificationSlots()
	check(t, err)
	if expected, set := os.LookupEnv("CUI_EXPECT_NOTIFICATION_SLOTS"); set && supported != (expected == "1") {
		t.Fatalf("slot capability = %t, expected %s", supported, expected)
	}
	if supported {
		return
	}
	body := NotificationSlot("body", NotificationSlotBody)
	root := Column("root").Children(Notification("card", "Draft ready", "").Children(body))
	if err := a.Mount(root); !errors.Is(err, ErrNotificationSlotsUnavailable) {
		t.Fatalf("missing optional factory: %v", err)
	}
	if body.app != nil || a.root != nil || len(a.nodes) != 0 {
		t.Fatal("unsupported provider mounted nodes")
	}
	legacy, err := a.SupportsNotificationAction()
	check(t, err)
	if !legacy {
		if os.Getenv("CUI_EXPECT_NOTIFICATION_SLOTS") == "0" {
			t.Fatal("compatibility fixture lacks the original action factory")
		}
		return
	}
	button := Button("review").Text("Review")
	card := Notification("legacy", "Draft", "").Action(button).Open(true)
	check(t, a.Mount(Column("root").Children(card)))
	check(t, a.Step(.4))
	check(t, a.Step(.016))
	queueNotificationClick(t, a, button)
	event, present, err := a.PollEvent()
	check(t, err)
	if !present || event.Node != button || event.Type != 1 {
		t.Fatal("missing legacy action")
	}
}

func TestNotificationCompositionCardStyle(t *testing.T) {
	a := app(t)
	supported, err := a.SupportsNotificationCardStyle()
	check(t, err)
	if expected, set := os.LookupEnv("CUI_EXPECT_NOTIFICATION_CARD_STYLE"); set && supported != (expected == "1") {
		t.Fatalf("card style capability = %t, expected %s", supported, expected)
	}

	fill, border, width := uint32(0), uint32(0x8a9cb4ff), uint32(2)
	radii := CornerRadii{TopLeft: 9.5, BottomLeft: 7, BottomRight: 3}
	style := NotificationCardStyle{FillRGBA: &fill, BorderRGBA: &border, BorderWidth: &width, Corners: &radii}
	card := Notification("card", "Report ready", "").NotificationCardStyle(style)
	check(t, card.Err())
	width = 4097
	radii.TopLeft = -1
	record := card.notificationCardStyle
	if record.fields != 15 || record.fillRGBA != 0 || record.borderRGBA != border ||
		record.borderWidth != 2 || record.corners.TopLeft != 9.5 {
		t.Fatalf("incorrect retained card record: %+v", record)
	}
	if err := card.SetNotificationCardStyle(&style); err == nil || card.notificationCardStyle != record {
		t.Fatal("invalid width changed the authored style")
	}
	width = 2
	if err := card.SetNotificationCardStyle(&style); err == nil || card.notificationCardStyle != record {
		t.Fatal("invalid corner changed the authored style")
	}
	if Column("wrong").SetNotificationCardStyle(&style) == nil {
		t.Fatal("style accepted on wrong component kind")
	}

	root := Column("root").Children(card)
	if !supported {
		if err := a.Mount(root); !errors.Is(err, ErrNotificationCardStyleUnavailable) {
			t.Fatalf("unsupported mount: %v", err)
		}
		if root.app != nil || card.app != nil || len(a.nodes) != 0 {
			t.Fatal("unsupported provider allocated part of the tree")
		}
		check(t, card.SetNotificationCardStyle(nil))
		check(t, a.Mount(root))
		width = 0
		if err := card.SetNotificationCardStyle(&NotificationCardStyle{BorderWidth: &width}); !errors.Is(err, ErrNotificationCardStyleUnavailable) {
			t.Fatalf("unsupported live style: %v", err)
		}
	} else {
		check(t, a.Mount(root))
		width = 0
		check(t, card.SetNotificationCardStyle(&NotificationCardStyle{BorderWidth: &width}))
		if card.notificationCardStyle.fields != 4 {
			t.Fatal("replacement did not clear earlier fields")
		}
		check(t, card.SetNotificationCardStyle(&NotificationCardStyle{}))
		if card.notificationCardStyle != nil {
			t.Fatal("reset retained an override")
		}
	}
	check(t, card.Open(true).Err())
	check(t, a.Step(.4))
	open, err := a.Open(card)
	check(t, err)
	_, present, err := a.PollEvent()
	check(t, err)
	if !open || present {
		t.Fatal("style altered card visibility or queued an event")
	}
}
