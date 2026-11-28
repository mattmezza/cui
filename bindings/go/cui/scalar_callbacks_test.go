package cui

import (
	"errors"
	"os"
	"slices"
	"strings"
	"testing"
)

func queueScalarIncrease(t *testing.T, a *App) {
	t.Helper()
	check(t, a.QueueKey(KeyDown, Up, 0, false))
	check(t, a.QueueKey(KeyUp, Up, 0, false))
}

func TestScalarCallbacksOrderedAppliedValues(t *testing.T) {
	a, err := New(Options{Width: 640, Height: 480})
	check(t, err)
	t.Cleanup(func() {
		if !a.closed {
			check(t, a.Close())
		}
	})
	if !a.SupportsScalarChangeCallbacks() {
		t.Fatal("missing scalar callback capability")
	}
	var owners []*Node
	var changes []ScalarChangeNotificationV1
	remember := func(event ScalarChangeNotificationV1) {
		owners = append(owners, event.Node)
		changes = append(changes, event)
	}
	slider := Slider("discount").Range(0, 1, .125)
	number := NumberInput("quantity").Range(0, 100000000, .25).Value(16777216.25)
	rating := Rating("confidence").Total(5).Value(1)
	page := Pagination("page").Total(5).Value(1)
	for _, n := range []*Node{slider, number, rating, page} {
		n.OnScalarChange(remember).OnChange(func(Event) { t.Fatal("duplicate ordinary Change") })
	}
	receipt := Checkbox("receipt").OnBooleanChange(func(event BooleanChangeNotificationV1) {
		if !event.Value {
			t.Fatal("incorrect applied checkbox value")
		}
		owners = append(owners, event.Node)
	})
	grid := Button("grid").Text("Grid").OnClick(func(event Event) { owners = append(owners, event.Node) })
	group := ButtonGroup("layout").Children(grid).ButtonGroupSelection(ButtonGroupSingle).
		OnButtonGroupChange(func(event ButtonGroupChange) {
			if !slices.Equal(event.SelectedButtons, []*Node{grid}) {
				t.Fatalf("unexpected selection %+v", event)
			}
			owners = append(owners, event.Node)
		})
	check(t, a.Mount(Column("root").Children(slider, receipt, number, rating, group, page)))
	check(t, a.Step(0))
	press(t, a, slider)
	discount, err := a.Value(slider)
	check(t, err)
	if discount <= 0 {
		t.Fatal("slider click did not apply a value")
	}
	press(t, a, receipt)
	press(t, a, number)
	queueScalarIncrease(t, a)
	queueScalarIncrease(t, a)
	check(t, a.Step(.016))
	check(t, number.Value(1).Err())
	star, err := a.NumericPartBounds(rating, 12)
	check(t, err)
	clickRect(t, a, star)
	press(t, a, grid)
	clickPaginationPart(t, a, page, 3)

	if len(owners) != 0 {
		t.Fatal("callback ran before Dispatch")
	}
	count, err := a.Dispatch()
	check(t, err)
	if count != 7 || !slices.Equal(owners, []*Node{slider, receipt, number, rating, grid, group, page}) {
		t.Fatalf("count %d, owner order %v", count, owners)
	}
	count, err = a.Dispatch()
	check(t, err)
	if count != 0 {
		t.Fatal("silent value assignment or dispatch replayed a Change")
	}
	check(t, a.Close())
	for i, value := range []float64{discount, 16777216.75, 3, 2} {
		event := changes[i]
		if event.Value != value || event.Legacy.Value != value || event.Handle != event.Legacy.Handle ||
			!event.HasFrame || event.Frame == 0 || event.Frame != event.Legacy.Frame ||
			(i > 0 && event.Frame <= changes[i-1].Frame) || event.Node.scalarChangeHandler != nil {
			t.Fatalf("invalid applied snapshot after close: %+v", event)
		}
	}
	if a.scalarChangeHandlers != 0 {
		t.Fatal("close retained active handlers")
	}
}

func TestScalarCallbacksFallbackManualPollAndRemove(t *testing.T) {
	a := app(t)
	var typed, ordinary []float64
	remember := func(event ScalarChangeNotificationV1) { typed = append(typed, event.Value) }
	number := NumberInput("quantity").OnChange(func(event Event) { ordinary = append(ordinary, event.Value) })
	watch := Button("watch").OnClick(func(Event) { check(t, number.SetScalarChangeHandler(remember)) })
	for _, n := range []*Node{nil, Progress("progress"), SliderModel("model", SliderConfig{}, SliderValue{})} {
		if n.SetScalarChangeHandler(remember) == nil {
			t.Fatal("accepted a producer outside the scalar allowlist")
		}
	}
	check(t, a.Mount(Column("root").Children(number, watch)))
	check(t, number.SetScalarChangeHandler(func(event ScalarChangeNotificationV1) {
		remember(event)
		check(t, number.SetScalarChangeHandler(nil))
	}))
	check(t, a.Step(0))
	press(t, a, number)
	for range 2 {
		queueScalarIncrease(t, a)
		check(t, a.Step(.016))
	}
	count, err := a.Dispatch()
	check(t, err)
	if count != 2 || !slices.Equal(typed, []float64{1}) || !slices.Equal(ordinary, []float64{2}) {
		t.Fatalf("count %d, typed %v, ordinary %v", count, typed, ordinary)
	}
	press(t, a, watch)
	press(t, a, number)
	queueScalarIncrease(t, a)
	check(t, a.Step(.016))
	count, err = a.Dispatch()
	check(t, err)
	if count != 2 || len(typed) != 1 || !slices.Equal(ordinary, []float64{2, 3}) {
		t.Fatal("first registration changed the current dispatch category")
	}
	queueScalarIncrease(t, a)
	check(t, a.Step(.016))
	manual, ok, err := a.PollValueNotificationV1()
	check(t, err)
	if !ok || manual.Scalar == nil || manual.Scalar.Value != 4 {
		t.Fatalf("manual scalar %+v", manual)
	}
	count, err = a.Dispatch()
	check(t, err)
	if count != 0 {
		t.Fatal("manual poll replayed a callback")
	}
	queueScalarIncrease(t, a)
	check(t, a.Step(.016))
	count, err = a.Dispatch()
	check(t, err)
	if count != 1 || !slices.Equal(typed, []float64{1, 5}) {
		t.Fatal("next drain did not deliver the new callback")
	}
	check(t, number.Disabled(true).Err())
	check(t, a.Step(0))
	queueScalarIncrease(t, a)
	check(t, a.Step(.016))
	count, err = a.Dispatch()
	check(t, err)
	if count != 0 {
		t.Fatal("disabled field applied a change")
	}
	check(t, number.Disabled(false).Err())
	check(t, a.Step(0))
	press(t, a, number)
	queueScalarIncrease(t, a)
	check(t, a.Step(.016))
	check(t, number.Remove())
	count, err = a.Dispatch()
	check(t, err)
	if count != 0 || a.scalarChangeHandlers != 0 || number.scalarChangeHandler != nil {
		t.Fatal("removal retained its callback or queued record")
	}
	if number.SetScalarChangeHandler(remember) == nil {
		t.Fatal("accepted a callback on a removed field")
	}
}

func TestScalarCallbacksSettingsResetAndClose(t *testing.T) {
	a := app(t)
	var changes []ScalarChangeNotificationV1
	number := NumberInput("quantity").Range(0, 100, .25).Value(2.25)
	number.OnScalarChange(func(event ScalarChangeNotificationV1) {
		changes = append(changes, event)
		check(t, a.Close())
	})
	general := Item("general", "General").Children(Item("prefs", "Preferences").Children(number))
	settings := Settings("settings").VisualSize(400, 200).Children(general)
	check(t, a.Mount(Column("root").Children(settings)))
	check(t, a.Step(0))
	for _, value := range []float64{3.5, 4.75} {
		check(t, number.Value(value).Err())
		check(t, a.ResetSettingsPage(settings, general))
	}
	count, err := a.Dispatch()
	check(t, err)
	if count != 1 || len(changes) != 1 || a.scalarChangeHandlers != 0 || number.scalarChangeHandler != nil {
		t.Fatalf("close during dispatch left handlers or delivered duplicates: %d, %+v", count, changes)
	}
	if event := changes[0]; event.Node != number || event.Value != 2.25 || event.Frame != 0 || event.HasFrame {
		t.Fatalf("expected a copied reset without a frame: %+v", event)
	}
}

func TestScalarCallbacksProvider(t *testing.T) {
	mode := os.Getenv("CUI_VALUE_FIXTURE")
	if mode == "" {
		t.Skip("requires a provider fixture")
	}
	a := app(t)
	var ordinary []float64
	remember := func(ScalarChangeNotificationV1) { t.Fatal("unexpected typed callback") }
	page := Pagination("page").Total(5).Value(1).OnScalarChange(remember).
		OnChange(func(event Event) { ordinary = append(ordinary, event.Value) })
	root := Column("root").Children(page)
	switch mode {
	case "base-only":
		if a.SupportsScalarChangeCallbacks() ||
			!errors.Is(a.Mount(root), ErrScalarChangeCallbacksUnavailable) || page.app != nil {
			t.Fatal("mount accepted an unavailable scalar callback")
		}
		check(t, page.SetScalarChangeHandler(nil))
		check(t, a.Mount(root))
		if !errors.Is(page.SetScalarChangeHandler(remember), ErrScalarChangeCallbacksUnavailable) {
			t.Fatal("mounted field accepted an unavailable scalar callback")
		}
		check(t, a.Step(0))
		clickPaginationPart(t, a, page, 3)
		count, err := a.Dispatch()
		check(t, err)
		if count != 1 || !slices.Equal(ordinary, []float64{2}) {
			t.Fatal("unavailable capability broke ordinary Change")
		}
	case "scalar-callback-capacity":
		check(t, a.Mount(root))
		check(t, a.Step(0))
		count, err := a.Dispatch()
		if count != 0 || err == nil || !strings.Contains(strings.ToLower(err.Error()), "capacity") {
			t.Fatalf("expected bounded dispatch, got count %d and error %v", count, err)
		}
		check(t, page.SetScalarChangeHandler(nil))
		count, err = a.Dispatch()
		check(t, err)
		if count != 0 {
			t.Fatal("clearing the last handler did not drop scalar dispatch")
		}
		notice, ok, err := a.PollValueNotificationV1()
		check(t, err)
		if !ok || notice.Scalar == nil || notice.Scalar.Value != 16777216.5 || len(notice.Legacy.Text) != 8192 {
			t.Fatalf("manual retry failed: %+v", notice)
		}
	default:
		t.Fatalf("unexpected fixture mode %q", mode)
	}
}
