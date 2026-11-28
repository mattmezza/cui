// SPDX-License-Identifier: MIT
package cui

import (
	"errors"
	"math"
	"os"
	"slices"
	"testing"
)

func TestDataTableRowHeaders(t *testing.T) {
	a := app(t)
	layout, err := a.SupportsDataTableRowHeaders()
	check(t, err)
	events, err := a.SupportsDataTableRowHeaderEvents()
	check(t, err)
	if !layout || !events {
		t.Fatal("provider lacks row headers")
	}
	categories, err := a.InteractionNotificationCategoriesV1()
	check(t, err)
	if !slices.Contains(categories, InteractionDataTableRowHeaderV1) {
		t.Fatal("row-header category missing")
	}
	root := Column("missing").Children(DataTable("empty").ConfigureTableRowHeaders(true, 0))
	if err := a.Mount(root); err == nil {
		t.Fatal("mounted row headers without a matrix")
	}

	const first, last = 11, math.MaxUint32
	table := interactionTable().ConfigureTableRowHeaders(true, 64)
	check(t, a.Mount(Column("root").Children(table)))
	for _, width := range []float32{15, 257, float32(math.NaN())} {
		if table.SetDataTableRowHeaders(true, width) == nil {
			t.Fatalf("accepted width %v", width)
		}
	}
	check(t, a.Step(.016))
	header, err := table.TableRowHeaderBounds(last)
	check(t, err)
	if header.Width != 64 {
		t.Fatalf("header bounds: %+v", header)
	}
	pressInteractionTable(t, a, header, PointerPrimary)
	check(t, a.Step(.016))
	_, present, err := a.PollInteractionNotificationV1()
	check(t, err)
	if present {
		t.Fatal("capture was active by default")
	}

	cell, err := a.DataTableCellBounds(table, 0, 1)
	check(t, err)
	pressInteractionTable(t, a, cell, PointerPrimary)
	check(t, a.Step(.016))
	selection, present, err := a.PollInteractionNotificationV1()
	check(t, err)
	if !present || selection.Value == nil || selection.Value.Table == nil {
		t.Fatal("missing ordinary table selection")
	}
	before, err := a.DataTableState(table)
	check(t, err)
	if before.Row != first || before.Column != 2 {
		t.Fatalf("setup selected unexpected cell: %+v", before)
	}
	var seen []DataTableRowHeaderNotificationV1
	check(t, table.SetDataTableRowHeaderEventHandler(func(notice DataTableRowHeaderNotificationV1) {
		seen = append(seen, notice)
	}))
	other, err := table.TableRowHeaderBounds(first)
	check(t, err)
	pressInteractionTable(t, a, other, PointerSecondary)
	pressInteractionTable(t, a, header, PointerPrimary)
	pressInteractionTable(t, a, header, PointerPrimary)
	check(t, a.QueueKey(KeyDown, Enter, 0, false))
	check(t, a.Step(.016))
	if len(seen) != 0 {
		t.Fatal("Step invoked the retained handler")
	}
	n, err := a.Dispatch()
	check(t, err)
	if n != 4 || len(seen) != 4 {
		t.Fatalf("dispatch delivered %d, snapshots %+v", n, seen)
	}
	indices := []uint32{0, 3, 5, 6}
	for i, notice := range seen {
		key, reason, source := uint32(last), DataTableRowHeaderActivateV1, ActivationSourcePointerV1
		if i == 0 {
			key, reason = first, DataTableRowHeaderContextV1
		}
		if i == 3 {
			source = ActivationSourceKeyboardV1
		}
		if notice.Node != table || notice.Frame == 0 || notice.Frame != seen[0].Frame ||
			notice.RowKey != key || notice.Reason != reason || notice.Source != source ||
			notice.EventIndex == nil || *notice.EventIndex != indices[i] {
			t.Fatalf("event %d: %+v", i, notice)
		}
	}
	after, err := a.DataTableState(table)
	check(t, err)
	if before != after {
		t.Fatalf("row headers changed cell selection from %+v to %+v", before, after)
	}
	n, err = a.Dispatch()
	check(t, err)
	if n != 0 {
		t.Fatal("dispatch replayed a row-header event")
	}

	check(t, table.SetTableKeyed([]string{"Subject", "Status"},
		[][]string{{"Guide", "Ready"}, {"Notes", "Draft"}}, []uint32{last, first}))
	check(t, a.Step(.016))
	moved, err := table.TableRowHeaderBounds(last)
	check(t, err)
	if moved.Width != 64 || moved.Y >= header.Y {
		t.Fatalf("keyed replacement lost geometry: %+v -> %+v", header, moved)
	}
	pressInteractionTable(t, a, moved, PointerPrimary)
	check(t, a.Step(.016))
	check(t, table.SetDataTableRowHeaderEventHandler(nil))
	check(t, table.SetDataTableRowHeaderEventCapture(false))
	item, present, err := a.PollInteractionNotificationV1()
	check(t, err)
	if !present || item.DataTableRowHeader == nil || item.DataTableRowHeader.RowKey != last ||
		item.DataTableRowHeader.Reason != DataTableRowHeaderActivateV1 || len(seen) != 4 {
		t.Fatalf("disable lost or dispatched an already queued record: %+v", item)
	}
	pressInteractionTable(t, a, moved, PointerPrimary)
	check(t, a.Step(.016))
	_, present, err = a.PollInteractionNotificationV1()
	check(t, err)
	if present {
		t.Fatal("disabled capture queued a new record")
	}
	check(t, table.SetDataTableRowHeaders(false, 0))
	check(t, a.Step(.016))
	if _, err := table.TableRowHeaderBounds(last); err == nil {
		t.Fatal("reported bounds for a hidden row header")
	}
	check(t, a.Close())
	if seen[0].RowKey != first || *seen[3].EventIndex != 6 {
		t.Fatal("snapshot changed after app destruction")
	}
}

func TestDataTableRowHeaderProvider(t *testing.T) {
	mode := os.Getenv("CUI_DATA_TABLE_INTERACTION_FIXTURE")
	if mode == "" {
		t.Skip("requires the row-header fixture")
	}
	a := app(t)
	layout, err := a.SupportsDataTableRowHeaders()
	check(t, err)
	capture, err := a.SupportsDataTableRowHeaderEvents()
	check(t, err)
	if mode == "row-header-legacy" || mode == "no-category" {
		legacy := mode == "row-header-legacy"
		if layout == legacy || capture {
			t.Fatalf("%s capabilities: layout=%t capture=%t", mode, layout, capture)
		}
		if legacy {
			supported, err := a.SupportsDataTableColumnPinning()
			check(t, err)
			if supported {
				t.Fatal("older provider advertised column pinning")
			}
			supported, err = a.SupportsDataTableContent()
			check(t, err)
			if supported {
				t.Fatal("older provider advertised passive content slots")
			}
			custom := interactionTable().Children(DataTableContent("heading", 0, 0))
			if err := a.Mount(Column("custom").Children(custom)); !errors.Is(err, ErrDataTableContentUnavailable) {
				t.Fatalf("older provider accepted content slots: %v", err)
			}
			supported, err = a.SupportsDataTableLoading()
			check(t, err)
			if supported {
				t.Fatal("older provider advertised the busy state")
			}
		}
		table := interactionTable().ConfigureTableRowHeaders(true, 0)
		root := Column("root").Children(table)
		if legacy {
			if err := a.Mount(root); !errors.Is(err, ErrDataTableRowHeadersUnavailable) {
				t.Fatalf("legacy mount: %v", err)
			}
			check(t, table.SetDataTableRowHeaders(false, 0))
		}
		check(t, a.Mount(root))
		check(t, a.Step(.016))
		if err := table.SetDataTableRowHeaderEventCapture(true); !errors.Is(err, ErrDataTableRowHeaderEventsUnavailable) {
			t.Fatalf("capture without its category: %v", err)
		}
		if !legacy {
			_, err := table.TableRowHeaderBounds(11)
			check(t, err)
			return
		}
		if err := table.SetDataTablePinnedColumnCount(1); !errors.Is(err, ErrDataTableColumnPinningUnavailable) {
			t.Fatalf("older provider accepted pinning: %v", err)
		}
		check(t, table.SetDataTablePinnedColumnCount(0))
		if err := table.SetDataTableLoading(true); !errors.Is(err, ErrDataTableLoadingUnavailable) {
			t.Fatalf("older provider accepted loading: %v", err)
		}
		check(t, table.SetDataTableLoading(false))
		cell, err := a.DataTableCellBounds(table, 0, 0)
		check(t, err)
		pressInteractionTable(t, a, cell, PointerPrimary)
		check(t, a.Step(.016))
		item, present, err := a.PollInteractionNotificationV1()
		check(t, err)
		if !present || item.Value == nil || item.Value.Table == nil {
			t.Fatal("ordinary selection failed on the older provider")
		}
		return
	}
	if !layout || !capture {
		t.Fatal("fixture did not advertise row headers")
	}
	item, present, err := a.PollInteractionNotificationV1()
	reason, source := DataTableRowHeaderContextV1, ActivationSourcePointerV1
	switch mode {
	case "row-header-context":
	case "row-header-accessibility":
		reason, source = DataTableRowHeaderActivateV1, ActivationSourceAccessibilityV1
	default:
		if err == nil || present {
			t.Fatalf("malformed provider %s: present=%t error=%v", mode, present, err)
		}
		return
	}
	check(t, err)
	notice := item.DataTableRowHeader
	if !present || notice == nil || notice.RowKey != math.MaxUint32 || notice.Frame != math.MaxUint64 ||
		notice.Node != nil || notice.Source != source || notice.Reason != reason ||
		notice.EventIndex == nil || *notice.EventIndex != 0 {
		t.Fatalf("fixture record: %+v", notice)
	}
}
