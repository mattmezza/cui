// An upload workspace with file actions. Pass -font to launch it natively.
package main

import (
	"flag"
	"fmt"
	"slices"

	"github.com/mattmezza/cui/bindings/go/cui"
)

func main() {
	font := flag.String("font", "", "run a native window with this TTF or OTF font")
	flag.Parse()
	app, err := cui.New(cui.Options{Title: "Upload workspace", Width: 480, Height: 300,
		Native: *font != "", FontPath: *font})
	must(err)
	defer app.Close()
	supported, err := app.SupportsAttachmentActions()
	must(err)
	if !supported {
		panic(cui.ErrAttachmentActionsUnavailable)
	}

	status := cui.Label("Select a file action")
	var observed []cui.AttachmentActions
	file := cui.Attachment("report", "Report.pdf", "Upload failed").VisualSize(280, 0).
		AttachmentStatus(cui.AttachmentFailed).AttachmentActions(cui.AttachmentAllActions).
		OnAttachmentAction(func(event cui.AttachmentActionNotificationV1) {
			must(applyFileAction(event.Node, status, event.Action))
			message, err := app.Text(status)
			must(err)
			fmt.Println(message)
			if *font == "" {
				observed = append(observed, event.Action)
			}
		})
	must(app.Mount(cui.Column("review").GapUnits(3).Children(cui.Label("Upload workspace"), file, status)))
	if *font != "" {
		must(app.Run(.016))
		return
	}

	must(app.Step(.016))
	must(app.Step(.016))
	// Queue all three activations before dispatch. Retry then changes the
	// visible controls, while the already accepted Remove remains queued.
	for range 3 {
		for _, key := range []cui.Key{cui.Tab, cui.Enter} {
			must(app.QueueKey(cui.KeyDown, key, 0, false))
			must(app.QueueKey(cui.KeyUp, key, 0, false))
			must(app.Step(.016))
		}
	}
	count, err := app.Dispatch()
	must(err)
	text, err := app.Text(status)
	must(err)
	expected := []cui.AttachmentActions{cui.AttachmentOpen, cui.AttachmentRetry, cui.AttachmentRemove}
	if count != len(expected) || !slices.Equal(observed, expected) || text != "Removed Report.pdf from the review" {
		panic(fmt.Sprintf("unexpected file actions %v (%d events): %s", observed, count, text))
	}
}

func applyFileAction(file, status *cui.Node, action cui.AttachmentActions) error {
	switch action {
	case cui.AttachmentOpen:
		return status.SetText("Preview requested for Report.pdf")
	case cui.AttachmentRemove:
		if err := file.Remove(); err != nil {
			return err
		}
		return status.SetText("Removed Report.pdf from the review")
	case cui.AttachmentRetry:
		if err := file.AttachmentStatus(cui.AttachmentUploading).Value(0).Detail("Retry queued").Err(); err != nil {
			return err
		}
		return status.SetText("Upload retry requested")
	}
	return nil
}

func must(err error) {
	if err != nil {
		panic(err)
	}
}
