package cui

import (
	"errors"
	"math"
	"os"
	"slices"
	"testing"
)

func TestButtonPaintAuthoring(t *testing.T) {
	color, opacity, radius := uint32(0), float64(0), float64(0)
	corners := CornerRadii{1, 2, 3, 4}
	shadows := []BoxShadow{{OffsetY: 3, Sigma: 1, Kind: ShadowInset, RGBA: 0x00000066}}
	n := Button("save").ButtonPaint(ButtonPaintHover, ButtonPaint{
		BackgroundRGBA: &color, Radius: &radius, Corners: &corners, Opacity: &opacity, Shadows: shadows,
	})
	check(t, n.Err())
	color, corners.BottomLeft, shadows[0].OffsetY = 0x123456ff, 7, 8
	wire := n.buttonPaint[ButtonPaintHover]
	if wire.struct_size != 248 || wire.fields != 121 || wire.opacity != 0 || wire.background_rgba != 0 ||
		wire.bottom_left != 3 || wire.shadow_count != 1 || wire.shadows[0].offset_y != 3 || wire.shadows[0].kind != 1 {
		t.Fatal("explicit zeros or copied phase fields are incorrect")
	}
	nan := math.NaN()
	for _, invalid := range []ButtonPaint{
		{Opacity: &nan}, {Shadows: make([]BoxShadow, 9)}, {Corners: &CornerRadii{TopLeft: -1}},
	} {
		if n.SetButtonPaint(ButtonPaintHover, invalid) == nil || n.buttonPaint[ButtonPaintHover] != wire {
			t.Fatal("invalid update changed the authored phase")
		}
	}
	if n.SetButtonPaint(6, ButtonPaint{}) == nil || Label("wrong").SetButtonPaint(ButtonPaintHover, ButtonPaint{}) == nil {
		t.Fatal("accepted invalid phase or node")
	}
	check(t, n.SetButtonPaint(ButtonPaintHover, ButtonPaint{Shadows: []BoxShadow{}}))
	if w := n.buttonPaint[ButtonPaintHover]; w.fields != 64 || w.shadow_count != 0 {
		t.Fatal("empty list should replace inherited shadows")
	}
	check(t, n.SetButtonPaint(ButtonPaintHover, ButtonPaint{}))
	if len(n.buttonPaint) != 0 {
		t.Fatal("empty paint should clear the phase")
	}
}

func TestButtonPaintProvider(t *testing.T) {
	a := app(t)
	supported, err := a.SupportsButtonPaint()
	check(t, err)
	if supported != (os.Getenv("CUI_EXPECT_BUTTON_PAINT") != "0") {
		t.Fatal("wrong provider capability")
	}
	if supported {
		return
	}
	save := Button("save").Text("Save").ButtonPaint(ButtonPaintHover, ButtonPaint{Shadows: []BoxShadow{}})
	root := Column("root").Children(save)
	if !errors.Is(a.Mount(root), ErrButtonPaintUnavailable) || a.root != nil || save.app != nil {
		t.Fatal("unsupported paint must be rejected before mounting")
	}
	check(t, save.SetButtonPaint(ButtonPaintHover, ButtonPaint{}))
	check(t, a.Mount(root))
	check(t, a.Step(0))
	if !errors.Is(save.SetButtonPaint(ButtonPaintHover, ButtonPaint{Shadows: []BoxShadow{}}), ErrButtonPaintUnavailable) {
		t.Fatal("live paint must report unsupported")
	}
	check(t, save.SetButtonPaint(ButtonPaintHover, ButtonPaint{}))
	queueButtonGroupClick(t, a, save)
	check(t, a.Step(0))
	event, ok, err := a.PollEvent()
	check(t, err)
	if !ok || event.Node != save || event.Type != 1 {
		t.Fatal("older provider lost the ordinary Button Click")
	}
}

func TestButtonPaintLive(t *testing.T) {
	a := app(t)
	supported, err := a.SupportsButtonPaint()
	check(t, err)
	if !supported {
		t.Skip("provider has no Button paint")
	}
	color := uint32(0x154467ff)
	paint := ButtonPaint{BackgroundRGBA: &color, Shadows: []BoxShadow{{OffsetY: 1, Sigma: 1, Kind: ShadowInset}}}
	var order []*Node
	list := Button("list").Text("List")
	grid := Button("grid").Text("Grid").ButtonPaint(ButtonPaintSelected, paint).
		OnClick(func(event Event) { order = append(order, event.Node) })
	group := ButtonGroup("view").Children(list, grid).ButtonGroupSelection(ButtonGroupSingle, list).
		OnButtonGroupChange(func(event ButtonGroupChange) { order = append(order, event.Node) })
	save := Button("save").Text("Save").ButtonPaint(ButtonPaintDisabled, paint)
	publish := Button("publish").Text("Publish").DialogAction(DialogActionConfirm).ButtonPaint(ButtonPaintFocus, paint)
	dialog := Dialog("confirm", "Publish report?", "").DialogOptions(&DialogOptions{Centered: true}).
		Children(DialogSlot("footer", DialogFooter).Children(publish))
	undo := Button("undo").Text("Undo").ButtonPaint(ButtonPaintHover, paint).
		OnClick(func(event Event) { order = append(order, event.Node) })
	notice := Notification("notice", "Saved", "").Action(undo)
	check(t, a.Mount(Column("root").GapPx(12).Children(group, save, dialog, notice)))
	if len(grid.buttonPaint) != 0 {
		t.Fatal("bridge should own the paint after mount")
	}
	check(t, a.Step(0))
	before, err := a.Bounds(grid)
	check(t, err)
	check(t, grid.SetButtonPaint(ButtonPaintActive, ButtonPaint{Shadows: []BoxShadow{}}))
	check(t, a.Step(0))
	after, err := a.Bounds(grid)
	check(t, err)
	count, err := a.Dispatch()
	check(t, err)
	if after != before || count != 0 {
		t.Fatal("setting paint changed bounds or fired events")
	}
	queueButtonGroupClick(t, a, grid)
	check(t, a.Step(0))
	selection, err := group.CurrentButtonGroupSelection()
	check(t, err)
	count, err = a.Dispatch()
	check(t, err)
	if !slices.Equal(selection.SelectedButtons, []*Node{grid}) || count != 2 || !slices.Equal(order, []*Node{grid, group}) {
		t.Fatal("paint changed group selection or callback order")
	}
	check(t, grid.SetButtonPaint(ButtonPaintSelected, ButtonPaint{}))
	check(t, dialog.Open(true).Err())
	check(t, a.Step(0.016))
	queueButtonGroupClick(t, a, publish)
	check(t, a.Step(0.016))
	open, err := a.Open(dialog)
	check(t, err)
	if open {
		t.Fatal("styled Dialog Confirm failed to close")
	}
	_, err = a.Dispatch()
	check(t, err)
	check(t, notice.Open(true).Err())
	check(t, a.Step(0.016))
	queueButtonGroupClick(t, a, undo)
	check(t, a.Step(0.016))
	_, err = a.Dispatch()
	check(t, err)
	open, err = a.Open(notice)
	check(t, err)
	if !open || !slices.Equal(order, []*Node{grid, group, undo}) {
		t.Fatal("styled Notification action did not deliver an ordinary Click")
	}
	check(t, notice.Remove())
	if undo.SetButtonPaint(ButtonPaintHover, ButtonPaint{}) == nil {
		t.Fatal("accepted paint after parent removal")
	}
}
