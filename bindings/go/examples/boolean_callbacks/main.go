// Edit workspace preferences using applied boolean callbacks.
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
		Title: "Workspace preferences", Width: 440, Height: 240, Native: *font != "", FontPath: *font,
	})
	must(err)
	defer app.Close()
	if !app.SupportsBooleanChangeCallbacks() {
		panic(cui.ErrBooleanChangeCallbacksUnavailable)
	}

	controls := []*cui.Node{
		cui.Checkbox("digest").Text("Weekly digest"),
		cui.Switch("sync").Text("Sync preferences"),
		cui.Toggle("compact").Text("Compact layout"),
	}
	enabled := map[*cui.Node]bool{}
	status := cui.Label("No preferences enabled")
	update := func(event cui.BooleanChangeNotificationV1) {
		if event.Value {
			enabled[event.Node] = true
		} else {
			delete(enabled, event.Node)
		}
		must(status.SetText(fmt.Sprintf("Preferences enabled: %d of %d", len(enabled), len(controls))))
	}
	for _, control := range controls {
		control.OnBooleanChange(update)
	}
	must(app.Mount(cui.Column("workspace").GapUnits(2).Children(
		cui.Label("Workspace preferences"), controls[0], controls[1], controls[2], status,
	)))
	if *font != "" {
		must(app.Run(.016))
		return
	}

	must(app.Step(.016))
	for _, control := range controls {
		bounds, err := app.Bounds(control)
		must(err)
		x, y := bounds.X+bounds.Width/2, bounds.Y+bounds.Height/2
		must(app.QueuePointer(cui.PointerDown, x, y))
		must(app.QueuePointer(cui.PointerUp, x, y))
		must(app.Step(.016))
	}
	count, err := app.Dispatch()
	must(err)
	if count != len(controls) || len(enabled) != len(controls) {
		panic("expected three applied preferences")
	}
	fmt.Println("All workspace preferences enabled")
}

func must(err error) {
	if err != nil {
		panic(err)
	}
}
