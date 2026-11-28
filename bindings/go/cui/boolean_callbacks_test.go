package cui

import (
	"errors"
	"os"
	"slices"
	"strings"
	"testing"
)

func TestBooleanCallbacksOrderedAppliedValues(t *testing.T) {
	a := app(t)
	if !a.SupportsBooleanChangeCallbacks() {
		t.Fatal("initial V1 notifications unavailable")
	}
	var seen []*Node
	var changes []BooleanChangeNotificationV1
	record := func(event BooleanChangeNotificationV1) {
		seen = append(seen, event.Node)
		changes = append(changes, event)
	}
	digest := Checkbox("digest").Text("Weekly digest")
	sync := Switch("sync").Text("Sync preferences")
	compact := Toggle("compact").Text("Compact layout")
	for _, control := range []*Node{digest, sync, compact} {
		control.OnBooleanChange(record).OnChange(func(Event) { t.Fatal("duplicate ordinary Change") })
	}
	save := Button("save").Text("Save").OnClick(func(event Event) { seen = append(seen, event.Node) })
	grid := Button("grid").Text("Grid").OnClick(func(event Event) { seen = append(seen, event.Node) })
	group := ButtonGroup("layout").Children(grid).ButtonGroupSelection(ButtonGroupSingle).
		OnButtonGroupChange(func(event ButtonGroupChange) {
			if !slices.Equal(event.SelectedButtons, []*Node{grid}) {
				t.Fatalf("unexpected group selection %+v", event)
			}
			seen = append(seen, event.Node)
		})
	check(t, a.Mount(Column("root").Children(digest, save, sync, group, compact)))
	check(t, a.Step(.016))
	bounds, err := a.Bounds(digest)
	check(t, err)
	x, y := bounds.X+bounds.Width/2, bounds.Y+bounds.Height/2
	check(t, a.QueuePointer(PointerDown, x, y))
	check(t, a.QueuePointer(PointerUp, x, y))
	press(t, a, digest)
	press(t, a, save)
	press(t, a, sync)
	check(t, a.QueueKey(KeyDown, Space, 0, false))
	check(t, a.QueueKey(KeyUp, Space, 0, false))
	check(t, a.Step(.016))
	press(t, a, grid)
	press(t, a, compact)
	check(t, compact.Checked(false).Err())
	if len(seen) != 0 {
		t.Fatal("handler ran before Dispatch")
	}
	count, err := a.Dispatch()
	check(t, err)
	if count != 7 || !slices.Equal(seen, []*Node{digest, save, sync, sync, grid, group, compact}) {
		t.Fatalf("count %d, owners %v", count, seen)
	}
	count, err = a.Dispatch()
	check(t, err)
	if count != 0 {
		t.Fatal("programmatic assignment repeated or replayed a change")
	}
	check(t, a.Close())
	want := []bool{true, true, false, true}
	for i, event := range changes {
		if !event.HasFrame || event.Frame == 0 || event.Handle != event.Legacy.Handle ||
			event.Value != want[i] || event.Value != (event.Legacy.CheckedRaw == 1) ||
			(i != 0 && event.Frame <= changes[i-1].Frame) {
			t.Fatalf("invalid applied snapshot %+v", event)
		}
		if event.Node.booleanChangeHandler != nil {
			t.Fatal("close retained a boolean handler")
		}
	}
}

func TestBooleanCallbacksFallbackManualPollAndRemove(t *testing.T) {
	a, err := New(Options{Width: 640, Height: 620})
	check(t, err)
	defer func() { check(t, a.Close()) }()
	status := Label("Digest disabled")
	var seen []string
	digest := Checkbox("digest").Text("Weekly digest").OnChange(func(event Event) {
		if event.Checked {
			t.Fatal("ordinary fallback received the earlier snapshot")
		}
		seen = append(seen, "ordinary")
	})
	calendar := Calendar("launch").Date(Date{2024, 2, 27}).OnDateChange(func(event DateChangeNotificationV1) {
		if event.Date != (Date{2024, 2, 29}) {
			t.Fatalf("unexpected date %+v", event)
		}
		seen = append(seen, "date")
	})
	check(t, a.Mount(Column("root").Children(digest, calendar, status)))
	check(t, digest.SetBooleanChangeHandler(func(event BooleanChangeNotificationV1) {
		if !event.Value {
			t.Fatal("incorrect bool")
		}
		seen = append(seen, "typed")
		check(t, status.SetText("Digest enabled"))
		check(t, digest.SetBooleanChangeHandler(nil))
	}))
	check(t, a.Step(.016))
	press(t, a, digest)
	pickCalendarDay(t, a, calendar, 29)
	press(t, a, digest)
	count, err := a.Dispatch()
	check(t, err)
	if count != 3 || !slices.Equal(seen, []string{"typed", "date", "ordinary"}) {
		t.Fatalf("count %d, order %v", count, seen)
	}
	check(t, digest.SetBooleanChangeHandler(func(BooleanChangeNotificationV1) {
		t.Fatal("consumed, disabled or removed record dispatched")
	}))
	press(t, a, digest)
	notice, ok, err := a.PollNotificationV1()
	check(t, err)
	if !ok || notice.Boolean == nil || !notice.Boolean.Value {
		t.Fatalf("manual poll %+v", notice)
	}
	digest.Disabled(true)
	check(t, a.Step(.016))
	press(t, a, digest)
	count, err = a.Dispatch()
	check(t, err)
	if count != 0 {
		t.Fatal("manual poll replayed or disabled produced an event")
	}
	digest.Disabled(false)
	check(t, a.Step(.016))
	press(t, a, digest)
	check(t, digest.Remove())
	count, err = a.Dispatch()
	check(t, err)
	if count != 0 || digest.booleanChangeHandler != nil {
		t.Fatal("removed origin retained its callback or its record")
	}
}

func TestBooleanCallbacksCloseWhileDispatching(t *testing.T) {
	a := app(t)
	var seen []bool
	digest := Checkbox("digest").Text("Weekly digest").OnBooleanChange(func(event BooleanChangeNotificationV1) {
		seen = append(seen, event.Value)
		check(t, a.Close())
	})
	if Radio("radio").SetBooleanChangeHandler(func(BooleanChangeNotificationV1) {}) == nil {
		t.Fatal("standalone Radio accepted the boolean handler")
	}
	check(t, a.Mount(Column("root").Children(digest)))
	check(t, a.Step(.016))
	press(t, a, digest)
	press(t, a, digest)
	count, err := a.Dispatch()
	check(t, err)
	if count != 1 || !slices.Equal(seen, []bool{true}) || digest.booleanChangeHandler != nil {
		t.Fatal("close did not stop dispatch and release the handler")
	}
}

func TestBooleanCallbacksSettingsResetWithoutFrame(t *testing.T) {
	a, err := New(Options{Width: 640, Height: 480})
	check(t, err)
	defer func() { check(t, a.Close()) }()
	var seen []BooleanChangeNotificationV1
	updates := Switch("updates").Text("Automatic updates").OnBooleanChange(func(event BooleanChangeNotificationV1) {
		seen = append(seen, event)
	})
	general := Item("general", "General").Children(Item("prefs", "Preferences").Children(updates))
	settings := Settings("settings").VisualSize(520, 360).Children(general)
	check(t, a.Mount(Column("root").Children(settings)))
	check(t, a.Step(.016))
	check(t, updates.Checked(true).Err())
	count, err := a.Dispatch()
	check(t, err)
	if count != 0 {
		t.Fatal("programmatic setter enqueued an event")
	}
	check(t, a.ResetSettingsPage(settings, general))
	count, err = a.Dispatch()
	check(t, err)
	if count != 1 || len(seen) != 1 || seen[0].Node != updates || seen[0].Value ||
		seen[0].HasFrame || seen[0].Frame != 0 {
		t.Fatalf("count %d, reset records %+v", count, seen)
	}
}

func TestBooleanCallbacksProvider(t *testing.T) {
	mode := os.Getenv("CUI_BOOLEAN_PROVIDER")
	if mode == "" {
		t.Skip("requires a provider fixture")
	}
	a := app(t)
	var typed []bool
	var ordinary []bool
	remember := func(event BooleanChangeNotificationV1) { typed = append(typed, event.Value) }
	digest := Checkbox("digest").Text("Weekly digest").OnChange(func(event Event) {
		ordinary = append(ordinary, event.Checked)
	}).OnBooleanChange(remember)
	root := Column("root").Children(digest)
	switch mode {
	case "unavailable":
		if a.SupportsBooleanChangeCallbacks() ||
			!errors.Is(a.Mount(root), ErrBooleanChangeCallbacksUnavailable) || digest.app != nil {
			t.Fatal("preflight accepted unsupported callback")
		}
		check(t, digest.SetBooleanChangeHandler(nil))
		check(t, a.Mount(root))
		if !errors.Is(digest.SetBooleanChangeHandler(remember), ErrBooleanChangeCallbacksUnavailable) {
			t.Fatal("mounted control accepted unsupported callback")
		}
	case "base-only", "capacity":
		if !a.SupportsBooleanChangeCallbacks() {
			t.Fatal("provider offers initial V1")
		}
		check(t, a.Mount(root))
	default:
		t.Fatalf("unexpected fixture mode %q", mode)
	}
	check(t, a.Step(.016))
	press(t, a, digest)
	count, err := a.Dispatch()
	if mode == "capacity" {
		if err == nil || !strings.Contains(strings.ToLower(err.Error()), "capacity") || count != 0 {
			t.Fatalf("bounded poll count %d, error %v", count, err)
		}
		notice, ok, err := a.PollNotificationV1()
		check(t, err)
		if !ok || len(notice.Legacy.Text) != 8192 {
			t.Fatal("manual poll could not retry capacity")
		}
		return
	}
	check(t, err)
	if count != 1 || (mode == "unavailable" && !slices.Equal(ordinary, []bool{true})) ||
		(mode == "base-only" && !slices.Equal(typed, []bool{true})) {
		t.Fatalf("mode %s, count %d, typed %v, ordinary %v", mode, count, typed, ordinary)
	}
}
