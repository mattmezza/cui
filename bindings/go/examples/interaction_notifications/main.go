// Build a report toolbar and read commands, selection and schedule changes.
package main

import (
	"fmt"
	"slices"

	"github.com/mattmezza/cui/bindings/go/cui"
)

func main() {
	app, err := cui.New(cui.Options{Title: "Reports", Width: 600, Height: 540})
	must(err)
	defer app.Close()
	categories, err := app.InteractionNotificationCategoriesV1()
	must(err)
	if !slices.Contains(categories, cui.InteractionMenuCommandV1) ||
		!slices.Contains(categories, cui.InteractionButtonGroupChangeV1) ||
		!slices.Contains(categories, cui.InteractionDateChangeV1) {
		panic("this example requires Menu, ButtonGroup and Date notifications")
	}

	csv := cui.Item("csv", "CSV")
	export := cui.Menu("export").Text("Export").Children(csv).Selected(csv)
	grid := cui.Button("grid").Text("Grid")
	layout := cui.ButtonGroup("layout").Children(grid).ButtonGroupSelection(cui.ButtonGroupMultiple)
	calendar := cui.Calendar("schedule").Date(cui.Date{Year: 2024, Month: 2, Day: 27})
	status := cui.Label("Ready to export")
	must(app.Mount(cui.Column("reports").GapPx(12).Children(export, layout, calendar, status)))
	must(app.Step(.016))

	click := func(bounds cui.Rect) {
		x, y := bounds.X+bounds.Width/2, bounds.Y+bounds.Height/2
		must(app.QueuePointer(cui.PointerDown, x, y))
		must(app.QueuePointer(cui.PointerUp, x, y))
		must(app.Step(.016))
	}
	for _, node := range []*cui.Node{export, csv, grid} {
		bounds, err := app.Bounds(node)
		must(err)
		click(bounds)
	}
	bounds, err := app.CalendarDayBounds(calendar, cui.Date{Year: 2024, Month: 2, Day: 29})
	must(err)
	click(bounds)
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
		case event.DateChange != nil && event.DateChange.Node == calendar:
			date := event.DateChange.Date
			message := fmt.Sprintf("Run date: %04d-%02d-%02d", date.Year, date.Month, date.Day)
			fmt.Println(message)
			must(status.SetText(message))
		}
	}
	must(app.Step(.016))
}

func must(err error) {
	if err != nil {
		panic(err)
	}
}
