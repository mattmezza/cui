// SPDX-License-Identifier: MIT
package main

import (
	"flag"
	"fmt"
	"slices"
	"strings"

	"github.com/mattmezza/cui/bindings/go/cui"
)

type message struct {
	key             uint32
	subject, sender string
}

func main() {
	font := flag.String("font", "", "font path for a native SDL window")
	multi := flag.Bool("multi", false, "allow selecting and archiving several rows")
	customContent := flag.Bool("content", false, "show a badge inside a keyed cell")
	flag.Parse()
	app, err := cui.New(cui.Options{
		Width: 540, Height: 360, Title: "Workspace inbox",
		Native: *font != "", FontPath: *font,
	})
	must(err)
	defer app.Close()

	supported, err := app.SupportsDataTableInteractions()
	must(err)
	if !supported {
		panic(cui.ErrDataTableInteractionsUnavailable)
	}
	columnsSupported, err := app.SupportsDataTableColumns()
	must(err)
	eventsSupported, err := app.SupportsDataTableColumnEvents()
	must(err)
	if !columnsSupported {
		panic(cui.ErrDataTableColumnsUnavailable)
	}
	if !eventsSupported {
		panic(cui.ErrDataTableColumnEventsUnavailable)
	}
	rowHeadersSupported, err := app.SupportsDataTableRowHeaders()
	must(err)
	if !rowHeadersSupported {
		panic(cui.ErrDataTableRowHeadersUnavailable)
	}
	rowEventsSupported, err := app.SupportsDataTableRowHeaderEvents()
	must(err)
	if !rowEventsSupported {
		panic(cui.ErrDataTableRowHeaderEventsUnavailable)
	}
	headers := []string{"Subject", "Sender"}
	original := []message{{101, "Release notes", "Build team"}, {205, "Design review", "Morgan"},
		{73, "Weekly update", "Nico"}}
	shown := slices.Clone(original)
	rows, keys := cells(shown)
	status := cui.Label("Select a cell or sort a column.")
	layoutStatus := cui.Label("Drag a header edge to resize. Drag the header to move.")
	headerStatus := cui.Label("Choose a row number to open a message.")
	var openedRow uint32
	table := cui.DataTable("inbox").TableDataKeyed(headers, rows, keys).
		VisualSize(416, 156).SelectionMode(cui.SelectCells).
		ConfigureTableRowHeaders(true, 0).
		OnDataTableRowHeaderEvent(func(event cui.DataTableRowHeaderNotificationV1) {
			switch event.Reason {
			case cui.DataTableRowHeaderActivateV1:
				openedRow = event.RowKey
				must(headerStatus.SetText(fmt.Sprintf("Opened message %d", event.RowKey)))
			case cui.DataTableRowHeaderContextV1:
				must(headerStatus.SetText(fmt.Sprintf("Message actions for %d", event.RowKey)))
			}
		}).
		ConfigureTableColumns([]cui.DataTableColumnLayout{
			{Width: 178, Minimum: 108, Maximum: 260, Resizable: true, Movable: true},
			{Width: 142, Minimum: 100, Maximum: 200, Resizable: true, Movable: true},
		}).
		OnDataTableColumnEvent(func(event cui.DataTableColumnNotificationV1) {
			name := headers[event.Column-1]
			if event.Width != nil {
				must(layoutStatus.SetText(fmt.Sprintf("%s is %.0f points wide", name, event.Width.Width)))
			} else if event.Move != nil {
				must(layoutStatus.SetText(fmt.Sprintf("%s moved to column %d", name, event.Move.Index+1)))
			}
		})
	subjectArt := cui.Label(original[1].subject)
	if *customContent {
		available, err := app.SupportsDataTableContent()
		must(err)
		if !available {
			panic(cui.ErrDataTableContentUnavailable)
		}
		table.Children(
			cui.DataTableContent("review-subject", 205, 0).GapPx(6).Children(cui.Badge("New"), subjectArt),
			cui.DataTableContent("sender-heading", 0, 1).Children(cui.Label("From")),
		)
	}
	table.OnDataTableInteraction(func(event cui.DataTableInteractionNotificationV1) {
		switch {
		case event.Sort != nil:
			change := event.Sort
			ordered := slices.Clone(original)
			if change.Direction != cui.DataTableSortDefaultV1 {
				slices.SortStableFunc(ordered, func(a, b message) int {
					if change.Direction == cui.DataTableSortDescendingV1 {
						a, b = b, a
					}
					if change.Column == 1 {
						return strings.Compare(a.subject, b.subject)
					}
					return strings.Compare(a.sender, b.sender)
				})
			}
			shown = ordered
			rows, keys := cells(shown)
			must(table.SetTableKeyed(headers, rows, keys))
			must(status.SetText("Sorted by " + headers[change.Column-1]))
		case event.Selection != nil:
			must(status.SetText(fmt.Sprintf("Selected message %d", event.Selection.RowKey)))
		case event.Activation != nil:
			must(status.SetText(fmt.Sprintf("Opened message %d", event.Activation.RowKey)))
		case event.Context != nil:
			target := event.Context
			if target.Area == cui.DataTableContextColumnHeaderV1 {
				must(status.SetText("Column actions for " + headers[target.Column-1]))
			} else {
				must(status.SetText(fmt.Sprintf("Message actions for %d", target.RowKey)))
			}
		}
	})
	content := cui.Column("content").GapUnits(2).Children(cui.Label("Inbox"), table, status, layoutStatus, headerStatus)
	archive := cui.Button("archive").Text("Archive selected").Disabled(true)
	if *multi {
		stateCap, err := app.SupportsDataTableMultiSelection()
		must(err)
		if !stateCap {
			panic(cui.ErrDataTableMultiSelectionUnavailable)
		}
		eventCap, err := app.SupportsDataTableSelectionSetEvents()
		must(err)
		if !eventCap {
			panic(cui.ErrDataTableSelectionSetEventsUnavailable)
		}
		table.SelectionMode(cui.SelectRows).ConfigureTableMultiSelection(32).
			OnDataTableSelectionSet(func(event cui.DataTableSelectionSetNotificationV1) {
				archive.Disabled(len(event.Value) == 0)
				must(status.SetText(fmt.Sprintf("%d messages selected", len(event.Value))))
			})
		archive.OnClick(func(cui.Event) {
			set, err := table.DataTableSelectionSet()
			must(err)
			if len(set) == 0 {
				return
			}
			selected := make(map[uint32]bool, len(set))
			for _, pair := range set {
				selected[pair.RowKey] = true
			}
			archived := func(row message) bool { return selected[row.key] }
			original = slices.DeleteFunc(original, archived)
			shown = slices.DeleteFunc(shown, archived)
			rows, keys := cells(shown)
			must(table.SetTableKeyed(headers, rows, keys))
			archive.Disabled(true)
			must(status.SetText(fmt.Sprintf("Archived %d messages", len(selected))))
		})
		content.Children(archive)
	}
	must(app.Mount(cui.RootView("root").RootPadding(16).Children(content)))
	if *font != "" {
		must(app.Run(.016))
		return
	}
	must(app.Step(.016))
	header, err := app.DataTableHeaderBounds(table, 0)
	must(err)
	edge, y := header.X+header.Width-6, header.Y+header.Height/2
	must(app.QueuePointer(cui.PointerDown, edge, y))
	must(app.QueuePointer(cui.PointerMove, edge+16, y))
	must(app.QueuePointer(cui.PointerUp, edge+16, y))
	must(app.Step(.016))
	_, err = app.Dispatch()
	must(err)
	x := header.X + header.Width/2
	must(app.QueuePointer(cui.PointerDown, x, y))
	must(app.QueuePointer(cui.PointerUp, x, y))
	must(app.QueueKey(cui.KeyDown, cui.Right, cui.ModCtrl, false))
	must(app.Step(.016))
	_, err = app.Dispatch()
	must(err)
	must(app.Step(.016))
	subject, err := app.DataTableCell(table, 0, 0)
	must(err)
	layout, err := table.TableColumnLayout(0)
	must(err)
	if subject != "Design review" || layout.Layout.Width != 194 || layout.DisplayIndex != 1 {
		panic("the sorted inbox did not preserve its column width and display position")
	}
	if *customContent {
		subjectBounds, err := app.Bounds(subjectArt)
		must(err)
		cell, err := app.DataTableCellBounds(table, 0, 0)
		must(err)
		if subjectBounds.X < cell.X || subjectBounds.X >= cell.X+cell.Width ||
			subjectBounds.Y < cell.Y || subjectBounds.Y+subjectBounds.Height > cell.Y+cell.Height {
			panic("the custom subject did not follow its row and column")
		}
	}
	fmt.Printf("Sorted inbox by subject: %s. Subject width %.0f, display position %d.\n",
		subject, layout.Layout.Width, layout.DisplayIndex+1)
	if !*multi {
		row, err := table.TableRowHeaderBounds(205)
		must(err)
		click(app, row)
		must(app.Step(.016))
		_, err = app.Dispatch()
		must(err)
		if openedRow != 205 {
			panic("row header did not open the message by stable key")
		}
		fmt.Println("Opened message 205 from its row header.")
	}
	if *multi {
		row, err := table.TableRowHeaderBounds(205)
		must(err)
		click(app, row)
		must(app.QueueKey(cui.KeyDown, cui.Down, cui.ModShift, false))
		must(app.Step(.016))
		_, err = app.Dispatch()
		must(err)
		set, err := table.DataTableSelectionSet()
		must(err)
		if len(set) != 2 {
			panic("the inbox did not select two rows")
		}
		must(app.Step(.016))
		button, err := app.Bounds(archive)
		must(err)
		click(app, button)
		must(app.Step(.016))
		_, err = app.Dispatch()
		must(err)
		subject, err := app.DataTableCell(table, 0, 0)
		must(err)
		set, err = table.DataTableSelectionSet()
		must(err)
		if subject != "Weekly update" || len(set) != 0 {
			panic("the inbox did not archive and clear the selected rows")
		}
		fmt.Println("Archived both selected messages and kept the remaining row.")
	}
}

func click(app *cui.App, rect cui.Rect) {
	x, y := rect.X+rect.Width/2, rect.Y+rect.Height/2
	must(app.QueuePointer(cui.PointerDown, x, y))
	must(app.QueuePointer(cui.PointerUp, x, y))
}

func cells(messages []message) ([][]string, []uint32) {
	rows := make([][]string, len(messages))
	keys := make([]uint32, len(messages))
	for i, message := range messages {
		rows[i] = []string{message.subject, message.sender}
		keys[i] = message.key
	}
	return rows, keys
}

func must(err error) {
	if err != nil {
		panic(err)
	}
}
