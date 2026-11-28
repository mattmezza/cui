// SPDX-License-Identifier: MIT
package cui

import (
	"errors"
	"math"
	"os"
	"slices"
	"testing"
)

func editableDataTableColumns() []DataTableColumnLayout {
	return []DataTableColumnLayout{
		{Width: 104, Minimum: 80, Maximum: 150, Resizable: true, Movable: true},
		{Width: 112, Movable: true},
	}
}

func resizeDataTableColumn(t *testing.T, a *App, table *Node, deltas ...float32) {
	t.Helper()
	header, err := a.DataTableHeaderBounds(table, 0)
	check(t, err)
	x, y := header.X+header.Width-6, header.Y+header.Height/2
	check(t, a.QueuePointer(PointerDown, x, y))
	for _, dx := range deltas {
		check(t, a.QueuePointer(PointerMove, x+dx, y))
	}
	check(t, a.QueuePointer(PointerUp, x+deltas[len(deltas)-1], y))
}

func TestDataTableColumnGeometry(t *testing.T) {
	a := app(t)
	layoutSupported, err := a.SupportsDataTableColumns()
	check(t, err)
	eventsSupported, err := a.SupportsDataTableColumnEvents()
	check(t, err)
	categories, err := a.InteractionNotificationCategoriesV1()
	check(t, err)
	if !layoutSupported || !eventsSupported || !slices.Contains(categories, InteractionDataTableColumnV1) {
		t.Fatalf("incomplete geometry support: layout=%t events=%t categories=%v", layoutSupported, eventsSupported, categories)
	}
	var seen []DataTableColumnNotificationV1
	var sorts int
	columns := editableDataTableColumns()
	table := interactionTable().ConfigureTableColumns(columns).
		OnDataTableColumnEvent(func(event DataTableColumnNotificationV1) { seen = append(seen, event) }).
		OnDataTableInteraction(func(event DataTableInteractionNotificationV1) {
			if event.Sort != nil {
				sorts++
			}
		})
	columns[0].Width = 99
	check(t, a.Mount(Column("root").Children(table)))
	layout, err := table.TableColumnLayout(0)
	check(t, err)
	if layout.Layout != editableDataTableColumns()[0] || layout.DisplayIndex != 0 {
		t.Fatalf("uncopied layout: %+v", layout)
	}
	bad := editableDataTableColumns()
	bad[0].Maximum = float32(math.NaN())
	if table.SetDataTableColumns(bad) == nil {
		t.Fatal("accepted a nonfinite maximum")
	}
	check(t, a.Step(.016))
	resizeDataTableColumn(t, a, table, 10, 100)
	check(t, a.Step(.016))
	if len(seen) != 0 {
		t.Fatal("column handler ran inside Step")
	}
	count, err := a.Dispatch()
	check(t, err)
	if count != 2 || len(seen) != 2 {
		t.Fatalf("received %d dispatches and %d width events", count, len(seen))
	}
	for i, want := range []DataTableColumnWidthV1{{104, 114}, {114, 150}} {
		event := seen[i]
		if event.Node != table || event.Handle == (Handle{}) || event.Frame != seen[0].Frame ||
			event.Column != 1 || event.Source != ActivationSourcePointerV1 ||
			event.EventIndex == nil || *event.EventIndex != uint32(i+1) ||
			event.Width == nil || *event.Width != want || event.Move != nil {
			t.Fatalf("width transition %d: %+v", i, event)
		}
	}
	header, err := a.DataTableHeaderBounds(table, 0)
	check(t, err)
	pressInteractionTable(t, a, header, PointerPrimary)
	check(t, a.QueueKey(KeyDown, Right, ModCtrl, false))
	check(t, a.Step(.016))
	_, err = a.Dispatch()
	check(t, err)
	if len(seen) != 3 || sorts != 1 {
		t.Fatalf("column events=%d sort events=%d", len(seen), sorts)
	}
	move := seen[2]
	if move.Move == nil || *move.Move != (DataTableColumnMoveV1{0, 1}) || move.Width != nil ||
		move.Column != 1 || move.Source != ActivationSourceKeyboardV1 || move.EventIndex == nil || *move.EventIndex != 2 {
		t.Fatalf("move transition: %+v", move)
	}
	check(t, table.SetTableKeyed([]string{"Subject", "State"},
		[][]string{{"Guide", "Ready"}, {"Notes", "Draft"}}, []uint32{math.MaxUint32, 11}))
	layout, err = table.TableColumnLayout(0)
	check(t, err)
	if layout.Layout.Width != 150 || layout.DisplayIndex != 1 {
		t.Fatalf("keyed refresh reset geometry: %+v", layout)
	}
	check(t, table.SetDataTableColumnEventHandler(nil))
	check(t, a.Step(.016))
	resizeDataTableColumn(t, a, table, -30)
	check(t, a.Step(.016))
	event, ok, err := a.PollInteractionNotificationV1()
	check(t, err)
	if !ok || event.DataTableColumn == nil || event.DataTableColumn.Width == nil || event.DataTableColumn.Width.Width != 120 {
		t.Fatalf("manual column event: %+v", event)
	}
	check(t, table.SetTable([]string{"Subject", "State"}, [][]string{{"Guide", "Ready"}}))
	layout, err = table.TableColumnLayout(0)
	check(t, err)
	if layout != (DataTableColumnState{Layout: DataTableColumnLayout{Width: 100, Minimum: 20}}) {
		t.Fatalf("positional matrix did not restore default geometry: %+v", layout)
	}
	check(t, table.SetDataTableColumns(editableDataTableColumns()))
	check(t, table.SetDataTableColumns(nil))
	layout, err = table.TableColumnLayout(0)
	check(t, err)
	if layout.Layout.Width != 100 || move.Move.Index != 1 {
		t.Fatalf("reset altered a copied event or failed to restore width: %+v", layout)
	}
}

func TestDataTableContent(t *testing.T) {
	a := app(t)
	supported, err := a.SupportsDataTableContent()
	check(t, err)
	if !supported {
		t.Fatal("DataTable content unavailable")
	}
	for _, children := range [][]*Node{
		{Label("ordinary")},
		{DataTableContent("absent", 999, 0)},
		{DataTableContent("outside", 0, 2)},
		{DataTableContent("first", 0, 0), DataTableContent("duplicate", 0, 0)},
		{DataTableContent("active", 0, 0).Children(Row("inner").Children(Button("open")))},
	} {
		if err := a.Mount(Column("invalid").Children(interactionTable().Children(children...))); err == nil {
			t.Fatal("mounted invalid DataTable content")
		}
	}

	subject := Label("Guide")
	heading := Label("Stage")
	slot := DataTableContent("guide", math.MaxUint32, 0).Children(Badge("New"), subject)
	table := interactionTable().ConfigureTableColumns(editableDataTableColumns()).Children(
		slot, DataTableContent("status", 0, 1).Children(heading))
	check(t, a.Mount(Column("root").Children(table)))
	check(t, a.Step(.016))
	before, err := a.Bounds(subject)
	check(t, err)
	header, err := a.DataTableHeaderBounds(table, 0)
	check(t, err)
	pressInteractionTable(t, a, header, PointerPrimary)
	check(t, a.QueueKey(KeyDown, Right, ModCtrl, false))
	check(t, a.Step(.016))
	check(t, table.SetTableKeyed([]string{"Subject", "Status"},
		[][]string{{"Guide", "Ready"}, {"Notes", "Draft"}}, []uint32{math.MaxUint32, 11}))
	check(t, a.Step(.016))
	cell, err := a.DataTableCellBounds(table, 0, 0)
	check(t, err)
	after, err := a.Bounds(subject)
	check(t, err)
	if after.X <= before.X || after.Y >= before.Y || after.X < cell.X || after.Y < cell.Y {
		t.Fatalf("slot did not follow its row and column: before=%+v after=%+v cell=%+v", before, after, cell)
	}
	afterHeading, err := a.Bounds(heading)
	check(t, err)
	status, err := a.DataTableHeaderBounds(table, 1)
	check(t, err)
	if afterHeading.X < status.X || afterHeading.X+afterHeading.Width > status.X+status.Width {
		t.Fatalf("heading left its source column: label=%+v header=%+v", afterHeading, status)
	}
	check(t, slot.Remove())
	if _, err := a.Bounds(subject); err == nil {
		t.Fatal("removing the slot left its child attached")
	}
}

func TestDataTableLoading(t *testing.T) {
	a := app(t)
	supported, err := a.SupportsDataTableLoading()
	check(t, err)
	if !supported {
		t.Fatal("loading unavailable")
	}
	table := interactionTable().TableLoading(true).LoadMore(16)
	check(t, a.Mount(Column("root").Children(table)))
	check(t, a.Step(.016))
	if _, err := a.DataTableCellBounds(table, 0, 0); err == nil {
		t.Fatal("busy table still submitted body rows")
	}
	_, pending, err := table.PollLoadMore()
	check(t, err)
	if pending {
		t.Fatal("busy table requested another page")
	}
	check(t, table.SetTableKeyed([]string{"Subject", "Status"}, [][]string{{"Ready", "Now"}}, []uint32{11}))
	check(t, a.Step(.016))
	if _, err := a.DataTableCellBounds(table, 0, 0); err == nil {
		t.Fatal("keyed replacement cleared the busy state")
	}
	check(t, table.SetDataTableLoading(false))
	check(t, a.Step(.016))
	_, err = a.DataTableCellBounds(table, 0, 0)
	check(t, err)
	page, pending, err := table.PollLoadMore()
	check(t, err)
	if !pending || page.LastRowKey != 11 {
		t.Fatalf("paging did not resume for the new matrix: %+v", page)
	}
}

func TestDataTableColumnPinning(t *testing.T) {
	a := app(t)
	supported, err := a.SupportsDataTableColumnPinning()
	check(t, err)
	if !supported {
		t.Fatal("pinning unavailable")
	}
	table := interactionTable().VisualSize(168, 160).PinTableColumns(1)
	check(t, a.Mount(Column("root").Children(table)))
	check(t, a.Step(.016))
	count, err := table.TablePinnedColumnCount()
	check(t, err)
	if count != 1 {
		t.Fatalf("applied count %d", count)
	}
	fixed, err := a.DataTableCellBounds(table, 0, 0)
	check(t, err)
	moving, err := a.DataTableCellBounds(table, 0, 1)
	check(t, err)
	check(t, a.QueueScroll(moving.X+8, moving.Y+8, -1, 0))
	check(t, a.Step(.016))
	stayed, err := a.DataTableCellBounds(table, 0, 0)
	check(t, err)
	shifted, err := a.DataTableCellBounds(table, 0, 1)
	check(t, err)
	if stayed != fixed || shifted.X >= moving.X {
		t.Fatalf("scroll moved fixed=%+v, scrolling=%+v", stayed, shifted)
	}
	if table.SetDataTablePinnedColumnCount(3) == nil {
		t.Fatal("accepted a count greater than the matrix width")
	}
	headers := []string{"Subject", "Status"}
	rows := [][]string{{"Guide", "Ready"}}
	check(t, table.SetTableKeyed(headers, rows, []uint32{math.MaxUint32}))
	check(t, table.SetDataTableColumns(nil))
	count, err = table.TablePinnedColumnCount()
	check(t, err)
	if count != 1 {
		t.Fatal("keyed replacement or layout reset lost pin count")
	}
	check(t, table.SetTable(headers, rows))
	count, err = table.TablePinnedColumnCount()
	check(t, err)
	if count != 0 {
		t.Fatal("positional replacement retained the pin count")
	}
	check(t, a.Step(.016))
	_, present, err := a.PollInteractionNotificationV1()
	check(t, err)
	if present {
		t.Fatal("pinning emitted a notification")
	}
}

func TestDataTableColumnProvider(t *testing.T) {
	mode := os.Getenv("CUI_DATA_TABLE_INTERACTION_FIXTURE")
	if mode == "" {
		t.Skip("requires the optional-provider fixture")
	}
	a := app(t)
	layout, err := a.SupportsDataTableColumns()
	check(t, err)
	capture, err := a.SupportsDataTableColumnEvents()
	check(t, err)
	if !layout || capture != (mode != "no-category") {
		t.Fatalf("capability independence: layout=%t capture=%t", layout, capture)
	}
	if mode == "no-category" {
		table := interactionTable().ConfigureTableColumns(editableDataTableColumns())
		check(t, a.Mount(Column("root").Children(table)))
		if err := table.SetDataTableColumnEventCapture(true); !errors.Is(err, ErrDataTableColumnEventsUnavailable) {
			t.Fatalf("expected unavailable capture: %v", err)
		}
		check(t, a.Step(.016))
		resizeDataTableColumn(t, a, table, 10)
		check(t, a.Step(.016))
		layout, err := table.TableColumnLayout(0)
		check(t, err)
		if layout.Layout.Width != 114 {
			t.Fatalf("resizing depends on capture: %+v", layout)
		}
		return
	}
	event, ok, err := a.PollInteractionNotificationV1()
	if mode == "geometry-nan" {
		if err == nil || ok || err.Error() != "invalid DataTable column change" {
			t.Fatalf("malformed width should fail: %+v, %t, %v", event, ok, err)
		}
		return
	}
	check(t, err)
	if !ok || event.DataTableColumn == nil || event.DataTableColumn.Move == nil ||
		*event.DataTableColumn.Move != (DataTableColumnMoveV1{0, 15}) ||
		event.DataTableColumn.Column != 16 || event.DataTableColumn.Node != nil ||
		event.DataTableColumn.EventIndex == nil || *event.DataTableColumn.EventIndex != 0 ||
		event.DataTableColumn.Source != ActivationSourceUnknownV1 {
		t.Fatalf("unexpected copied geometry: %+v", event.DataTableColumn)
	}
}
