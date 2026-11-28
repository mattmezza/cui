package cui

import (
	"errors"
	"os"
	"slices"
	"strings"
	"testing"
)

func queueTextClick(t *testing.T, a *App, x, y float32) {
	t.Helper()
	check(t, a.QueuePointer(PointerDown, x, y))
	check(t, a.QueuePointer(PointerUp, x, y))
}

func focusTextField(t *testing.T, a *App, field *Node) {
	t.Helper()
	rect, err := a.Bounds(field)
	check(t, err)
	queueTextClick(t, a, rect.X+6, rect.Y+6)
	check(t, a.Step(0))
}

func editTextField(t *testing.T, a *App, parts ...string) {
	t.Helper()
	for _, text := range parts {
		check(t, a.QueueText(text))
	}
	check(t, a.Step(0))
}

func TestTextCallbacksOwnedSnapshots(t *testing.T) {
	for _, tc := range []struct {
		name  string
		field *Node
		parts []string
	}{
		{"input", Input("draft"), []string{"Café", " Ω"}},
		{"textarea", Textarea("draft"), []string{"Café", "\nΩ"}},
		{"editor", Editor("draft", "", "c"), []string{"Café", "\nΩ"}},
		{"group", InputGroup("draft"), []string{"Café", " Ω"}},
	} {
		t.Run(tc.name, func(t *testing.T) {
			a := app(t)
			if !a.SupportsTextChangeCallbacks() {
				t.Fatal("missing text callback capability")
			}
			var seen []TextChangeNotificationV1
			field := tc.field.OnTextChange(func(event TextChangeNotificationV1) {
				seen = append(seen, event)
			}).OnChange(func(Event) { t.Fatal("duplicate ordinary Change") })
			check(t, a.Mount(Column("root").Children(field)))
			check(t, a.Step(0))
			focusTextField(t, a, field)
			editTextField(t, a, tc.parts...)
			check(t, a.QueueKey(KeyDown, KeyA, ModCtrl, false))
			check(t, a.QueueKey(KeyDown, Backspace, 0, false))
			check(t, a.Step(0))
			check(t, field.SetText("Later write"))
			if len(seen) != 0 {
				t.Fatal("callback ran during Step")
			}
			dispatchEdits(t, a, 2)
			dispatchEdits(t, a, 0)
			check(t, field.Disabled(true).Err())
			check(t, a.Step(0))
			editTextField(t, a, "ignored")
			dispatchEdits(t, a, 0)
			check(t, a.Close())
			for i, want := range []string{strings.Join(tc.parts, ""), ""} {
				event := seen[i]
				if event.Text != want || event.Legacy.Text != want || event.Node != field ||
					event.Handle != event.Legacy.Handle || event.NodeKind != uint32(field.kind) ||
					!event.HasFrame || event.Frame == 0 || event.Frame != event.Legacy.Frame {
					t.Fatalf("invalid owned snapshot after close: %+v", event)
				}
			}
			if seen[0].Frame >= seen[1].Frame || field.textChangeHandler != nil || a.textChangeHandlers != 0 {
				t.Fatal("wrong frame order or active handler retained after close")
			}
		})
	}
}

func TestTextCallbacksSharedFIFO(t *testing.T) {
	a := app(t)
	var owners []*Node
	var texts []string
	var frames []uint64
	observeText := func(node *Node, text string, frame uint64) {
		owners, texts, frames = append(owners, node), append(texts, text), append(frames, frame)
	}
	observeClick := func(event Event) { owners = append(owners, event.Node) }
	addon := Item("apply", "Apply").StepStatus(1).OnClick(observeClick)
	field := InputGroup("query").Text("A").Children(addon).OnSubmit(func(event InputSubmitNotificationV1) {
		if event.Text == nil || event.Source != ActivationSourceKeyboardV1 {
			t.Fatalf("missing Submit payload: %+v", event)
		}
		observeText(event.Node, *event.Text, event.Frame)
	}).OnTextChange(func(event TextChangeNotificationV1) {
		observeText(event.Node, event.Text, event.Frame)
	}).OnChange(func(Event) { t.Fatal("duplicate text callback") })
	number := NumberInput("quantity").OnScalarChange(func(event ScalarChangeNotificationV1) {
		owners = append(owners, event.Node)
	})
	flag := Checkbox("flag").OnBooleanChange(func(event BooleanChangeNotificationV1) {
		owners = append(owners, event.Node)
	})
	grid := Button("grid").Text("Grid").OnClick(observeClick)
	group := ButtonGroup("layout").Children(grid).ButtonGroupSelection(ButtonGroupSingle).
		OnButtonGroupChange(func(event ButtonGroupChange) {
			if !slices.Equal(event.SelectedButtons, []*Node{grid}) {
				t.Fatalf("lost ButtonGroup selection: %+v", event)
			}
			owners = append(owners, event.Node)
		})
	check(t, a.Mount(Column("root").Children(field, number, flag, group)))
	check(t, a.Step(0))
	focusTextField(t, a, field)
	check(t, a.QueueKey(KeyDown, End, 0, false))
	check(t, a.QueueKey(KeyDown, Enter, 0, false))
	check(t, a.QueueText("é"))
	check(t, a.QueueKey(KeyDown, Enter, 0, false))
	check(t, a.QueueText("!"))
	bounds, err := a.Bounds(addon)
	check(t, err)
	queueTextClick(t, a, bounds.X+bounds.Width/2, bounds.Y+bounds.Height/2)
	check(t, a.Step(0))
	press(t, a, number)
	queueScalarIncrease(t, a)
	check(t, a.Step(0))
	press(t, a, flag)
	press(t, a, grid)
	dispatchEdits(t, a, 8)
	dispatchEdits(t, a, 0)
	if !slices.Equal(owners, []*Node{field, field, field, addon, number, flag, grid, group}) ||
		!slices.Equal(texts, []string{"A", "Aé", "Aé!"}) ||
		len(frames) != 3 || frames[0] == 0 || frames[0] != frames[1] || frames[0] != frames[2] {
		t.Fatalf("unexpected FIFO owners %v, text %v and frames %v", owners, texts, frames)
	}
}

func TestTextCallbacksFallbackManualPollAndRemove(t *testing.T) {
	a := app(t)
	var typed, ordinary []string
	remember := func(event TextChangeNotificationV1) { typed = append(typed, event.Text) }
	field := Input("title").OnChange(func(event Event) { ordinary = append(ordinary, event.Text) })
	summary := Label("Waiting")
	watch := Button("watch").Text("Show preview").OnClick(func(Event) {
		check(t, field.SetTextChangeHandler(remember))
	})
	subtree := Column("editor").Children(field)
	for _, node := range []*Node{nil, ComboBox("region", "Region"), NumberInput("count"), OTPInput("code")} {
		if node.SetTextChangeHandler(remember) == nil {
			t.Fatal("accepted a handler outside the plain-text allowlist")
		}
	}
	check(t, a.Mount(Column("root").Children(subtree, watch, summary)))
	check(t, field.SetTextChangeHandler(func(event TextChangeNotificationV1) {
		remember(event)
		check(t, summary.SetText(event.Text))
		check(t, field.SetTextChangeHandler(nil))
	}))
	check(t, a.Step(0))
	focusTextField(t, a, field)
	editTextField(t, a, "A")
	editTextField(t, a, "B")
	dispatchEdits(t, a, 2)
	if !slices.Equal(typed, []string{"A"}) || !slices.Equal(ordinary, []string{"AB"}) {
		t.Fatalf("wrong handler after clearing during drain: %v %v", typed, ordinary)
	}
	press(t, a, watch)
	focusTextField(t, a, field)
	check(t, a.QueueKey(KeyDown, End, 0, false))
	editTextField(t, a, "C")
	dispatchEdits(t, a, 2)
	if len(typed) != 1 || !slices.Equal(ordinary, []string{"AB", "ABC"}) {
		t.Fatal("registration changed the already active dispatch categories")
	}
	editTextField(t, a, "D")
	manual, ok, err := a.PollValueNotificationV1()
	check(t, err)
	if !ok || manual.Text == nil || manual.Text.Text != "ABCD" || manual.Node != field {
		t.Fatalf("manual text %+v", manual)
	}
	dispatchEdits(t, a, 0)
	maximum := strings.Repeat("é", 2048)
	check(t, field.SetText(""))
	editTextField(t, a, maximum)
	dispatchEdits(t, a, 1)
	if !slices.Equal(typed, []string{"A", maximum}) {
		t.Fatal("next dispatch did not deliver the maximum-size UTF-8 snapshot")
	}
	check(t, field.SetText("Review"))
	check(t, field.SetInputLayout(&InputLayout{ReadOnly: true}))
	check(t, a.Step(0))
	editTextField(t, a, "read-only")
	dispatchEdits(t, a, 0)
	value, err := a.Text(field)
	check(t, err)
	if value != "Review" {
		t.Fatal("read-only field changed its text")
	}
	check(t, field.SetInputLayout(nil))
	check(t, field.SetText(""))
	check(t, a.Step(0))
	editTextField(t, a, "pending")
	check(t, subtree.Remove())
	dispatchEdits(t, a, 0)
	if a.textChangeHandlers != 0 || field.textChangeHandler != nil || field.SetTextChangeHandler(remember) == nil {
		t.Fatal("removal retained or accepted a handler")
	}
}

func TestTextCallbacksSettingsResetAndClose(t *testing.T) {
	a := app(t)
	var seen []TextChangeNotificationV1
	field := Input("name").Text("Élodie").Detail("Name").OnTextChange(func(event TextChangeNotificationV1) {
		seen = append(seen, event)
		if !event.HasFrame && len(seen) == 3 {
			check(t, a.Close())
		}
	})
	page := Item("general", "General").Children(Item("profile", "Profile").Children(field))
	settings := Settings("settings").VisualSize(520, 360).Children(page)
	check(t, a.Mount(Column("root").Children(settings)))
	check(t, a.Step(0))
	bounds, err := a.SettingsFieldBounds(settings, field)
	check(t, err)
	clickRect(t, a, bounds)
	check(t, a.QueueKey(KeyDown, End, 0, false))
	editTextField(t, a, " A")
	dispatchEdits(t, a, 1)
	if !seen[0].HasFrame || seen[0].Text != "Élodie A" {
		t.Fatalf("missing edit frame or text: %+v", seen[0])
	}
	check(t, field.SetText("Later"))
	dispatchEdits(t, a, 0)
	for range 3 {
		check(t, a.ResetSettingsPage(settings, page))
	}
	dispatchEdits(t, a, 2)
	if !a.closed || len(seen) != 3 || a.textChangeHandlers != 0 || field.textChangeHandler != nil {
		t.Fatalf("invalid close behavior: %+v", seen)
	}
	for _, event := range seen[1:] {
		if event.Node != field || event.Text != "Élodie" || event.HasFrame || event.Frame != 0 {
			t.Fatalf("invalid out-of-frame reset: %+v", event)
		}
	}
}

func TestTextCallbacksProvider(t *testing.T) {
	mode := os.Getenv("CUI_VALUE_FIXTURE")
	if mode == "" {
		t.Skip("requires a provider fixture")
	}
	a := app(t)
	var ordinary []string
	handler := func(TextChangeNotificationV1) { t.Fatal("unexpected typed callback") }
	field := Input("title").OnTextChange(handler).OnChange(func(event Event) {
		ordinary = append(ordinary, event.Text)
	})
	root := Column("root").Children(field)
	switch mode {
	case "base-only":
		if a.SupportsTextChangeCallbacks() || !errors.Is(a.Mount(root), ErrTextChangeCallbacksUnavailable) || field.app != nil {
			t.Fatal("mount accepted an unavailable text callback")
		}
		check(t, field.SetTextChangeHandler(nil))
		check(t, a.Mount(root))
		if !errors.Is(field.SetTextChangeHandler(handler), ErrTextChangeCallbacksUnavailable) {
			t.Fatal("mounted field accepted an unavailable text callback")
		}
		check(t, a.Step(0))
		focusTextField(t, a, field)
		editTextField(t, a, "Legacy")
		dispatchEdits(t, a, 1)
		if !slices.Equal(ordinary, []string{"Legacy"}) {
			t.Fatal("unavailable capability broke ordinary Change")
		}
	case "text-callback-capacity":
		check(t, a.Mount(root))
		check(t, a.Step(0))
		count, err := a.Dispatch()
		if count != 0 || err == nil || !strings.Contains(strings.ToLower(err.Error()), "capacity") {
			t.Fatalf("expected bounded dispatch, got count %d and error %v", count, err)
		}
		notice, ok, err := a.PollValueNotificationV1()
		check(t, err)
		if !ok || notice.Text == nil || notice.Node != field || len(notice.Text.Text) != 8192 {
			t.Fatalf("manual retry failed: %+v", notice)
		}
		dispatchEdits(t, a, 0)
	case "text-callback-bad-owner":
		check(t, a.Mount(root))
		check(t, a.Step(0))
		count, err := a.Dispatch()
		if count != 0 || err == nil || !strings.Contains(err.Error(), "invalid V1 text notification") {
			t.Fatalf("expected invalid text owner, got count %d and error %v", count, err)
		}
		dispatchEdits(t, a, 0)
	default:
		t.Fatalf("unexpected fixture mode %q", mode)
	}
}
