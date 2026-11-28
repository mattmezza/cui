// Run a Reports workspace with a reusable split-button export format.
package main

import (
	"flag"
	"fmt"

	"github.com/mattmezza/cui/bindings/go/cui"
)

func main() {
	font := flag.String("font", "", "path to a font for the native SDL window")
	flag.Parse()
	app, err := cui.New(cui.Options{
		Title: "Reports", Width: 640, Height: 420, Native: *font != "", FontPath: *font,
	})
	must(err)
	defer app.Close()
	supported, err := app.SupportsMenuCommandNotifications()
	must(err)
	if !supported {
		panic(cui.ErrMenuCommandNotificationsUnavailable)
	}

	status := cui.Label("Quarterly report is ready")
	csv, json := cui.Item("csv", "CSV"), cui.Item("json", "JSON")
	export := cui.DropdownButton("export", "Export CSV", "Choose export format").Children(csv, json)
	format := "CSV"
	saveReport := func() {
		message := fmt.Sprintf("Exported Quarterly report as %s", format)
		must(status.SetText(message))
		fmt.Println(message)
	}
	export.OnClick(func(cui.Event) { saveReport() }).
		OnMenuCommand(func(event cui.MenuCommandNotificationV1) {
			switch event.CommandNode {
			case csv:
				format = "CSV"
			case json:
				format = "JSON"
			default:
				return
			}
			must(export.SetText("Export " + format))
			saveReport()
		})
	must(app.Mount(cui.Column("reports").GapUnits(3).
		Children(cui.Label("Reports workspace"), export, status)))

	if *font != "" {
		must(app.Run(.016))
		return
	}

	must(app.Step(.016))
	primary, err := app.DropdownPartBounds(export, false)
	must(err)
	click(app, primary)
	checkStatus(app, status, "Exported Quarterly report as CSV")
	trigger, err := app.DropdownPartBounds(export, true)
	must(err)
	click(app, trigger)
	entry, err := app.Bounds(json)
	must(err)
	click(app, entry)
	checkStatus(app, status, "Exported Quarterly report as JSON")
}

func click(app *cui.App, rect cui.Rect) {
	x, y := rect.X+rect.Width/2, rect.Y+rect.Height/2
	must(app.QueuePointer(cui.PointerDown, x, y))
	must(app.QueuePointer(cui.PointerUp, x, y))
	must(app.Step(.016))
	_, err := app.Dispatch()
	must(err)
}

func checkStatus(app *cui.App, status *cui.Node, expected string) {
	text, err := app.Text(status)
	must(err)
	if text != expected {
		panic(text)
	}
}

func must(err error) {
	if err != nil {
		panic(err)
	}
}
