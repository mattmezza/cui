// SPDX-License-Identifier: MIT
package cui

import (
	"encoding/json"
	"errors"
	"math"
	"os"
	"slices"
	"testing"
)

func interactionTable() *Node {
	return DataTable("messages").TableDataKeyed([]string{"Subject", "Status"},
		[][]string{{"Notes", "Draft"}, {"Guide", "Ready"}}, []uint32{11, math.MaxUint32}).
		VisualSize(360, 180).SelectionMode(SelectCells)
}

func pressInteractionTable(t *testing.T, a *App, at Rect, button PointerButton) {
	t.Helper()
	x, y := at.X+at.Width/2, at.Y+at.Height/2
	check(t, a.QueuePointerButton(PointerDown, button, x, y))
	check(t, a.QueuePointerButton(PointerUp, button, x, y))
}

func TestDataTableInteractionCallbacks(t *testing.T) {
	a := app(t)
	supported, err := a.SupportsDataTableInteractions()
	check(t, err)
	if !supported {
		t.Fatal("provider did not expose DataTable interactions")
	}
	var seen []DataTableInteractionNotificationV1
	var summaries []string
	table := interactionTable().OnChange(func(event Event) {
		var value struct{ Reason string }
		check(t, json.Unmarshal([]byte(event.Text), &value))
		summaries = append(summaries, value.Reason)
	})
	group := ButtonGroup("toolbar").Children(Button("refresh")).ButtonGroupSelection(ButtonGroupSingle)
	check(t, a.Mount(Column("root").Children(table, group)))
	check(t, a.Step(.016))

	first, err := a.DataTableCellBounds(table, 0, 0)
	check(t, err)
	pressInteractionTable(t, a, first, PointerPrimary)
	check(t, a.Step(.016))
	ordinary, ok, err := a.PollInteractionNotificationV1()
	check(t, err)
	if !ok || ordinary.Value == nil || ordinary.Value.Table == nil {
		t.Fatalf("default table event: %+v", ordinary)
	}
	_, ok, err = a.PollInteractionNotificationV1()
	check(t, err)
	if ok {
		t.Fatal("capture was active by default")
	}

	check(t, table.SetDataTableInteractionHandler(func(event DataTableInteractionNotificationV1) {
		seen = append(seen, event)
	}))
	check(t, table.SetTableKeyed([]string{"Subject", "Status"},
		[][]string{{"Notes", "Revised"}, {"Guide", "Ready"}}, []uint32{11, math.MaxUint32}))
	check(t, a.Step(.016))
	body, err := a.DataTableCellBounds(table, 1, 1)
	check(t, err)
	header, err := a.DataTableHeaderBounds(table, 1)
	check(t, err)
	pressInteractionTable(t, a, body, PointerPrimary)
	check(t, a.QueueKey(KeyDown, Enter, 0, false))
	pressInteractionTable(t, a, header, PointerPrimary)
	pressInteractionTable(t, a, header, PointerPrimary)
	pressInteractionTable(t, a, header, PointerSecondary)
	check(t, a.Step(.016))
	if len(seen) != 0 {
		t.Fatal("Step called a retained handler")
	}
	count, err := a.Dispatch()
	check(t, err)
	if count != 8 || len(seen) != 6 || !slices.Equal(summaries, []string{"selection", "sort"}) {
		t.Fatalf("dispatch %d, exact %d, summaries %v", count, len(seen), summaries)
	}
	wantIndices := []uint32{1, 1, 2, 4, 6, 7}
	for i, notice := range seen {
		source := ActivationSourcePointerV1
		if i == 2 {
			source = ActivationSourceKeyboardV1
		}
		if notice.Node != table || notice.Frame != seen[0].Frame || notice.Frame == 0 ||
			notice.Handle == (Handle{}) || notice.Source != source || notice.EventIndex == nil ||
			*notice.EventIndex != wantIndices[i] {
			t.Fatalf("interaction %d metadata: %+v", i, notice)
		}
	}
	wantSelection := DataTableSelectionChangeV1{11, math.MaxUint32, 1, 2, SelectCells}
	if seen[0].Selection == nil || *seen[0].Selection != wantSelection {
		t.Fatalf("selection: %+v", seen[0].Selection)
	}
	wantActivation := DataTableCellActivationV1{math.MaxUint32, 2}
	for _, notice := range seen[1:3] {
		if notice.Activation == nil || *notice.Activation != wantActivation {
			t.Fatalf("activation: %+v", notice.Activation)
		}
	}
	firstSort := DataTableSortChangeV1{0, 2, DataTableSortDefaultV1, DataTableSortAscendingV1}
	lastSort := DataTableSortChangeV1{2, 2, DataTableSortAscendingV1, DataTableSortDescendingV1}
	if seen[3].Sort == nil || *seen[3].Sort != firstSort || seen[4].Sort == nil || *seen[4].Sort != lastSort {
		t.Fatalf("sort transitions: %+v, %+v", seen[3].Sort, seen[4].Sort)
	}
	if seen[5].Context == nil || *seen[5].Context != (DataTableContextRequestV1{0, 2, DataTableContextColumnHeaderV1}) {
		t.Fatalf("header context: %+v", seen[5].Context)
	}
	count, err = a.Dispatch()
	check(t, err)
	if count != 0 {
		t.Fatal("dispatch replayed events")
	}

	// Removing a handler does not change capture or translate pending exact
	// records into legacy callbacks. Summaries after those records still drain.
	pressInteractionTable(t, a, header, PointerPrimary)
	check(t, a.Step(.016))
	check(t, table.SetDataTableInteractionHandler(nil))
	count, err = a.Dispatch()
	check(t, err)
	if count != 1 || len(summaries) != 3 || summaries[2] != "sort" || len(seen) != 6 {
		t.Fatalf("after clearing handler: count %d, summaries %v, typed %d", count, summaries, len(seen))
	}
	pressInteractionTable(t, a, body, PointerSecondary)
	check(t, a.Step(.016))
	check(t, table.SetDataTableInteractionCapture(false))
	interaction, ok, err := a.PollInteractionNotificationV1()
	check(t, err)
	wantContext := DataTableContextRequestV1{math.MaxUint32, 2, DataTableContextCellV1}
	if !ok || interaction.DataTableInteraction == nil || interaction.DataTableInteraction.Context == nil ||
		*interaction.DataTableInteraction.Context != wantContext {
		t.Fatalf("disabled capture discarded a queued context: %+v", interaction.DataTableInteraction)
	}
	pressInteractionTable(t, a, body, PointerSecondary)
	check(t, a.Step(.016))
	_, ok, err = a.PollInteractionNotificationV1()
	check(t, err)
	if ok {
		t.Fatal("disabled capture queued a new context")
	}
	check(t, a.Close())
	if *seen[0].Selection != wantSelection {
		t.Fatal("selection depended on the closed app")
	}
}

func TestDataTableInteractionManual(t *testing.T) {
	a := app(t)
	if err := Label("wrong kind").SetDataTableInteractionCapture(true); err == nil {
		t.Fatal("accepted capture on non-DataTable")
	}
	if err := a.Mount(Column("missing").Children(DataTable("empty").CaptureDataTableInteractions(true))); err == nil {
		t.Fatal("accepted capture without headers")
	}
	table := interactionTable()
	root := Column("root").Children(table.CaptureDataTableInteractions(true))
	check(t, a.Mount(root))
	categories, err := a.InteractionNotificationCategoriesV1()
	check(t, err)
	if !slices.Contains(categories, InteractionDataTableV1) {
		t.Fatalf("missing DataTable category: %v", categories)
	}
	check(t, a.Step(.016))
	heading, err := a.DataTableHeaderBounds(table, 0)
	check(t, err)
	pressInteractionTable(t, a, heading, PointerSecondary)
	check(t, a.Step(.016))
	_, ok, err := a.PollNotificationV1()
	check(t, err)
	if ok {
		t.Fatal("legacy poll exposed a context event")
	}
	_, ok, err = a.PollInteractionNotificationV1()
	check(t, err)
	if ok {
		t.Fatal("poll did not share the FIFO")
	}
	pressInteractionTable(t, a, heading, PointerPrimary)
	check(t, a.Step(.016))
	exact, ok, err := a.PollInteractionNotificationV1()
	check(t, err)
	if !ok || exact.DataTableInteraction == nil || exact.DataTableInteraction.Node != table ||
		exact.DataTableInteraction.Handle == (Handle{}) || exact.DataTableInteraction.Sort == nil {
		t.Fatalf("exact sort: %+v", exact.DataTableInteraction)
	}
	summary, ok, err := a.PollInteractionNotificationV1()
	check(t, err)
	if !ok || summary.Value == nil || summary.Value.Table == nil {
		t.Fatalf("missing legacy summary: %+v", summary)
	}

	pressInteractionTable(t, a, heading, PointerPrimary)
	check(t, a.Step(.016))
	check(t, table.Remove())
	_, ok, err = a.PollInteractionNotificationV1()
	check(t, err)
	if ok {
		t.Fatal("removed table left pending events")
	}
}

func TestDataTableInteractionProvider(t *testing.T) {
	fixture := os.Getenv("CUI_TEST_DATA_TABLE_INTERACTION_PROVIDER")
	if fixture == "" {
		t.Skip("requires the dynamic provider fixture")
	}
	if fixture == "no-category" {
		t.Setenv("CUI_DATA_TABLE_INTERACTION_FIXTURE", fixture)
		a := app(t)
		supported, err := a.SupportsDataTableInteractions()
		check(t, err)
		if supported {
			t.Fatal("accepted setter without delivery category")
		}
		table := interactionTable().CaptureDataTableInteractions(true)
		root := Column("root").Children(table)
		if err := a.Mount(root); !errors.Is(err, ErrDataTableInteractionsUnavailable) {
			t.Fatalf("preflight: %v", err)
		}
		check(t, table.SetDataTableInteractionCapture(false))
		check(t, a.Mount(root))
		if err := table.SetDataTableInteractionHandler(func(DataTableInteractionNotificationV1) {}); !errors.Is(err, ErrDataTableInteractionsUnavailable) {
			t.Fatalf("late opt-in: %v", err)
		}
		check(t, a.Step(.016))
		body, err := a.DataTableCellBounds(table, 0, 0)
		check(t, err)
		pressInteractionTable(t, a, body, PointerPrimary)
		check(t, a.Step(.016))
		event, ok, err := a.PollNotificationV1()
		check(t, err)
		if !ok || event.Table == nil {
			t.Fatalf("older capability lost legacy table event: %+v", event)
		}
		return
	}

	cases := []struct {
		mode, errorMessage string
	}{
		{mode: "unknown-evidence"},
		{mode: "index-only"},
		{mode: "wrong-phase", errorMessage: "invalid DataTable context request"},
		{mode: "wrong-target", errorMessage: "invalid DataTable context request"},
		{mode: "unknown-source", errorMessage: "invalid DataTable interaction notification"},
	}
	for _, test := range cases {
		t.Run(test.mode, func(t *testing.T) {
			t.Setenv("CUI_DATA_TABLE_INTERACTION_FIXTURE", test.mode)
			a := app(t)
			event, ok, err := a.PollInteractionNotificationV1()
			if test.errorMessage != "" {
				if err == nil || ok || err.Error() != test.errorMessage {
					t.Fatalf("malformed provider event returned %+v, %t, %v", event, ok, err)
				}
				return
			}
			check(t, err)
			exact := event.DataTableInteraction
			if !ok || exact == nil || exact.Context == nil ||
				*exact.Context != (DataTableContextRequestV1{math.MaxUint32, 16, DataTableContextCellV1}) ||
				exact.Node != nil || exact.Frame != math.MaxUint64 ||
				exact.Handle != (Handle{math.MaxUint32, math.MaxUint32 - 1}) ||
				exact.Source != ActivationSourceUnknownV1 {
				t.Fatalf("unexpected interaction: %+v", exact)
			}
			if test.mode == "index-only" && (exact.EventIndex == nil || *exact.EventIndex != 0) ||
				test.mode == "unknown-evidence" && exact.EventIndex != nil {
				t.Fatalf("event index for %s: %v", test.mode, exact.EventIndex)
			}
		})
	}
}
