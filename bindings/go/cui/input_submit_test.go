package cui

import (
	"errors"
	"os"
	"slices"
	"testing"
)

func legacyInputSubmitProvider() bool {
	return os.Getenv("CUI_EXPECT_LEGACY_INPUT_SUBMIT") == "1"
}

func TestInputSubmitProvider(t *testing.T) {
	a := app(t)
	supported, err := a.SupportsInputSubmit()
	check(t, err)
	if supported == legacyInputSubmitProvider() {
		t.Fatalf("unexpected Submit support: %v", supported)
	}
	if supported {
		categories, err := a.InteractionNotificationCategoriesV1()
		check(t, err)
		if !slices.Contains(categories, InteractionInputSubmitV1) {
			t.Fatal("missing Submit category")
		}
		return
	}
	var changes []string
	field := Input("query").CaptureSubmit(true).OnChange(func(e Event) {
		changes = append(changes, e.Text)
	})
	root := Column("root").Children(field)
	if err := a.Mount(root); !errors.Is(err, ErrInputSubmitUnavailable) {
		t.Fatalf("legacy mount: %v", err)
	}
	check(t, field.SetCaptureSubmit(false))
	check(t, a.Mount(root))
	check(t, a.Step(0))
	press(t, a, field)
	if err := field.SetCaptureSubmit(true); !errors.Is(err, ErrInputSubmitUnavailable) {
		t.Fatalf("legacy setter: %v", err)
	}
	check(t, a.QueueKey(KeyDown, Enter, 0, false))
	check(t, a.QueueText("Legacy"))
	check(t, a.Step(0))
	dispatchEdits(t, a, 1)
	if !slices.Equal(changes, []string{"Legacy"}) {
		t.Fatalf("legacy Change: %v", changes)
	}
}

func TestInputSubmitOrderingAndDispatch(t *testing.T) {
	if legacyInputSubmitProvider() {
		t.Skip("current provider required")
	}
	for name, makeField := range map[string]func(string) *Node{"input": Input, "group": InputGroup} {
		t.Run(name, func(t *testing.T) {
			a := app(t)
			var order []string
			var changes []Event
			var submits []InputSubmitNotificationV1
			field := makeField("query").Text("A").OnChange(func(e Event) {
				order = append(order, "change")
				changes = append(changes, e)
			})
			button := Button("grid").Text("Grid").OnClick(func(e Event) {
				order = append(order, "click")
				if e.Node == nil || e.Type != 1 {
					t.Fatal("invalid legacy Click")
				}
			})
			group := ButtonGroup("layouts").Children(button).ButtonGroupSelection(ButtonGroupMultiple).
				OnButtonGroupChange(func(e ButtonGroupChange) {
					order = append(order, "selection")
					if !slices.Equal(e.SelectedButtons, []*Node{button}) {
						t.Fatal("group selection lost its typed callback")
					}
				})
			check(t, a.Mount(Column("root").Children(field, group)))
			check(t, a.Step(0))
			press(t, a, field)
			check(t, a.QueueKey(KeyDown, Enter, 0, false))
			check(t, a.Step(0))
			dispatchEdits(t, a, 0)

			check(t, field.OnSubmit(func(e InputSubmitNotificationV1) {
				order = append(order, "submit")
				submits = append(submits, e)
			}).Err())
			check(t, a.QueueKey(KeyDown, End, 0, false))
			check(t, a.QueueKey(KeyDown, Enter, ModShift, false))
			check(t, a.QueueKey(KeyDown, Enter, ModCtrl, true))
			check(t, a.QueueText("é"))
			check(t, a.QueueKey(KeyDown, Enter, ModCtrl, false))
			check(t, a.QueueText("!"))
			check(t, a.Step(0))
			check(t, field.SetCaptureSubmit(false))
			check(t, field.Text("Later").Err())
			press(t, a, button)
			if len(order) != 0 {
				t.Fatal("Step invoked a retained callback")
			}
			dispatchEdits(t, a, 5)
			if !slices.Equal(order, []string{"submit", "submit", "change", "click", "selection"}) {
				t.Fatalf("callback order: %v", order)
			}
			if len(changes) != 1 || changes[0].Text != "Aé!" || changes[0].Node != field {
				t.Fatalf("legacy Change: %+v", changes)
			}
			for i, want := range []struct {
				text             string
				index, modifiers uint32
			}{{"A", 1, ModShift}, {"Aé", 4, ModCtrl}} {
				e := submits[i]
				if e.Node != field || e.Frame != changes[0].Frame || e.Source != ActivationSourceKeyboardV1 ||
					e.Text == nil || *e.Text != want.text || e.EventIndex == nil || *e.EventIndex != want.index ||
					e.Modifiers == nil || *e.Modifiers != want.modifiers {
					t.Fatalf("submit %d: %+v", i, e)
				}
			}
			dispatchEdits(t, a, 0)
		})
	}
}

func TestInputSubmitManualRemovalAndClose(t *testing.T) {
	if legacyInputSubmitProvider() {
		t.Skip("current provider required")
	}
	a := app(t)
	if err := Textarea("notes").SetCaptureSubmit(true); err == nil {
		t.Fatal("Textarea accepted Submit capture")
	}
	if err := Input("wrong").OnSubmit(nil).Err(); err == nil {
		t.Fatal("Input accepted a nil Submit handler")
	}
	field := Input("query").CaptureSubmit(true)
	prefs := Settings("prefs").Children(Item("tab", "Preferences").Children(
		Item("group", "General").Children(field),
	))
	if err := a.Mount(Column("root").Children(prefs)); !errors.Is(err, errSettingsInputSubmit) {
		t.Fatalf("Settings mount: %v", err)
	}
	var calls int
	onSubmit := func(InputSubmitNotificationV1) { calls++ }
	fresh := Input("query").OnSubmit(onSubmit)
	removed := Input("removed").OnSubmit(onSubmit)
	check(t, a.Mount(Column("root").Children(fresh, removed)))
	check(t, a.Step(0))
	press(t, a, fresh)
	check(t, a.QueueKey(KeyDown, Enter, 0, false))
	check(t, a.Step(0))
	n, present, err := a.PollInteractionNotificationV1()
	check(t, err)
	if !present || n.InputSubmit == nil || n.InputSubmit.Text == nil || *n.InputSubmit.Text != "" {
		t.Fatalf("missing available empty text: %+v", n.InputSubmit)
	}
	dispatchEdits(t, a, 0)
	press(t, a, removed)
	check(t, a.QueueKey(KeyDown, Enter, 0, false))
	check(t, a.Step(0))
	check(t, removed.Remove())
	dispatchEdits(t, a, 0)
	if removed.onSubmit != nil || calls != 0 {
		t.Fatal("manual drain or removed field invoked or retained a handler")
	}
	press(t, a, fresh)
	check(t, fresh.OnSubmit(func(InputSubmitNotificationV1) {
		calls++
		check(t, a.Close())
	}).Err())
	for i := 0; i < 2; i++ {
		check(t, a.QueueKey(KeyDown, Enter, 0, false))
	}
	check(t, a.Step(0))
	dispatchEdits(t, a, 1)
	if !a.closed || calls != 1 || fresh.onSubmit != nil || *n.InputSubmit.Text != "" {
		t.Fatal("shutdown did not preserve the owning snapshot and release pending delivery")
	}
}
