// Build a deployment review and update its summary from applied selections.
package main

import (
	"flag"
	"fmt"
	"strings"

	"github.com/mattmezza/cui/bindings/go/cui"
)

func main() {
	font := flag.String("font", "", "path to a font for an SDL window")
	flag.Parse()
	app, err := cui.New(cui.Options{
		Title: "Deployment review", Width: 560, Height: 480, Native: *font != "", FontPath: *font,
	})
	must(err)
	defer app.Close()
	if !app.SupportsSelectionChangeCallbacks() {
		panic(cui.ErrSelectionChangeCallbacksUnavailable)
	}

	staging, production := cui.Item("staging", "Staging"), cui.Item("production", "Production")
	canary, full := cui.Item("canary", "Canary"), cui.Item("full", "Full rollout")
	prepare, review := cui.Item("prepare", "Prepare"), cui.Item("review", "Review")
	environment := cui.RadioGroup("environment").Children(staging, production).Selected(staging)
	rollout := cui.Select("rollout", "", "Choose rollout").Children(canary, full).Selected(canary)
	stages := cui.Stepper("stages").Children(prepare, review).Selected(prepare)
	summaryText := "Staging · Canary · Prepare"
	summary := cui.Label(summaryText)
	names := map[*cui.Node]string{
		staging: "Staging", production: "Production", canary: "Canary",
		full: "Full rollout", prepare: "Prepare", review: "Review",
	}
	values := map[*cui.Node]string{environment: names[staging], rollout: names[canary], stages: names[prepare]}
	observe := func(event cui.SelectionChangeNotificationV1) {
		name, present := names[event.SelectedNode]
		if !present {
			name = "No selection"
		}
		values[event.Node] = name
		summaryText = strings.Join([]string{values[environment], values[rollout], values[stages]}, " · ")
		must(summary.SetText(summaryText))
	}
	for _, field := range []*cui.Node{environment, rollout, stages} {
		field.OnSelectionChange(observe)
	}
	must(app.Mount(cui.Column("deployment").GapUnits(2).Children(
		cui.Label("Deployment review"), cui.Label("Environment"), environment,
		cui.Label("Rollout"), rollout, cui.Label("Stage"), stages, summary,
	)))
	if *font != "" {
		must(app.Run(.016))
		return
	}

	must(app.Step(0))
	for _, node := range []*cui.Node{production, rollout, full} {
		bounds, err := app.Bounds(node)
		must(err)
		click(app, bounds)
	}
	step, err := app.NumericPartBounds(stages, 2)
	must(err)
	click(app, step)
	count, err := app.Dispatch()
	must(err)
	must(app.Step(.016))
	bounds, err := app.Bounds(summary)
	must(err)
	if count != 3 || summaryText != "Production · Full rollout · Review" || bounds.Width <= 0 {
		panic("expected three applied selections and a rendered summary")
	}
	fmt.Println(summaryText)
}

func click(app *cui.App, r cui.Rect) {
	x, y := r.X+r.Width/2, r.Y+r.Height/2
	must(app.QueuePointer(cui.PointerDown, x, y))
	must(app.QueuePointer(cui.PointerUp, x, y))
	must(app.Step(.016))
}

func must(err error) {
	if err != nil {
		panic(err)
	}
}
