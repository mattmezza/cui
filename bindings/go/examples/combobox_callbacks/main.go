// Demonstrate a deployment-region form with typed ComboBox changes.
package main

import (
	"flag"
	"fmt"

	"github.com/mattmezza/cui/bindings/go/cui"
)

func main() {
	font := flag.String("font", "", "path to a font for an SDL window")
	flag.Parse()
	app, err := cui.New(cui.Options{
		Title: "Deployment region", Width: 520, Height: 320, Native: *font != "", FontPath: *font,
	})
	must(err)
	defer app.Close()
	supported, err := app.SupportsComboBoxNotifications()
	must(err)
	if !supported {
		panic(cui.ErrComboBoxNotificationsUnavailable)
	}

	europe := cui.Item("eu", "Europe")
	americas := cui.Item("us", "Americas")
	names := map[*cui.Node]string{europe: "Europe", americas: "Americas"}
	filter := cui.Label("Type to filter the regions")
	destination := cui.Label("Deploying to Europe")
	var selected *cui.Node
	region := cui.ComboBox("region", "Choose a region").Children(europe, americas).
		Selected(europe).OnComboBoxChange(func(event cui.ComboBoxChangeNotificationV1) {
		switch event.Reason {
		case cui.ComboBoxQueryChange:
			text := "Showing all regions"
			if event.Query != "" {
				text = "Filtering regions for " + event.Query
			}
			must(filter.SetText(text))
		case cui.ComboBoxSelectionChange:
			if name, exists := names[event.SelectedNode]; exists {
				selected = event.SelectedNode
				must(destination.SetText("Deploying to " + name))
			}
		}
	})
	must(app.Mount(cui.Column("deployment").GapUnits(2).
		Children(cui.Label("Deployment region"), region, filter, destination)))
	if *font != "" {
		must(app.Run(.016))
		return
	}

	must(app.Step(.016))
	bounds, err := app.Bounds(region)
	must(err)
	x, y := bounds.X+bounds.Width/2, bounds.Y+bounds.Height/2
	must(app.QueuePointer(cui.PointerDown, x, y))
	must(app.QueuePointer(cui.PointerUp, x, y))
	must(app.Step(.016))
	must(app.QueueText("Am"))
	must(app.QueueKey(cui.KeyDown, cui.Enter, 0, false))
	must(app.Step(.016))
	count, err := app.Dispatch()
	must(err)
	if count != 2 || selected != americas {
		panic("expected query followed by Americas selection")
	}
	fmt.Println("Deploying to " + names[selected])
}

func must(err error) {
	if err != nil {
		panic(err)
	}
}
