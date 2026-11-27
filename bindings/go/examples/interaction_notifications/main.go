// Build a report toolbar and consume commands and selection from one FIFO.
package main

import (
	"fmt"
	"slices"

	"github.com/mattmezza/cui/bindings/go/cui"
)

func main() {
	app, err := cui.New(cui.Options{Title: "Reports", Width: 600, Height: 400})
	must(err)
	defer app.Close()
	categories, err := app.InteractionNotificationCategoriesV1()
	must(err)
	if !slices.Contains(categories, cui.InteractionMenuCommandV1) ||
		!slices.Contains(categories, cui.InteractionButtonGroupChangeV1) {
		panic("this toolbar requires Menu commands and ButtonGroup changes")
	}

	csv := cui.Item("csv", "CSV")
	export := cui.Menu("export").Text("Export").Children(csv).Selected(csv)
	grid := cui.Button("grid").Text("Grid")
	layout := cui.ButtonGroup("layout").Children(grid).ButtonGroupSelection(cui.ButtonGroupMultiple)
	status := cui.Label("Ready to export")
	must(app.Mount(cui.Column("reports").GapPx(12).Children(export, layout, status)))
	must(app.Step(.016))

	for _, node := range []*cui.Node{export, csv, grid} {
		bounds, err := app.Bounds(node)
		must(err)
		x, y := bounds.X+bounds.Width/2, bounds.Y+bounds.Height/2
		must(app.QueuePointer(cui.PointerDown, x, y))
		must(app.QueuePointer(cui.PointerUp, x, y))
		must(app.Step(.016))
	}
	for {
		event, present, err := app.PollInteractionNotificationV1()
		must(err)
		if !present {
			break
		}
		switch {
		case event.MenuCommand != nil && event.MenuCommand.CommandNode == csv:
			fmt.Println("Export CSV")
			must(status.SetText("CSV export requested"))
		case event.ButtonGroupChange != nil && event.ButtonGroupChange.Node == layout:
			fmt.Println("Grid selected:", slices.Contains(event.ButtonGroupChange.SelectedButtons, grid))
		}
	}
	must(app.Step(.016))
}

func must(err error) {
	if err != nil {
		panic(err)
	}
}
