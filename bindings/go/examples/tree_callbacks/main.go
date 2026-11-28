// Open a document preview from a Tree using pointer or keyboard input.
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
		Title: "Project documents", Width: 600, Height: 420, Native: *font != "", FontPath: *font,
	})
	must(err)
	defer app.Close()
	supported, err := app.SupportsTreeChangeNotifications()
	must(err)
	if !supported {
		panic(cui.ErrTreeChangeNotificationsUnavailable)
	}
	supported, err = app.SupportsTreeRowActivation()
	must(err)
	if !supported {
		panic(cui.ErrTreeRowActivationUnavailable)
	}

	folder := cui.Item("documents", "Documents").Checked(true)
	notes := cui.Item("notes", "Release notes").Depth(1)
	roadmap := cui.Item("roadmap", "Roadmap").Depth(1)
	type document struct{ title, description string }
	files := map[*cui.Node]document{
		notes:   {"Release notes", "The latest build adds responsive navigation."},
		roadmap: {"Roadmap", "Next up are keyboard and accessibility checks."},
	}
	selection := cui.Label("Selected: Documents")
	title := cui.Label("Document preview")
	body := cui.Label("Choose a file and press Enter or click to open it.")
	var opened *cui.Node
	listing := cui.Tree("files").Children(folder, notes, roadmap).Selected(folder).
		OnTreeChange(func(event cui.TreeChangeNotificationV1) {
			if change := event.Expansion; change != nil {
				if change.Expanded {
					must(selection.SetText("Documents expanded"))
				} else {
					must(selection.SetText("Documents collapsed"))
				}
			} else if change := event.Selection; change != nil {
				name := "Documents"
				if selected, ok := files[change.SelectedNode]; ok {
					name = selected.title
				}
				must(selection.SetText("Selected: " + name))
			}
		}).OnTreeActivate(func(event cui.TreeActivationNotificationV1) {
		if document, ok := files[event.Node]; ok {
			opened = event.Node
			must(title.SetText(document.title))
			must(body.SetText(document.description))
			fmt.Println("Opened " + document.title)
		}
	})
	must(app.Mount(cui.Column("workspace").GapUnits(3).
		Children(cui.Label("Project documents"), listing, selection, title, body)))
	if *font != "" {
		must(app.Run(.016))
		return
	}

	must(app.Step(.016))
	press(app, cui.Tab)
	press(app, cui.Down)
	if count, err := app.Dispatch(); err != nil || count != 1 || opened != nil {
		panic(fmt.Sprintf("expected selection without opening the document: %d, %v", count, err))
	}
	press(app, cui.Enter)
	if count, err := app.Dispatch(); err != nil || count != 1 || opened != notes {
		panic(fmt.Sprintf("expected Release notes to open: %d, %v", count, err))
	}
}

func press(app *cui.App, key cui.Key) {
	must(app.QueueKey(cui.KeyDown, key, 0, false))
	must(app.QueueKey(cui.KeyUp, key, 0, false))
	must(app.Step(.016))
}

func must(err error) {
	if err != nil {
		panic(err)
	}
}
