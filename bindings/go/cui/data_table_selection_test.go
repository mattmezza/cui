// SPDX-License-Identifier: MIT
package cui

import (
	"errors"
	"math"
	"os"
	"slices"
	"testing"
)

var selectionHeaders = []string{"Subject", "Status"}
var selectionRows = [][]string{{"First", "Ready"}, {"Second", "Draft"}, {"Third", "Ready"}}
var selectionKeys = []uint32{31, 11, math.MaxUint32}

func selectionTable() *Node {
	return DataTable("messages").TableDataKeyed(selectionHeaders, selectionRows, selectionKeys).
		VisualSize(340, 150).ConfigureTableMultiSelection(8)
}

func TestDataTableSelectionSetDispatch(t *testing.T) {
	a := app(t)
	supported, err := a.SupportsDataTableMultiSelection()
	check(t, err)
	capture, err := a.SupportsDataTableSelectionSetEvents()
	check(t, err)
	categories, err := a.InteractionNotificationCategoriesV1()
	check(t, err)
	if !supported || !capture || !slices.Contains(categories, InteractionDataTableSelectionSetV1) {
		t.Fatalf("selection-set capabilities: %t, %t, %v", supported, capture, categories)
	}

	var events []DataTableSelectionSetNotificationV1
	var order []string
	table := selectionTable().OnChange(func(Event) { order = append(order, "summary") })
	table.OnDataTableSelectionSet(func(event DataTableSelectionSetNotificationV1) {
		events = append(events, event)
		order = append(order, "set")
		if len(events) == 1 {
			check(t, table.SetTableKeyed(selectionHeaders, [][]string{selectionRows[2], selectionRows[1]},
				[]uint32{selectionKeys[2], selectionKeys[1]}))
		}
	})
	view := Button("view").OnClick(func(Event) { order = append(order, "click") })
	group := ButtonGroup("views").Children(view).ButtonGroupSelection(ButtonGroupSingle).
		OnButtonGroupChange(func(ButtonGroupChange) { order = append(order, "group") })
	check(t, a.Mount(Column("root").Children(table, group)))
	check(t, a.Step(.016))
	cell, err := a.DataTableCellBounds(table, 0, 0)
	check(t, err)
	pressInteractionTable(t, a, cell, PointerPrimary)
	check(t, a.QueueKey(KeyDown, Down, ModShift, false))
	check(t, a.QueueKey(KeyDown, Down, ModShift, false))
	check(t, a.QueueKey(KeyDown, Enter, ModCtrl, false))
	button, err := a.Bounds(view)
	check(t, err)
	pressInteractionTable(t, a, button, PointerPrimary)
	check(t, a.Step(.016))
	if len(order) != 0 {
		t.Fatalf("Step dispatched events: %v", order)
	}
	count, err := a.Dispatch()
	check(t, err)
	if count != 7 || !slices.Equal(order, []string{"set", "set", "set", "set", "summary", "click", "group"}) {
		t.Fatalf("dispatch: %d %v", count, order)
	}
	count, err = a.Dispatch()
	check(t, err)
	if count != 0 {
		t.Fatal("replayed events")
	}
	live, err := table.DataTableSelectionSet()
	check(t, err)
	if !slices.Equal(live, []DataTableSelectionPair{{RowKey: 11}}) {
		t.Fatalf("keyed refresh: %v", live)
	}
	check(t, a.Close())
	wantBefore := [][]DataTableSelectionPair{
		{}, {{RowKey: 31}}, {{RowKey: 11}, {RowKey: 31}},
		{{RowKey: 11}, {RowKey: 31}, {RowKey: math.MaxUint32}},
	}
	for i, event := range events {
		source := ActivationSourceKeyboardV1
		if i == 0 {
			source = ActivationSourcePointerV1
		}
		if event.Node != table || event.Handle == (Handle{}) || event.Frame != events[0].Frame ||
			event.Frame == 0 || event.Mode != SelectRows || event.Source != source ||
			event.EventIndex == nil || *event.EventIndex != uint32(i+1) ||
			!slices.Equal(event.Previous, wantBefore[i]) {
			t.Fatalf("historical event %d: %+v", i, event)
		}
	}
	if last := events[3]; last.Primary.RowKey != math.MaxUint32 ||
		!slices.Equal(last.Value, []DataTableSelectionPair{{RowKey: 11}, {RowKey: 31}}) {
		t.Fatalf("toggle: %+v", last)
	}
	if _, err := table.DataTableSelectionSet(); err == nil {
		t.Fatal("read allowed after close")
	}
}

func TestDataTableSelectionSetManagement(t *testing.T) {
	a := app(t)
	table := selectionTable().SelectionMode(SelectCells).CaptureDataTableSelectionSets(true)
	initial := []DataTableSelectionPair{{31, 1}, {11, 2}}
	check(t, table.ReplaceDataTableSelectionSet(initial))
	initial[0].RowKey = 990
	pairs, err := table.DataTableSelectionSet()
	check(t, err)
	pairs[0].RowKey = 0
	pairs, err = table.DataTableSelectionSet()
	check(t, err)
	if !slices.Equal(pairs, []DataTableSelectionPair{{31, 1}, {11, 2}}) {
		t.Fatalf("initial set was aliased: %v", pairs)
	}
	for _, invalid := range [][]DataTableSelectionPair{{{11, 1}, {11, 1}}, {{42, 1}}, {{11, 0}}} {
		if table.ReplaceDataTableSelectionSet(invalid) == nil {
			t.Fatalf("accepted invalid set %v", invalid)
		}
	}
	if table.SetDataTableMultiSelection(4097) == nil || table.SetDataTableMultiSelection(1) == nil {
		t.Fatal("accepted invalid capacity")
	}
	check(t, table.SetTableKeyed(selectionHeaders, selectionRows[1:], selectionKeys[1:]))
	check(t, a.Mount(Column("root").Children(table)))
	check(t, a.Step(.016))
	pairs, err = table.DataTableSelectionSet()
	check(t, err)
	if !slices.Equal(pairs, []DataTableSelectionPair{{11, 2}}) {
		t.Fatalf("initial filtering: %v", pairs)
	}
	check(t, table.ReplaceDataTableSelectionSet([]DataTableSelectionPair{{math.MaxUint32, 2}, {11, 1}}))
	if table.SetDataTableMultiSelection(1) == nil ||
		table.ReplaceDataTableSelectionSet([]DataTableSelectionPair{{900, 2}}) == nil {
		t.Fatal("accepted invalid live replacement or shrink")
	}
	pairs, err = table.DataTableSelectionSet()
	check(t, err)
	if !slices.Equal(pairs, []DataTableSelectionPair{{math.MaxUint32, 2}, {11, 1}}) {
		t.Fatalf("rejected edit corrupted the set: %v", pairs)
	}
	check(t, table.SetTable(selectionHeaders, selectionRows))
	pairs, err = table.DataTableSelectionSet()
	check(t, err)
	if len(pairs) != 0 {
		t.Fatalf("positional refresh left a set: %v", pairs)
	}
	table.SelectionMode(SelectColumns)
	check(t, table.ReplaceDataTableSelectionSet([]DataTableSelectionPair{{Column: 2}}))
	pairs, err = table.DataTableSelectionSet()
	check(t, err)
	if !slices.Equal(pairs, []DataTableSelectionPair{{Column: 2}}) {
		t.Fatalf("column selection: %v", pairs)
	}
	check(t, table.ReplaceDataTableSelectionSet(nil))
	check(t, table.SetDataTableMultiSelection(0))
	if _, err := table.DataTableSelectionSet(); err == nil {
		t.Fatal("read an unconfigured set")
	}
	_, present, err := a.PollInteractionNotificationV1()
	check(t, err)
	if present {
		t.Fatal("programmatic selection queued an event")
	}
}

func TestDataTableSelectionSetManual(t *testing.T) {
	a := app(t)
	table := selectionTable().CaptureDataTableSelectionSets(true)
	check(t, a.Mount(Column("root").Children(table)))
	check(t, a.Step(.016))
	first, err := a.DataTableCellBounds(table, 0, 0)
	check(t, err)
	second, err := a.DataTableCellBounds(table, 1, 0)
	check(t, err)

	pressInteractionTable(t, a, first, PointerPrimary)
	check(t, a.Step(.016))
	check(t, table.SetDataTableSelectionSetCapture(false))
	exact, present, err := a.PollInteractionNotificationV1()
	check(t, err)
	if !present || exact.DataTableSelectionSet == nil ||
		!slices.Equal(exact.DataTableSelectionSet.Value, []DataTableSelectionPair{{RowKey: 31}}) {
		t.Fatalf("manual set notification: %+v", exact)
	}
	ordinary, present, err := a.PollNotificationV1()
	check(t, err)
	if !present || ordinary.Table == nil || ordinary.Table.Row != 31 {
		t.Fatalf("manual poll did not share the FIFO: %+v", ordinary)
	}
	check(t, table.SetDataTableSelectionSetCapture(true))
	pressInteractionTable(t, a, second, PointerPrimary)
	check(t, a.Step(.016))
	legacy, present, err := a.PollEvent()
	check(t, err)
	if !present || legacy.Value != 11 {
		t.Fatalf("legacy read did not skip an exact event: %+v", legacy)
	}
	_, present, err = a.PollInteractionNotificationV1()
	check(t, err)
	if present {
		t.Fatal("legacy poll left an exact duplicate")
	}
}

func TestDataTableSelectionSetProtocol(t *testing.T) {
	switch os.Getenv("CUI_TEST_DATA_TABLE_INTERACTION_PROVIDER") {
	case "no-category":
		a := app(t)
		state, err := a.SupportsDataTableMultiSelection()
		check(t, err)
		capture, err := a.SupportsDataTableSelectionSetEvents()
		check(t, err)
		if !state || capture {
			t.Fatalf("partial provider: state %t, capture %t", state, capture)
		}
		table := selectionTable().CaptureDataTableSelectionSets(true)
		root := Column("root").Children(table)
		if err := a.Mount(root); !errors.Is(err, ErrDataTableSelectionSetEventsUnavailable) {
			t.Fatalf("mount with unavailable capture: %v", err)
		}
		check(t, table.SetDataTableSelectionSetCapture(false))
		check(t, a.Mount(root))
		check(t, table.ReplaceDataTableSelectionSet([]DataTableSelectionPair{{RowKey: 31}}))
		live, err := table.DataTableSelectionSet()
		check(t, err)
		if !slices.Equal(live, []DataTableSelectionPair{{RowKey: 31}}) {
			t.Fatalf("partial provider live set: %v", live)
		}
		return
	case "protocol":
	default:
		t.Skip("requires the dynamic provider fixture")
	}
	t.Setenv("CUI_DATA_TABLE_INTERACTION_FIXTURE", "set-valid")
	a := app(t)
	notices, present, err := a.PollInteractionNotificationV1()
	check(t, err)
	value := notices.DataTableSelectionSet
	if !present || value == nil || value.Frame != math.MaxUint64 || value.Node != nil ||
		value.Source != ActivationSourceAccessibilityV1 || value.EventIndex == nil || *value.EventIndex != 0 ||
		!slices.Equal(value.Previous, []DataTableSelectionPair{{math.MaxUint32, 16}}) ||
		!slices.Equal(value.Value, []DataTableSelectionPair{{31, 1}, {math.MaxUint32, 16}}) {
		t.Fatalf("selection set wire decode: %+v", value)
	}
	for _, mode := range []string{"set-duplicate", "set-no-op", "set-size", "set-count", "set-overflow"} {
		t.Setenv("CUI_DATA_TABLE_INTERACTION_FIXTURE", mode)
		if _, present, err := a.PollInteractionNotificationV1(); present || err == nil {
			t.Fatalf("malformed %s: present %t error %v", mode, present, err)
		}
	}
}

func TestDataTableSelectionSetLegacy(t *testing.T) {
	if os.Getenv("CUI_EXPECT_LEGACY_DATA_TABLE_SELECTION") == "" {
		t.Skip("requires a bridge predating collection events")
	}
	a := app(t)
	state, err := a.SupportsDataTableMultiSelection()
	check(t, err)
	capture, err := a.SupportsDataTableSelectionSetEvents()
	check(t, err)
	if state || capture {
		t.Fatalf("legacy bridge reported selection sets: %t, %t", state, capture)
	}
	table := selectionTable()
	view := Button("view")
	group := ButtonGroup("views").Children(view).ButtonGroupSelection(ButtonGroupSingle)
	root := Column("root").Children(table, group)
	if err := a.Mount(root); !errors.Is(err, ErrDataTableMultiSelectionUnavailable) {
		t.Fatalf("mount preflight: %v", err)
	}
	check(t, table.SetDataTableMultiSelection(0))
	check(t, a.Mount(root))
	check(t, a.Step(.016))
	cell, err := a.DataTableCellBounds(table, 0, 0)
	check(t, err)
	action, err := a.Bounds(view)
	check(t, err)
	pressInteractionTable(t, a, cell, PointerPrimary)
	pressInteractionTable(t, a, action, PointerPrimary)
	check(t, a.Step(.016))
	first, ok, err := a.PollInteractionNotificationV1()
	check(t, err)
	if !ok || first.Value == nil || first.Value.Table == nil {
		t.Fatal("legacy table summary missing")
	}
	second, ok, err := a.PollInteractionNotificationV1()
	check(t, err)
	if !ok || second.Value == nil || second.Value.Node != view {
		t.Fatal("legacy group activation missing")
	}
	third, ok, err := a.PollInteractionNotificationV1()
	check(t, err)
	if !ok || third.ButtonGroupChange == nil || third.ButtonGroupChange.Node != group {
		t.Fatal("legacy group selection missing")
	}
}
