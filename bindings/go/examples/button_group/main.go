// Change the reporting range with a retained single-selection ButtonGroup.
package main

import (
	"flag"
	"fmt"

	"github.com/mattmezza/cui/bindings/go/cui"
)

func main() {
	font := flag.String("font", "", "font path for a native SDL window")
	flag.Parse()

	app, err := cui.New(cui.Options{
		Width: 520, Height: 260, Title: "Reporting range",
		Native: *font != "", FontPath: *font,
	})
	must(err)
	defer app.Close()

	supported, err := app.SupportsButtonGroupSelection()
	must(err)
	if !supported {
		panic("This example requires a CUI bridge with ButtonGroup selection")
	}

	day := cui.Button("day").Text("Day")
	week := cui.Button("week").Text("Week")
	paintSupported, err := app.SupportsButtonPaint()
	must(err)
	if paintSupported {
		hover, selected, text := uint32(0x20658aff), uint32(0x154467ff), uint32(0xffffffff)
		inset, err := app.ShadowCSS(0, 1, 2, 0, 0x00000066, cui.ShadowInset)
		must(err)
		for _, segment := range []*cui.Node{day, week} {
			must(segment.SetButtonPaint(cui.ButtonPaintHover,
				cui.ButtonPaint{BackgroundRGBA: &hover, ForegroundRGBA: &text}))
			must(segment.SetButtonPaint(cui.ButtonPaintSelected, cui.ButtonPaint{
				BackgroundRGBA: &selected, ForegroundRGBA: &text, Shadows: []cui.BoxShadow{inset},
			}))
		}
	}
	status := cui.Label("Showing the last day.")
	ranges := cui.ButtonGroup("range").Children(day, week).
		ButtonGroupLayout(cui.ButtonGroupHorizontal, cui.ButtonFocusOuterRing).
		ButtonGroupSelection(cui.ButtonGroupSingle, day).
		OnButtonGroupChange(func(change cui.ButtonGroupChange) {
			summary := "Showing the last day."
			if len(change.SelectedButtons) == 1 && change.SelectedButtons[0] == week {
				summary = "Showing the last week."
			}
			must(status.SetText(summary))
		})
	must(app.Mount(cui.Column("report").GapUnits(3).
		Children(cui.Label("Reporting range"), ranges, status)))

	if *font != "" {
		must(app.Run(1.0 / 60))
		return
	}

	must(app.Step(0))
	box, err := app.Bounds(week)
	must(err)
	x, y := box.X+box.Width/2, box.Y+box.Height/2
	must(app.QueuePointer(cui.PointerDown, x, y))
	must(app.QueuePointer(cui.PointerUp, x, y))
	must(app.Step(0))
	events, err := app.Dispatch()
	must(err)
	current, err := ranges.CurrentButtonGroupSelection()
	must(err)
	text, err := app.Text(status)
	must(err)
	if events != 2 || len(current.SelectedButtons) != 1 ||
		current.SelectedButtons[0] != week || text != "Showing the last week." {
		panic("expected a child Click, a committed Change, and an updated report")
	}
	fmt.Println(text)
}

func must(err error) {
	if err != nil {
		panic(err)
	}
}
