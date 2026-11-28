// Build a release draft and update its preview from applied text changes.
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
		Title: "Release draft", Width: 560, Height: 580, Native: *font != "", FontPath: *font,
	})
	must(err)
	defer app.Close()
	if !app.SupportsTextChangeCallbacks() {
		panic(cui.ErrTextChangeCallbacksUnavailable)
	}

	title := cui.Input("title").Placeholder("Release title")
	audience := cui.InputGroup("audience").Detail("Audience")
	notes := cui.Textarea("notes").TextareaLayout(&cui.TextareaLayout{Width: 420, Rows: 3})
	snippet := cui.Editor("snippet", "", "c").VisualSize(420, 112)
	summary := cui.Label("Draft is empty")
	fields := []*cui.Node{title, audience, notes, snippet}
	preview := make(map[*cui.Node]string)
	summaryText := ""

	observe := func(event cui.TextChangeNotificationV1) {
		preview[event.Node] = event.Text
		heading := preview[title]
		if heading == "" {
			heading = "Untitled release"
		}
		recipient := preview[audience]
		if recipient == "" {
			recipient = "Everyone"
		}
		words := len(strings.Fields(preview[notes]))
		summaryText = fmt.Sprintf("%s · %s · %d note words", heading, recipient, words)
		if preview[snippet] != "" {
			summaryText += " · Example included"
		}
		must(summary.SetText(summaryText))
	}
	for _, field := range fields {
		field.OnTextChange(observe)
	}
	must(app.Mount(cui.Column("release").GapUnits(2).Children(
		cui.Label("Release draft"), cui.Label("Title"), title,
		cui.Label("Audience"), audience, cui.Label("Notes"), notes,
		cui.Label("Code example"), snippet, summary,
	)))
	if *font != "" {
		must(app.Run(.016))
		return
	}

	must(app.Step(0))
	drafts := []string{"Café update", "Maintainers", "New release notes", "make build"}
	for index, field := range fields {
		bounds, err := app.Bounds(field)
		must(err)
		must(app.QueuePointer(cui.PointerDown, bounds.X+6, bounds.Y+6))
		must(app.QueuePointer(cui.PointerUp, bounds.X+6, bounds.Y+6))
		must(app.Step(.016))
		must(app.QueueText(drafts[index]))
		must(app.Step(.016))
	}
	count, err := app.Dispatch()
	must(err)
	if count != len(fields) || summaryText != "Café update · Maintainers · 3 note words · Example included" {
		panic("expected four applied draft updates and a complete summary")
	}
	must(app.Step(.016))
	if bounds, err := app.Bounds(summary); err != nil || bounds.Width <= 0 {
		panic("expected a rendered summary")
	}
	fmt.Println("Release draft preview updated")
}

func must(err error) {
	if err != nil {
		panic(err)
	}
}
