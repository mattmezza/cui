package cui

import (
	"errors"
	"os"
	"slices"
	"strings"
	"testing"
)

func TestSelectionCallbacksOwners(t *testing.T) {
	for _, tc := range []struct {
		name  string
		owner *Node
	}{
		{"RadioGroup", RadioGroup("choices")},
		{"Tabs", Tabs("choices")},
		{"Select", Select("choices", "", "Choose")},
		{"List", List("choices")},
		{"Stepper", Stepper("choices")},
	} {
		t.Run(tc.name, func(t *testing.T) {
			a := app(t)
			if !a.SupportsSelectionChangeCallbacks() {
				t.Fatal("missing selection callback capability")
			}
			first, second := Item("first", "First"), Item("second", "Second")
			var typed []SelectionChangeNotificationV1
			var legacy []Event
			owner := tc.owner.Children(first, second).Selected(first).
				OnSelectionChange(func(event SelectionChangeNotificationV1) { typed = append(typed, event) }).
				OnChange(func(event Event) { legacy = append(legacy, event) })
			choose := func() {
				switch tc.name {
				case "Select":
					press(t, a, owner)
					press(t, a, second)
				case "Stepper":
					bounds, err := a.NumericPartBounds(owner, 2)
					check(t, err)
					clickRect(t, a, bounds)
				default:
					press(t, a, second)
				}
			}
			check(t, a.Mount(Column("root").Children(owner)))
			check(t, a.Step(0))
			dispatchEdits(t, a, 0)
			choose()
			selected, err := a.Selected(owner)
			check(t, err)
			if selected != second {
				t.Fatal("input did not select Second")
			}
			check(t, owner.Selected(first).Err())
			if len(typed) != 0 {
				t.Fatal("Step ran handler before Dispatch")
			}
			dispatchEdits(t, a, 1)
			dispatchEdits(t, a, 0)
			if len(typed) != 1 || len(legacy) != 0 {
				t.Fatalf("callback deliveries: %d typed and %d ordinary", len(typed), len(legacy))
			}
			event := typed[0]
			if event.Node != owner || event.SelectedNode != second ||
				event.Handle != event.Legacy.Handle || event.NodeKind != uint32(owner.kind) ||
				event.Frame == 0 || event.Frame != event.Legacy.Frame || !event.HasFrame ||
				event.SelectedHandle != event.Legacy.SelectedHandle ||
				float64(event.SelectedHandle.Slot) != event.Legacy.Value {
				t.Fatalf("invalid applied selection: %+v", event)
			}
			check(t, owner.Disabled(true).Err())
			check(t, a.Step(0))
			if tc.name == "Select" {
				press(t, a, owner)
			} else {
				choose()
			}
			dispatchEdits(t, a, 0)
			check(t, owner.Disabled(false).Err())
			check(t, owner.SetSelectionChangeHandler(nil))
			check(t, a.Step(0))
			choose()
			dispatchEdits(t, a, 1)
			if len(typed) != 1 || len(legacy) != 1 || legacy[0].SelectedHandle != event.SelectedHandle {
				t.Fatalf("ordinary Change did not resume: %+v", legacy)
			}
		})
	}
}

func TestSelectionCallbacksHistoricalItemAndTeardown(t *testing.T) {
	a := app(t)
	first, second := Item("first", "First"), Item("second", "Second")
	var seen []SelectionChangeNotificationV1
	owner := RadioGroup("choices").Children(first, second).Selected(first).
		OnSelectionChange(func(event SelectionChangeNotificationV1) { seen = append(seen, event) })
	check(t, a.Mount(Column("root").Children(owner)))
	check(t, a.Step(0))
	press(t, a, second)
	polled, ok, err := a.PollValueNotificationV1()
	check(t, err)
	if !ok || polled.Selection == nil || polled.Selection.Node != second {
		t.Fatal("manual poll did not consume the selection")
	}
	dispatchEdits(t, a, 0)
	press(t, a, first)
	dispatchEdits(t, a, 1)
	check(t, a.QueueKey(KeyDown, Down, 0, false))
	check(t, a.Step(0))
	check(t, second.Remove())
	dispatchEdits(t, a, 1)
	if len(seen) != 2 || seen[1].SelectedNode != nil || seen[1].SelectedHandle != polled.Selection.Handle {
		t.Fatalf("lost historical selection: %+v", seen)
	}
	press(t, a, first)
	check(t, owner.Remove())
	dispatchEdits(t, a, 0)
	if a.selectionChangeHandlers != 0 || owner.selectionChangeHandler != nil ||
		owner.SetSelectionChangeHandler(nil) == nil {
		t.Fatal("removed owner still accepts or retains a callback")
	}
	check(t, a.Close())
	if seen[1].SelectedHandle != polled.Selection.Handle {
		t.Fatal("shutdown invalidated historical handle")
	}
}

func TestSelectionCallbacksSharedFIFO(t *testing.T) {
	a := app(t)
	first, second := Item("first", "First"), Item("second", "Second")
	var order []string
	var frames []uint64
	list := List("regions").Children(first, second).Selected(first).
		OnSelectionChange(func(event SelectionChangeNotificationV1) {
			if event.SelectedNode == first {
				order = append(order, "first")
			} else if event.SelectedNode == second {
				order = append(order, "second")
			}
			frames = append(frames, event.Frame)
		}).OnChange(func(Event) { t.Fatal("duplicate ordinary Change") })
	title := Input("title").OnSubmit(func(event InputSubmitNotificationV1) {
		if event.Text == nil || *event.Text != "Draft" {
			t.Fatalf("invalid Submit text: %+v", event)
		}
		order = append(order, "submit")
	}).OnTextChange(func(event TextChangeNotificationV1) {
		order = append(order, event.Text)
	})
	flag := Checkbox("flag").Text("Flag").OnBooleanChange(func(BooleanChangeNotificationV1) {
		order = append(order, "boolean")
	})
	button := Button("mode").Text("Mode").OnClick(func(Event) { order = append(order, "click") })
	group := ButtonGroup("modes").Children(button).ButtonGroupSelection(ButtonGroupSingle).
		OnButtonGroupChange(func(ButtonGroupChange) { order = append(order, "group") })
	check(t, a.Mount(Column("root").Children(list, title, flag, group)))
	check(t, a.Step(0))
	press(t, a, first)
	press(t, a, title)
	check(t, a.QueueText("Draft"))
	check(t, a.QueueKey(KeyDown, Enter, 0, false))
	check(t, a.Step(0))
	press(t, a, second)
	press(t, a, second)
	press(t, a, flag)
	press(t, a, button)
	if len(order) != 0 {
		t.Fatal("side effect ran before Dispatch")
	}
	dispatchEdits(t, a, 8)
	dispatchEdits(t, a, 0)
	if !slices.Equal(order, []string{"first", "submit", "Draft", "second", "second", "boolean", "click", "group"}) ||
		len(frames) != 3 || frames[0] >= frames[1] || frames[1] >= frames[2] {
		t.Fatalf("unexpected event order: %v, frames: %v", order, frames)
	}
}

func TestSelectionCallbacksHandlerMutation(t *testing.T) {
	a := app(t)
	first, second := Item("first", "First"), Item("second", "Second")
	list := List("choices").Children(first, second).Selected(first)
	var order []string
	check(t, list.SetSelectionChangeHandler(func(SelectionChangeNotificationV1) {
		order = append(order, "typed")
		check(t, list.Selected(first).Err())
		check(t, list.SetSelectionChangeHandler(nil))
	}))
	list.OnChange(func(Event) { order = append(order, "legacy") })
	enable := Button("enable").Text("Enable").OnClick(func(Event) {
		check(t, list.SetSelectionChangeHandler(func(SelectionChangeNotificationV1) {
			order = append(order, "close")
			check(t, a.Close())
		}))
	})
	check(t, a.Mount(Column("root").Children(list, enable)))
	check(t, a.Step(0))
	press(t, a, second)
	press(t, a, second)
	dispatchEdits(t, a, 2)
	selected, err := a.Selected(list)
	check(t, err)
	if selected != first {
		t.Fatal("callback could not update selection")
	}
	press(t, a, enable)
	press(t, a, second)
	dispatchEdits(t, a, 2)
	press(t, a, first)
	press(t, a, first)
	dispatchEdits(t, a, 1)
	if !a.closed || list.selectionChangeHandler != nil || a.selectionChangeHandlers != 0 ||
		!slices.Equal(order, []string{"typed", "legacy", "legacy", "close"}) {
		t.Fatalf("invalid handler delivery or shutdown: %v", order)
	}
}

func TestSelectionCallbacksSelectNetZeroAndUnsupportedOwners(t *testing.T) {
	for _, other := range []*Node{ComboBox("combo", ""), Radio("radio"), Tree("tree"), Carousel("carousel"), DropdownButton("drop", "", "")} {
		if other.SetSelectionChangeHandler(nil) == nil {
			t.Fatalf("unsupported owner accepted: %d", other.kind)
		}
	}
	a := app(t)
	first, second := Item("first", "First"), Item("second", "Second")
	owner := Select("choices", "", "Select").Children(first, second).Selected(first).
		OnSelectionChange(func(SelectionChangeNotificationV1) { t.Fatal("net-zero frame emitted a selection callback") })
	check(t, a.Mount(Column("root").Children(owner)))
	check(t, a.Step(0))
	press(t, a, owner)
	for _, item := range []*Node{second, first} {
		rect, err := a.Bounds(item)
		check(t, err)
		queueTextClick(t, a, rect.X+rect.Width/2, rect.Y+rect.Height/2)
	}
	check(t, a.Step(.016))
	selected, err := a.Selected(owner)
	check(t, err)
	if selected != first {
		t.Fatal("selection did not return to First")
	}
	dispatchEdits(t, a, 0)
}

func TestSelectionCallbacksProvider(t *testing.T) {
	mode := os.Getenv("CUI_VALUE_FIXTURE")
	if mode == "" {
		t.Skip("requires a provider fixture")
	}
	a := app(t)
	first, second := Item("first", "First"), Item("second", "Second")
	var ordinary []Event
	handler := func(SelectionChangeNotificationV1) { t.Fatal("unexpected typed callback") }
	owner := RadioGroup("choices").Children(first, second).Selected(first).
		OnSelectionChange(handler).OnChange(func(event Event) { ordinary = append(ordinary, event) })
	root := Column("root").Children(owner)
	if mode == "base-only" {
		if a.SupportsSelectionChangeCallbacks() || !errors.Is(a.Mount(root), ErrSelectionChangeCallbacksUnavailable) ||
			owner.app != nil || a.selectionChangeHandlers != 0 {
			t.Fatal("mount applied an unavailable selection callback")
		}
		check(t, owner.SetSelectionChangeHandler(nil))
		check(t, a.Mount(root))
		if !errors.Is(owner.SetSelectionChangeHandler(handler), ErrSelectionChangeCallbacksUnavailable) {
			t.Fatal("mounted owner accepted an unavailable selection callback")
		}
		check(t, a.Step(0))
		press(t, a, second)
		dispatchEdits(t, a, 1)
		if len(ordinary) != 1 || ordinary[0].Node != owner || ordinary[0].SelectedHandle.Slot == 0 {
			t.Fatalf("ordinary Change did not survive unavailable capability: %+v", ordinary)
		}
		return
	}

	check(t, a.Mount(root))
	check(t, a.Step(0))
	count, err := a.Dispatch()
	if count != 0 || err == nil {
		t.Fatalf("expected provider error without delivery: count %d, error %v", count, err)
	}
	switch mode {
	case "selection-callback-capacity":
		if !strings.Contains(strings.ToLower(err.Error()), "capacity") {
			t.Fatal(err)
		}
		polled, ok, err := a.PollValueNotificationV1()
		check(t, err)
		if !ok || polled.Selection == nil || polled.Selection.Node != second || len(polled.Legacy.Text) != 8192 {
			t.Fatalf("manual retry failed: %+v", polled)
		}
	case "selection-callback-bad-owner", "selection-callback-bad-slot":
		if !strings.Contains(err.Error(), "invalid V1 selection notification") {
			t.Fatal(err)
		}
	default:
		t.Fatalf("unexpected fixture mode %q", mode)
	}
	dispatchEdits(t, a, 0)
}
