package cui

import (
	"errors"
	"os"
	"slices"
	"strings"
	"testing"
)

func queueButtonGroupClick(t *testing.T, a *App, n *Node) {
	t.Helper()
	r, err := a.Bounds(n)
	check(t, err)
	check(t, a.QueuePointer(PointerDown, r.X+r.Width/2, r.Y+r.Height/2))
	check(t, a.QueuePointer(PointerUp, r.X+r.Width/2, r.Y+r.Height/2))
}

func TestButtonGroupDispatch(t *testing.T) {
	a := app(t)
	for _, probe := range []func() (bool, error){a.SupportsButtonGroups, a.SupportsButtonGroupSelection} {
		supported, err := probe()
		check(t, err)
		if !supported {
			t.Fatal("missing ButtonGroup capability")
		}
	}
	first, second := Button("first").Text("First"), Button("second").Text("Second")
	other := Button("other").Text("Other")
	var order []*Node
	var changes []ButtonGroupChange
	legacyChanges := 0
	for _, n := range []*Node{first, second, other} {
		n.OnClick(func(event Event) { order = append(order, event.Node) })
	}
	group := ButtonGroup("range").Children(first, second).
		ButtonGroupSelection(ButtonGroupMultiple).OnChange(func(Event) { legacyChanges++ }).
		OnButtonGroupChange(func(event ButtonGroupChange) {
			order = append(order, event.Node)
			changes = append(changes, event)
		})
	check(t, a.Mount(Column("root").GapPx(12).Children(group, other)))
	check(t, a.Step(0))
	for _, n := range []*Node{second, first, second} {
		queueButtonGroupClick(t, a, n)
	}
	check(t, a.Step(0))
	live, err := group.CurrentButtonGroupSelection()
	check(t, err)
	if len(order) != 0 || live.Mode != ButtonGroupMultiple || !slices.Equal(live.SelectedButtons, []*Node{first}) {
		t.Fatalf("unexpected state before dispatch: %+v", live)
	}
	check(t, group.SetButtonGroupSelection(ButtonGroupAction))
	queueButtonGroupClick(t, a, other)
	check(t, a.Step(0))
	count, err := a.Dispatch()
	check(t, err)
	if count != 7 || legacyChanges != 0 ||
		!slices.Equal(order, []*Node{second, group, first, group, second, group, other}) {
		t.Fatalf("unexpected callback order or count: %v, %d, %d", order, count, legacyChanges)
	}
	for i, selected := range [][]*Node{{second}, {first, second}, {first}} {
		event := changes[i]
		if event.Mode != ButtonGroupMultiple || !slices.Equal(event.SelectedButtons, selected) ||
			event.ActivatedButton != order[2*i] || event.Source != ButtonGroupSourcePointer ||
			!event.HasSource || !event.HasEventIndex || event.Frame != changes[0].Frame ||
			(i > 0 && event.EventIndex <= changes[i-1].EventIndex) {
			t.Fatalf("unexpected committed Change %d: %+v", i, event)
		}
	}
	if !slices.Equal(changes[1].SelectedHandles, []Handle{changes[1].ActivatedHandle, changes[0].ActivatedHandle}) {
		t.Fatal("historical selected handles lost or out of order")
	}
	count, err = a.Dispatch()
	check(t, err)
	if count != 0 {
		t.Fatal("dispatch replayed actions")
	}
	group.OnButtonGroupChange(nil)
	check(t, group.SetButtonGroupSelection(ButtonGroupSingle))
	queueButtonGroupClick(t, a, first)
	check(t, a.Step(0))
	_, err = a.Dispatch()
	check(t, err)
	if legacyChanges != 1 {
		t.Fatal("legacy callback did not receive Change after clearing typed callback")
	}
}

func TestButtonGroupLegacyValueDispatch(t *testing.T) {
	a := app(t)
	first := Button("first").Text("First")
	group := ButtonGroup("range").Children(first).ButtonGroupSelection(ButtonGroupSingle)
	var toggle Event
	checkbox := Checkbox("toggle").Text("Show totals").OnChange(func(event Event) { toggle = event })
	check(t, a.Mount(Column("root").GapPx(12).Children(group, checkbox)))
	check(t, a.Step(0))
	queueButtonGroupClick(t, a, first)
	queueButtonGroupClick(t, a, checkbox)
	check(t, a.Step(0))
	child, ok, err := a.PollButtonGroupEvent()
	check(t, err)
	if !ok || child.Node != first || child.Type != 1 || child.Change != nil {
		t.Fatal("typed poll lost the ordinary Button Click")
	}
	change, ok, err := a.PollEvent()
	check(t, err)
	if !ok || change.Node != group || change.Type != 2 || change.Selected != first || change.Value != 1 {
		t.Fatal("legacy poll lost the Single selection projection")
	}
	count, err := a.Dispatch()
	check(t, err)
	if count != 1 || toggle.Node != checkbox || toggle.Type != 2 || !toggle.Checked {
		t.Fatal("typed dispatch changed an ordinary Checkbox notification")
	}
}

func TestButtonGroupManualPollingAndRemoval(t *testing.T) {
	a := app(t)
	first, second := Button("first").Text("First"), Button("second").Text("Second")
	received := 0
	group := ButtonGroup("range").Children(first, second).
		OnButtonGroupChange(func(ButtonGroupChange) { received++ })
	check(t, a.Mount(Column("root").Children(group)))
	check(t, a.Step(0))
	check(t, group.SetButtonGroupSelection(ButtonGroupSingle))
	for _, key := range []Key{Tab, Space} {
		check(t, a.QueueKey(KeyDown, key, 0, false))
		check(t, a.QueueKey(KeyUp, key, 0, false))
	}
	check(t, a.Step(0))
	click, ok, err := a.PollEvent()
	check(t, err)
	if !ok || click.Node != first || click.Type != 1 {
		t.Fatalf("legacy Click projection: %+v", click)
	}
	event, ok, err := a.PollButtonGroupEvent()
	check(t, err)
	if !ok || event.Change == nil || event.Node != group || event.Type != 2 ||
		event.Change.Source != ButtonGroupSourceKeyboard || !event.Change.HasSource ||
		!event.Change.HasEventIndex || event.Change.ActivatedButton != first ||
		!slices.Equal(event.Change.SelectedButtons, []*Node{first}) ||
		event.SelectedHandle != event.Change.ActivatedHandle {
		t.Fatalf("manual group notification: %+v", event)
	}
	queued, err := a.Dispatch()
	check(t, err)
	if queued != 0 || received != 0 {
		t.Fatal("polling dispatched or replayed a callback")
	}

	queueButtonGroupClick(t, a, first)
	check(t, a.Step(0))
	unchanged, ok, err := a.PollButtonGroupEvent()
	check(t, err)
	if !ok || unchanged.Node != first || unchanged.Type != 1 || unchanged.Change != nil {
		t.Fatal("reselecting Single should only emit a Click")
	}
	_, ok, err = a.PollButtonGroupEvent()
	check(t, err)
	if ok {
		t.Fatal("unchanged Single selection emitted a Change")
	}
	queueButtonGroupClick(t, a, second)
	check(t, a.Step(0))
	check(t, second.Remove())
	event, ok, err = a.PollButtonGroupEvent()
	check(t, err)
	if !ok || event.Change == nil || event.Change.ActivatedButton != nil ||
		!slices.Equal(event.Change.SelectedButtons, []*Node{nil}) ||
		!slices.Equal(event.Change.SelectedHandles, []Handle{event.Change.ActivatedHandle}) {
		t.Fatalf("historical removed child missing: %+v", event)
	}
	live, err := group.CurrentButtonGroupSelection()
	check(t, err)
	if len(live.SelectedButtons) != 0 {
		t.Fatal("removal did not clear live selection")
	}
}

func TestButtonGroupValidation(t *testing.T) {
	a := app(t)
	invalid := ButtonGroup("bad").Children(Label("wrong kind"))
	if err := a.Mount(Column("root").Children(invalid)); err == nil || invalid.app != nil {
		t.Fatal("invalid child admitted")
	}
	first, second := Button("first").Text("First"), Button("second").Text("Second").ButtonFocus(ButtonFocusVariant)
	group := ButtonGroup("range").Children(first, second).ButtonGroupLayout(ButtonGroupHorizontal, ButtonFocusOuterRing)
	detached := []*Node{second, first}
	check(t, group.SetButtonGroupSelection(ButtonGroupMultiple, detached...))
	detached[0] = first
	root := Column("root").Children(group)
	if err := a.Mount(root); err == nil || root.app != nil {
		t.Fatal("group accepted a child focus override")
	}
	second.ButtonFocus(ButtonFocusLegacy)
	check(t, a.Mount(root))
	live, err := group.CurrentButtonGroupSelection()
	check(t, err)
	if !slices.Equal(live.SelectedButtons, []*Node{first, second}) {
		t.Fatalf("detached selection was not copied in child order: %+v", live)
	}
	for _, err := range []error{
		group.SetButtonGroupSelection(ButtonGroupSingle, first, second),
		group.SetButtonGroupSelection(ButtonGroupAction, first),
		group.SetButtonGroupSelection(ButtonGroupMultiple, first, first),
		group.SetButtonGroupSelection(ButtonGroupSingle, Button("foreign")),
		group.SetButtonGroupLayout(ButtonGroupOrientation(2), ButtonFocusLegacy),
	} {
		if err == nil {
			t.Fatal("invalid group update accepted")
		}
	}
	check(t, a.Step(0))
	left, err := a.Bounds(first)
	check(t, err)
	right, err := a.Bounds(second)
	check(t, err)
	if right.X <= left.X || right.Y != left.Y {
		t.Fatalf("unexpected horizontal join: %+v %+v", left, right)
	}
	check(t, group.SetButtonGroupLayout(ButtonGroupVertical, ButtonFocusVariant))
	check(t, a.Step(0))
	top, err := a.Bounds(first)
	check(t, err)
	bottom, err := a.Bounds(second)
	check(t, err)
	if bottom.X != top.X || bottom.Y <= top.Y {
		t.Fatalf("unexpected vertical join: %+v %+v", top, bottom)
	}
	live, err = group.CurrentButtonGroupSelection()
	check(t, err)
	if live.Mode != ButtonGroupMultiple || !slices.Equal(live.SelectedButtons, []*Node{first, second}) {
		t.Fatal("rejected updates changed the live selection")
	}
	_, ok, err := a.PollButtonGroupEvent()
	check(t, err)
	if ok {
		t.Fatal("programmatic configuration emitted a Change")
	}
}

func TestButtonGroupCapacityAndCallbackClose(t *testing.T) {
	a, err := New(Options{MaxEvents: 2})
	check(t, err)
	t.Cleanup(func() {
		if !a.closed {
			check(t, a.Close())
		}
	})
	first, second := Button("first").Text("First"), Button("second").Text("Second").Disabled(true)
	other := Button("other").Text("Other")
	group := ButtonGroup("range").Children(first, second).ButtonGroupSelection(ButtonGroupSingle).Disabled(true)
	var committed ButtonGroupChange
	group.OnButtonGroupChange(func(change ButtonGroupChange) {
		committed = change
		check(t, group.SetButtonGroupSelection(ButtonGroupSingle, second))
		check(t, a.Close())
	})
	check(t, a.Mount(Column("root").GapPx(12).Children(group, other)))
	check(t, a.Step(0))
	queueButtonGroupClick(t, a, first)
	check(t, a.Step(0))
	count, err := a.Dispatch()
	check(t, err)
	if count != 0 {
		t.Fatal("disabled group admitted an activation")
	}
	check(t, group.Disabled(false).Err())
	check(t, a.Step(0))
	queueButtonGroupClick(t, a, second)
	check(t, a.Step(0))
	count, err = a.Dispatch()
	check(t, err)
	if count != 0 {
		t.Fatal("disabled child admitted an activation")
	}
	queueButtonGroupClick(t, a, other)
	check(t, a.Step(0))
	queueButtonGroupClick(t, a, first)
	if err := a.Step(0); err == nil || !strings.Contains(strings.ToLower(err.Error()), "capacity") {
		t.Fatalf("expected atomic capacity rejection, got %v", err)
	}
	live, err := group.CurrentButtonGroupSelection()
	check(t, err)
	count, err = a.Dispatch()
	check(t, err)
	if len(live.SelectedButtons) != 0 || count != 1 {
		t.Fatal("rejected pair changed selection or disturbed the pending Click")
	}
	queueButtonGroupClick(t, a, first)
	check(t, a.Step(0))
	count, err = a.Dispatch()
	check(t, err)
	if count != 2 || !a.closed || group.buttonGroup.change != nil ||
		!slices.Equal(committed.SelectedButtons, []*Node{first}) {
		t.Fatal("callback mutation or shutdown disturbed the captured selection")
	}
}

func TestButtonGroupLegacyProvider(t *testing.T) {
	if os.Getenv("CUI_TEST_BUTTON_GROUP_LEGACY") != "1" {
		t.Skip("requires an older bridge provider")
	}
	a := app(t)
	supported, err := a.SupportsButtonGroups()
	check(t, err)
	if supported {
		t.Fatal("test provider unexpectedly supports groups")
	}
	supported, err = a.SupportsButtonGroupSelection()
	check(t, err)
	if supported {
		t.Fatal("test provider unexpectedly supports group selection")
	}
	if _, _, err := a.PollButtonGroupEvent(); !errors.Is(err, ErrButtonGroupSelectionUnavailable) {
		t.Fatalf("legacy poll capability: %v", err)
	}
	if err := a.Mount(Column("root").Children(ButtonGroup("unsupported"))); !errors.Is(err, ErrButtonGroupUnavailable) {
		t.Fatalf("unsupported group preflight: %v", err)
	}
	clicked := false
	n := Button("ordinary").Text("Ordinary Button").OnClick(func(Event) { clicked = true })
	check(t, a.Mount(Column("root").Children(n)))
	check(t, a.Step(0))
	queueButtonGroupClick(t, a, n)
	check(t, a.Step(0))
	_, err = a.Dispatch()
	check(t, err)
	if !clicked {
		t.Fatal("old provider lost ordinary Button dispatch")
	}
}
