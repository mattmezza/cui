// Run a Reports workspace whose status responds to named actions and completed closes.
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
		Title: "Reports", Width: 560, Height: 360, Native: *font != "", FontPath: *font,
	})
	must(err)
	defer app.Close()

	status := cui.Label("Quarterly report · Draft")
	var actionCount int
	var actionFrame uint64
	review := cui.Dialog("publish", "Publish quarterly report?", "The report will be visible to your team.").
		DialogOptions(&cui.DialogOptions{Centered: true}).
		OnCloseNotification(func(event cui.DialogCompletedCloseNotificationV1) {
			message := "Quarterly report · Draft kept"
			switch event.Result {
			case cui.SurfaceAccepted:
				message = "Quarterly report · Published"
			case cui.SurfaceClosed:
				message = "Quarterly report · Review closed"
			}
			must(status.SetText(message))
		})
	publish := cui.Button("publish-now").Text("Publish").Variant(cui.Primary).
		DialogAction(cui.DialogActionConfirm).
		OnDialogAction(func(event cui.DialogActionNotificationV1) {
			actionCount++
			actionFrame = event.Frame
		})
	cancel := cui.Button("keep-draft").Text("Keep draft").DialogAction(cui.DialogActionCancel)
	review.Children(cui.DialogSlot("actions", cui.DialogFooter).Children(cancel, publish))
	open := cui.Button("review").Text("Review and publish").OnClick(func(cui.Event) {
		must(review.Open(true).Err())
	})
	must(app.Mount(cui.Column("reports").GapUnits(3).Children(cui.Label("Reports workspace"), status, open, review)))

	if *font != "" {
		must(app.Run(.016))
		return
	}

	must(app.Step(.016))
	click(app, open)
	must(app.Step(.016))
	click(app, publish)
	text, err := app.Text(status)
	must(err)
	if actionCount != 1 || actionFrame == 0 || text != "Quarterly report · Published" {
		panic("expected one named action and a published report")
	}
	fmt.Printf("Publish selected in frame %d\n", actionFrame)
	fmt.Println(text)
}

func click(app *cui.App, button *cui.Node) {
	bounds, err := app.Bounds(button)
	must(err)
	x, y := bounds.X+bounds.Width/2, bounds.Y+bounds.Height/2
	must(app.QueuePointer(cui.PointerDown, x, y))
	must(app.QueuePointer(cui.PointerUp, x, y))
	must(app.Step(.016))
	_, err = app.Dispatch()
	must(err)
}

func must(err error) {
	if err != nil {
		panic(err)
	}
}
