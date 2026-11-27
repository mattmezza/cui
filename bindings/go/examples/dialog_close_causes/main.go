// Run a headless Reports workspace and update its status from typed close causes.
package main

import (
	"fmt"

	"github.com/mattmezza/cui/bindings/go/cui"
)

func main() {
	app, err := cui.New(cui.Options{Title: "Reports", Width: 560, Height: 360})
	must(err)
	defer app.Close()
	supported, err := app.SupportsDialogCloseNotifications()
	must(err)
	if !supported {
		panic(cui.ErrDialogCloseNotificationsUnavailable)
	}

	status := cui.Label("Editing quarterly report")
	settings := cui.Dialog("settings", "Report settings", "Changes apply to the current draft.").
		DialogOptions(&cui.DialogOptions{Centered: true}).
		Children(cui.DialogSlot("body", cui.DialogBody).Children(cui.Label("Visibility: private")))
	must(app.Mount(cui.Column("reports").GapUnits(3).Children(cui.Label("Reports workspace"), status, settings)))

	updateStatus := func(cause cui.DialogCloseCause, message string) {
		event, ok, err := app.PollDialogNotificationV1()
		must(err)
		if !ok || event.Close == nil || event.Close.Node != settings || event.Close.Cause != cause {
			panic("expected a completed settings close")
		}
		must(status.SetText(message))
		must(app.Step(.016))
		text, err := app.Text(status)
		must(err)
		fmt.Println(text)
	}

	must(settings.Open(true).Err())
	must(app.Step(.016))
	must(app.QueueKey(cui.KeyDown, cui.Escape, 0, false))
	must(app.QueueKey(cui.KeyUp, cui.Escape, 0, false))
	must(app.Step(.016))
	updateStatus(cui.DialogCloseEscape, "Settings dismissed. Continue editing.")

	must(settings.Open(true).Err())
	must(app.Step(.016))
	must(settings.Open(false).Err())
	must(app.Step(.016))
	updateStatus(cui.DialogCloseRequest, "Settings closed by the workspace.")
}

func must(err error) {
	if err != nil {
		panic(err)
	}
}
