package cui

import (
	"errors"
	"math"
	"os"
	"strings"
	"testing"
)

func TestTextareaLayoutProvider(t *testing.T) {
	a := app(t)
	supported, err := a.SupportsTextareaLayout()
	check(t, err)
	if want := os.Getenv("CUI_EXPECT_LEGACY_TEXTAREA") != "1"; supported != want {
		t.Fatalf("Textarea layout support = %v, want %v", supported, want)
	}
	notes := Textarea("notes").Detail("Write a note")
	root := Column("root").Children(notes)
	if !supported {
		if err := a.Mount(root); !errors.Is(err, ErrTextareaLayoutUnavailable) {
			t.Fatalf("mount with placeholder: %v", err)
		}
		notes.Detail("").TextareaLayout(&TextareaLayout{Rows: 4})
		if err := a.Mount(root); !errors.Is(err, ErrTextareaLayoutUnavailable) {
			t.Fatalf("mount with layout: %v", err)
		}
		check(t, notes.SetTextareaLayout(nil))
		check(t, a.Mount(root))
		check(t, a.Step(.016))
		press(t, a, notes)
		if err := notes.SetTextareaLayout(&TextareaLayout{ReadOnly: true}); !errors.Is(err, ErrTextareaLayoutUnavailable) {
			t.Fatalf("layout on legacy provider: %v", err)
		}
		if err := notes.Detail("Write a note").Err(); !errors.Is(err, ErrTextareaLayoutUnavailable) {
			t.Fatalf("placeholder on legacy provider: %v", err)
		}
		check(t, a.QueueText("Legacy"))
		check(t, a.Step(.016))
		value, err := a.Text(notes)
		check(t, err)
		if value != "Legacy" {
			t.Fatalf("legacy text: %q", value)
		}
		return
	}

	const text = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"
	var changes []Event
	record := func(e Event) { changes = append(changes, e) }
	layout := TextareaLayout{Width: 90, MaxRows: 5, AutoGrow: true, ReadOnly: true}
	notes.Text(text).TextareaLayout(&layout).OnChange(record)
	next := Input("next").OnChange(record)
	root.Children(next)
	layout.Width = 160
	check(t, a.Mount(root))
	check(t, a.Step(.016))
	wrapped, err := a.Bounds(notes)
	check(t, err)
	if wrapped.Width != 90 {
		t.Fatalf("expected the copied width, got %+v", wrapped)
	}
	press(t, a, notes)
	check(t, a.QueueText("ignored"))
	check(t, a.Step(.016))
	value, err := a.Text(notes)
	check(t, err)
	dispatchEdits(t, a, 0)
	if value != text {
		t.Fatalf("read-only text changed: %q", value)
	}
	for _, invalid := range []TextareaLayout{
		{Width: float32(math.NaN())}, {Width: -2}, {Height: -1}, {Rows: 513}, {MinRows: 8, MaxRows: 2},
	} {
		if err := notes.SetTextareaLayout(&invalid); err == nil {
			t.Fatalf("accepted %+v", invalid)
		}
	}
	check(t, a.Step(.016))
	afterError, err := a.Bounds(notes)
	check(t, err)
	if afterError != wrapped {
		t.Fatalf("invalid call changed %+v to %+v", wrapped, afterError)
	}

	check(t, notes.SetTextareaLayout(&TextareaLayout{Width: 90, AutoGrow: true, NoWrap: true, NoIndent: true}))
	check(t, a.Step(.016))
	unwrapped, err := a.Bounds(notes)
	check(t, err)
	if unwrapped.Height >= wrapped.Height {
		t.Fatalf("expected no-wrap height reduction: %+v -> %+v", wrapped, unwrapped)
	}
	check(t, a.QueueText("é"))
	check(t, a.Step(.016))
	dispatchEdits(t, a, 1)
	if changes[0].Node != notes || !strings.Contains(changes[0].Text, "é") {
		t.Fatalf("unexpected first change: %+v", changes[0])
	}
	check(t, a.QueueKey(KeyDown, Tab, 0, false))
	check(t, a.Step(.016))
	check(t, a.QueueText("Next"))
	check(t, a.Step(.016))
	dispatchEdits(t, a, 1)
	if changes[1].Node != next || changes[1].Text != "Next" {
		t.Fatalf("Tab did not move focus: %+v", changes[1])
	}

	check(t, notes.SetTextareaLayout(&TextareaLayout{Width: -1, Height: 105}))
	check(t, a.Step(.016))
	grown, err := a.Bounds(notes)
	check(t, err)
	if grown.Width != 448 || grown.Height != 105 {
		t.Fatalf("configured bounds: %+v", grown)
	}
	check(t, notes.SetTextareaLayout(nil))
	check(t, notes.Detail("").Err())
	check(t, a.Step(.016))
	defaults, err := a.Bounds(notes)
	check(t, err)
	value, err = a.Text(notes)
	check(t, err)
	if defaults.Width != 280 || value != changes[0].Text {
		t.Fatalf("reset bounds: %+v, text %q", defaults, value)
	}
	dispatchEdits(t, a, 0)
	check(t, notes.Remove())
	if err := notes.SetTextareaLayout(&layout); err == nil {
		t.Fatal("removed Textarea accepted a layout")
	}
}

func dispatchEdits(t *testing.T, app *App, want int) {
	t.Helper()
	count, err := app.Dispatch()
	check(t, err)
	if count != want {
		t.Fatalf("dispatched %d edits, want %d", count, want)
	}
}
