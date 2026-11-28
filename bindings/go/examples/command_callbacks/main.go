// Run a Reports workspace with typed Command change and activation handlers.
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
		Title: "Reports workspace", Width: 640, Height: 420, Native: *font != "", FontPath: *font,
	})
	must(err)
	defer app.Close()
	supported, err := app.SupportsCommandNotifications()
	must(err)
	if !supported {
		panic(cui.ErrCommandNotificationsUnavailable)
	}
	const filterHint = "Type to filter actions"
	open := cui.Item("open", "Open quarterly report")
	export := cui.Item("export", "Export report as CSV")
	search := cui.Label(filterHint)
	status := cui.Label("Choose a report action")
	var confirmed *cui.Node
	palette := cui.Command("Report actions").Children(open, export).
		OnCommandChange(func(event cui.CommandNotificationV1) {
			switch event.Reason {
			case cui.CommandQueryV1:
				if query := *event.Query; query != "" {
					must(search.SetText("Searching for " + query))
				} else {
					must(search.SetText(filterHint))
				}
			case cui.CommandSelectionV1:
				if event.RelatedNode == export {
					must(status.SetText("Export report as CSV selected"))
				} else if event.RelatedNode == open {
					must(status.SetText("Open quarterly report selected"))
				}
			}
		}).
		OnCommandActivate(func(event cui.CommandNotificationV1) {
			confirmed = event.Node
			message := "Quarterly report opened"
			if confirmed == export {
				message = "Quarterly report exported as CSV"
			}
			must(status.SetText(message))
			fmt.Println(message)
		})
	must(app.Mount(cui.Column("reports").GapUnits(3).
		Children(cui.Label("Reports workspace"), palette, search, status)))
	if *font != "" {
		must(app.Run(.016))
		return
	}

	must(app.Step(.016))
	press(app, cui.Tab)
	must(app.Step(.016))
	must(app.QueueText("export"))
	must(app.Step(.016))
	if count, err := app.Dispatch(); err != nil || count != 2 || confirmed != nil {
		panic(fmt.Sprintf("expected selection and query without confirmation: %d, %v", count, err))
	}
	press(app, cui.Enter)
	must(app.Step(.016))
	if count, err := app.Dispatch(); err != nil || count != 1 || confirmed != export {
		panic(fmt.Sprintf("expected the export confirmation: %d, %v", count, err))
	}
}

func press(app *cui.App, key cui.Key) {
	must(app.QueueKey(cui.KeyDown, key, 0, false))
	must(app.QueueKey(cui.KeyUp, key, 0, false))
}

func must(err error) {
	if err != nil {
		panic(err)
	}
}
