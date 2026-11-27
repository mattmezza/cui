package cui

import (
	"errors"
	"math"
	"os"
	"strings"
	"testing"
)

func TestInputLayoutProvider(t *testing.T) {
	a := app(t)
	supported, err := a.SupportsInputLayout()
	check(t, err)
	if want := os.Getenv("CUI_EXPECT_LEGACY_INPUT") != "1"; supported != want {
		t.Fatalf("Input layout support = %v, want %v", supported, want)
	}
	field := Input("city").Placeholder("Enter a city")
	root := Column("root").Children(field)
	if !supported {
		if err := a.Mount(root); !errors.Is(err, ErrInputLayoutUnavailable) {
			t.Fatalf("mount with placeholder: %v", err)
		}
		field.Placeholder("").InputLayout(&InputLayout{Width: -1})
		if err := a.Mount(root); !errors.Is(err, ErrInputLayoutUnavailable) {
			t.Fatalf("mount with layout: %v", err)
		}
		check(t, field.SetInputLayout(nil))
		check(t, a.Mount(root))
		check(t, a.Step(.016))
		if err := field.SetInputLayout(&InputLayout{ReadOnly: true}); !errors.Is(err, ErrInputLayoutUnavailable) {
			t.Fatalf("layout on legacy provider: %v", err)
		}
		if err := field.SetPlaceholder("Hint"); !errors.Is(err, ErrInputLayoutUnavailable) {
			t.Fatalf("placeholder on legacy provider: %v", err)
		}
		press(t, a, field)
		check(t, a.QueueText("Legacy"))
		check(t, a.Step(.016))
		text, err := a.Text(field)
		check(t, err)
		if text != "Legacy" {
			t.Fatalf("legacy text = %q", text)
		}
		return
	}

	var changes []Event
	layout := InputLayout{Width: 180, DesignSize: XS, ReadOnly: true, TextAlign: InputAlignCenter}
	field.InputLayout(&layout).OnChange(func(e Event) { changes = append(changes, e) })
	layout.Width = 200
	check(t, a.Mount(root))
	check(t, a.Step(.016))
	laidOut, err := a.Bounds(field)
	check(t, err)
	if laidOut.Width != 180 || laidOut.Height != 20 {
		t.Fatalf("initial Input bounds = %+v", laidOut)
	}
	press(t, a, field)
	check(t, a.QueueText("ignored"))
	check(t, a.Step(.016))
	text, err := a.Text(field)
	check(t, err)
	dispatchEdits(t, a, 0)
	if text != "" {
		t.Fatalf("read-only text changed: %q", text)
	}
	for _, invalid := range []InputLayout{
		{Width: float32(math.NaN())}, {Height: -1}, {DesignSize: 99}, {TextAlign: 99},
	} {
		if err := field.SetInputLayout(&invalid); err == nil {
			t.Fatalf("accepted invalid options %+v", invalid)
		}
	}
	for _, invalid := range []string{"bad\x00hint", strings.Repeat("é", 2049), "\xff"} {
		if err := field.SetPlaceholder(invalid); err == nil {
			t.Fatal("accepted an invalid placeholder")
		}
	}
	check(t, a.Step(.016))
	bounds, err := a.Bounds(field)
	check(t, err)
	if bounds != laidOut || field.inputHint != "Enter a city" {
		t.Fatalf("invalid calls changed state: %+v, %q", bounds, field.inputHint)
	}

	check(t, field.SetInputLayout(&InputLayout{Width: -1, Height: 56, DesignSize: XL, TextAlign: InputAlignEnd}))
	check(t, a.QueueText("Z"))
	check(t, a.QueueText("ürich"))
	check(t, a.Step(.016))
	bounds, err = a.Bounds(field)
	check(t, err)
	if bounds.Width != 448 || bounds.Height != 56 {
		t.Fatalf("grown Input bounds = %+v", bounds)
	}
	check(t, field.SetInputLayout(nil))
	check(t, a.Step(.016))
	bounds, err = a.Bounds(field)
	check(t, err)
	if bounds.Width != 280 || bounds.Height != 32 || field.inputHint != "Enter a city" {
		t.Fatalf("default Input bounds = %+v, hint %q", bounds, field.inputHint)
	}
	dispatchEdits(t, a, 1)
	if changes[0].Node != field || changes[0].Text != "Zürich" {
		t.Fatalf("unexpected Input event: %+v", changes[0])
	}
	check(t, field.SetPlaceholder(""))
	check(t, field.Remove())
	if err := field.SetPlaceholder("Stale"); err == nil {
		t.Fatal("removed Input accepted a placeholder")
	}
}
