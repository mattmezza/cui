// Open a headless report confirmation and read its activation and close.
package main

import (
	"fmt"

	"github.com/mattmezza/cui/bindings/go/cui"
)

func main() {
	app, err := cui.New(cui.Options{Title: "Reports", Width: 560, Height: 360})
	must(err)
	defer app.Close()
	supported, err := app.SupportsDialogActionNotifications()
	must(err)
	if !supported {
		panic(cui.ErrDialogActionNotificationsUnavailable)
	}

	status := cui.Label("Draft report")
	keep := cui.Button("keep").Text("Keep editing").Variant(cui.Outline).
		DialogAction(cui.DialogActionCancel)
	publish := cui.Button("publish").Text("Publish report").Variant(cui.Primary).
		DialogAction(cui.DialogActionConfirm)
	confirmation := cui.AlertDialog("confirmation", "Publish this report?", "Readers will see the new version.").
		DialogOptions(&cui.DialogOptions{Centered: true}).
		Children(cui.DialogSlot("actions", cui.DialogFooter).Children(keep, publish)).Open(true)
	must(app.Mount(cui.Column("reports").GapUnits(3).Children(cui.Label("Quarterly report"), status, confirmation)))
	must(app.Step(.016))

	box, err := app.Bounds(publish)
	must(err)
	x, y := box.X+box.Width/2, box.Y+box.Height/2
	must(app.QueuePointer(cui.PointerDown, x, y))
	must(app.QueuePointer(cui.PointerUp, x, y))
	must(app.Step(.016))

	action := next(app).Action
	close := next(app).Value
	if action == nil || action.Dialog != confirmation || action.Role != cui.DialogActionConfirm ||
		close == nil || close.Kind != cui.ValueNotificationSurfaceCloseV1 ||
		close.Node != confirmation || close.Surface.Result != cui.SurfaceAccepted {
		panic("the report confirmation was not accepted")
	}
	must(status.SetText("Report published"))
	must(app.Step(.016))
	text, err := app.Text(status)
	must(err)
	fmt.Println(text)
}

func next(app *cui.App) cui.DialogNotificationV1 {
	event, ok, err := app.PollDialogActionNotificationV1()
	must(err)
	if !ok {
		panic("expected a pending dialog notification")
	}
	return event
}

func must(err error) {
	if err != nil {
		panic(err)
	}
}
