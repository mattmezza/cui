// Build a report workspace and read commands, selections and schedule changes.
package main

import (
	"fmt"
	"slices"

	"github.com/mattmezza/cui/bindings/go/cui"
)

func main() {
	app, err := cui.New(cui.Options{Title: "Reports", Width: 600, Height: 800})
	must(err)
	defer app.Close()
	categories, err := app.InteractionNotificationCategoriesV1()
	must(err)
	if !slices.Contains(categories, cui.InteractionMenuCommandV1) ||
		!slices.Contains(categories, cui.InteractionButtonGroupChangeV1) ||
		!slices.Contains(categories, cui.InteractionDateChangeV1) ||
		!slices.Contains(categories, cui.InteractionCommandV1) ||
		!slices.Contains(categories, cui.InteractionTreeChangeV1) {
		panic("this example requires Menu, ButtonGroup, Date, Command and Tree notifications")
	}

	csv := cui.Item("csv", "CSV")
	export := cui.Menu("export").Text("Export").Children(csv).Selected(csv)
	grid := cui.Button("grid").Text("Grid")
	layout := cui.ButtonGroup("layout").Children(grid).ButtonGroupSelection(cui.ButtonGroupMultiple)
	calendar := cui.Calendar("schedule").Date(cui.Date{Year: 2024, Month: 2, Day: 27})
	exportReport := cui.Item("export-report", "Export report")
	palette := cui.Command("actions").VisualSize(300, 110).
		Children(cui.Item("open-report", "Open report"), exportReport)
	folder := cui.Item("docs", "Documents").Checked(true)
	notes := cui.Item("notes", "Release notes").StepStatus(1)
	files := cui.Tree("files").VisualSize(280, 100).Children(folder, notes).Selected(folder)
	status := cui.Label("Ready to export")
	must(app.Mount(cui.Column("reports").GapPx(12).Children(export, layout, calendar, palette, files, status)))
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
	must(palette.SetText("export"))
	must(app.Step(.016))
	bounds, err = app.CommandItemBounds(palette, exportReport)
	must(err)
	click(bounds)
	bounds, err = app.Bounds(notes)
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
		case event.Command != nil && event.Command.Reason == cui.CommandActivateV1 &&
			event.Command.Node == exportReport:
			fmt.Println("Command palette: Export report")
			must(status.SetText("Report export requested"))
		case event.TreeChange != nil && event.TreeChange.Selection != nil &&
			event.TreeChange.Selection.SelectedNode == notes:
			fmt.Println("Selected Release notes")
			must(status.SetText("Selected Release notes"))
		}
	}
	must(app.Step(.016))
}

func must(err error) {
	if err != nil {
		panic(err)
	}
}
