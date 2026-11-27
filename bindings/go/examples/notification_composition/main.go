// A Reports workspace. Pass -font FONT.ttf to launch its SDL window.
package main

import (
	"flag"
	"fmt"

	"github.com/mattmezza/cui/bindings/go/cui"
)

func main() {
	font := flag.String("font", "", "TrueType or OpenType font for the native window")
	flag.Parse()
	app, err := cui.New(cui.Options{
		Title: "Reports workspace", Width: 360, Height: 480,
		Native: *font != "", FontPath: *font,
	})
	must(err)
	defer app.Close()
	supported, err := app.SupportsNotificationSlots()
	must(err)
	if !supported {
		panic("This example requires a bridge with Notification slots")
	}

	status := cui.Label("No report selected")
	update := func(message string) { must(status.SetText(message)) }
	card := cui.Notification("draft", "Weekly report ready", "Your team's draft is ready for feedback.")
	pin := cui.Checkbox("pin").Text("Pin this draft").OnChange(func(event cui.Event) {
		if event.Checked {
			update("Draft pinned")
		} else {
			update("Draft unpinned")
		}
	})
	review := cui.Button("review").Text("Review").Variant(cui.Primary).OnClick(func(cui.Event) {
		update("Reviewing the weekly report")
	})
	archive := cui.Button("archive").Text("Archive").Variant(cui.Outline).OnClick(func(cui.Event) {
		update("Archived the weekly report")
		must(card.Open(false).Err())
	})
	card.Children(
		cui.NotificationSlot("draft-content", cui.NotificationSlotBody).GapPx(6).
			Children(cui.Label("Visibility · Private"), pin),
		cui.NotificationSlot("draft-actions", cui.NotificationSlotActions).GapPx(6).
			Children(review, archive),
	).Open(true)
	show := cui.Button("show").Text("Show draft").OnClick(func(cui.Event) {
		must(card.Open(true).Err())
	})
	paint, err := app.SupportsNotificationCardStyle()
	must(err)
	if paint {
		border, width := uint32(0x8a9cb4ff), uint32(2)
		surface := cui.NotificationCardStyle{
			BorderRGBA: &border, BorderWidth: &width,
			Corners: &cui.CornerRadii{TopLeft: 10, TopRight: 10, BottomLeft: 10, BottomRight: 10},
		}
		must(card.SetNotificationCardStyle(&surface))
	}
	closeStyle, err := app.SupportsNotificationCloseStyle()
	must(err)
	if closeStyle {
		hover, pressed := uint32(0x8a9cb433), uint32(0x8a9cb455)
		cursor, focus := cui.CursorPointer, cui.ButtonFocusOuterRing
		must(card.SetNotificationCloseStyle(&cui.NotificationCloseStyle{
			HoverRGBA: &hover, PressedRGBA: &pressed, Cursor: &cursor, FocusMode: &focus,
			Corners: &cui.CornerRadii{TopLeft: 5, TopRight: 5, BottomLeft: 5, BottomRight: 5},
		}))
	}
	must(app.Mount(cui.Column("reports").GapPx(12).Children(
		cui.Label("Reports workspace"), status, show, card,
	)))
	target, err := card.ShadowTarget(cui.ShadowMain)
	must(err)
	if target.Supported() {
		radii := cui.CornerRadii{TopLeft: 10, TopRight: 10, BottomLeft: 10, BottomRight: 10}
		must(card.PartShadowPreset(cui.ShadowCard, cui.ShadowMD, radii).Err())
	}
	if *font != "" {
		must(app.Run(.016))
		return
	}
	must(app.Step(.4))
	must(app.Step(.016))
	tap := func(widget *cui.Node, expected string, expectedOpen bool) {
		bounds, err := app.Bounds(widget)
		must(err)
		if bounds.Width <= 0 || bounds.Height <= 0 {
			panic("missing bounds for the report control")
		}
		x, y := bounds.X+bounds.Width/2, bounds.Y+bounds.Height/2
		must(app.QueuePointer(cui.PointerDown, x, y))
		must(app.QueuePointer(cui.PointerUp, x, y))
		must(app.Step(.016))
		_, err = app.Dispatch()
		must(err)
		actual, err := app.Text(status)
		must(err)
		open, err := app.Open(card)
		must(err)
		if actual != expected || open != expectedOpen {
			panic(fmt.Sprintf("workspace displays %q with card open = %t", actual, open))
		}
		fmt.Println(actual)
	}
	tap(pin, "Draft pinned", true)
	tap(review, "Reviewing the weekly report", true)
	tap(archive, "Archived the weekly report", false)
	must(app.Step(.4))
}

func must(err error) {
	if err != nil {
		panic(err)
	}
}
