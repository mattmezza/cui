// Headless by default. Set CUI_FONT to open the SDL notes app.
package main

import (
	"fmt"
	"os"
	"unicode/utf8"

	cui "github.com/mattmezza/cui/bindings/go/cui"
)

func main() {
	font := os.Getenv("CUI_FONT")
	app, err := cui.New(cui.Options{
		Native: font != "", FontPath: font, Title: "Notes", Width: 640, Height: 420,
	})
	must(err)
	defer app.Close()

	status := cui.Label("Start writing")
	notes := cui.Textarea("notes").OnChange(func(event cui.Event) {
		must(status.SetText(fmt.Sprintf("%d characters", utf8.RuneCountInString(event.Text))))
	})
	supported, err := app.SupportsTextareaLayout()
	must(err)
	if supported {
		notes.Detail("Write a note").TextareaLayout(&cui.TextareaLayout{
			Width: -1, MinRows: 3, MaxRows: 8, AutoGrow: true, NoIndent: true,
		})
	}
	must(app.Mount(cui.Column("root").GapPx(12).Children(
		cui.Label("Notes"), notes, cui.Label("Topic"), cui.Input("topic"), status,
	)))
	if font != "" {
		must(app.Run(1.0 / 60.0))
	} else {
		must(app.Step(1.0 / 60.0))
	}
}

func must(err error) {
	if err != nil {
		panic(err)
	}
}
