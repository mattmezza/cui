package cui

import (
	"errors"
	"os"
	"slices"
	"testing"
)

func requireDisclosureTestBridge(t *testing.T, a *App) {
	t.Helper()
	if os.Getenv("CUI_TEST_LEGACY_DISCLOSURE") == "1" {
		t.Skip("legacy provider")
	}
	supported, err := a.SupportsDisclosureChangeNotifications()
	check(t, err)
	if !supported {
		t.Fatal("current provider is missing typed disclosure")
	}
}

func TestDisclosureChangeAccordionOrder(t *testing.T) {
	a := app(t)
	requireDisclosureTestBridge(t, a)
	categories, err := a.InteractionNotificationCategoriesV1()
	check(t, err)
	if !slices.Contains(categories, InteractionDisclosureChangeV1) {
		t.Fatalf("missing disclosure category: %v", categories)
	}

	unexpected := func(event Event) { t.Fatalf("duplicate legacy Change: %+v", event) }
	alpha := Item("alpha", "Alpha").OnChange(unexpected)
	beta := Item("beta", "Beta").Checked(true).Disabled(true).OnChange(unexpected)
	var snapshots []DisclosureChangeNotificationV1
	var order []string
	status := Label("Ready")
	owner := Accordion("definitions").Children(alpha, beta).
		DisclosureOptions(DisclosureConfig{Single: true, AllowCollapse: true}).
		OnDisclosureChange(func(change DisclosureChangeNotificationV1) {
			snapshots = append(snapshots, change)
			if change.Expanded {
				order = append(order, "open")
				check(t, status.SetText("Section opened"))
			} else {
				order = append(order, "close")
			}
		})
	button := Button("grid").Text("Grid").OnClick(func(Event) { order = append(order, "click") })
	buttons := ButtonGroup("layout").Children(button).ButtonGroupSelection(ButtonGroupSingle).
		OnButtonGroupChange(func(ButtonGroupChange) { order = append(order, "selection") })
	check(t, a.Mount(Column("root").Children(owner, buttons, status)))
	check(t, a.Step(.016))
	disclosureClick(t, a, alpha)
	press(t, a, button)
	if len(order) != 0 {
		t.Fatal("Step dispatched a handler")
	}
	opened, err := a.Checked(alpha)
	check(t, err)
	closedSibling, err := a.Checked(beta)
	check(t, err)
	if !opened || closedSibling {
		t.Fatal("applied expansion was unavailable before dispatch")
	}
	dispatchEdits(t, a, 4)
	if !slices.Equal(order, []string{"open", "close", "click", "selection"}) {
		t.Fatalf("unexpected queue order: %v", order)
	}
	openedNotice, closedNotice := snapshots[0], snapshots[1]
	for i, origin := range []*Node{alpha, beta} {
		change := snapshots[i]
		if change.OwnerNode != owner || change.Node != origin || change.OwnerHandle == (Handle{}) ||
			change.Handle == change.OwnerHandle || change.Source != ActivationSourcePointerV1 ||
			change.EventIndex == nil || *change.EventIndex != 1 || change.Frame != openedNotice.Frame ||
			change.Expanded != (i == 0) || change.Previous != (i == 1) {
			t.Fatalf("unexpected expansion snapshot: %+v", change)
		}
	}
	if openedNotice.OwnerHandle != closedNotice.OwnerHandle || openedNotice.Frame == 0 {
		t.Fatal("sibling transitions did not share owner and frame")
	}
	summary, err := a.Text(status)
	check(t, err)
	if summary != "Section opened" {
		t.Fatalf("callback state change: %q", summary)
	}
	disclosureClick(t, a, beta)
	beta.Open(true)
	check(t, beta.Err())
	check(t, a.Step(.016))
	dispatchEdits(t, a, 0)
}

func TestDisclosureChangeCollapsibleManualPolling(t *testing.T) {
	a := app(t)
	requireDisclosureTestBridge(t, a)
	card := Collapsible("card").Text("Advanced").
		OnDisclosureChange(func(change DisclosureChangeNotificationV1) {
			t.Fatalf("manual poll ran a callback: %+v", change)
		})
	check(t, a.Mount(Column("root").Children(card)))
	check(t, a.Step(.016))
	check(t, a.QueueKey(KeyDown, Tab, 0, false))
	check(t, a.QueueKey(KeyUp, Tab, 0, false))
	check(t, a.Step(.016))
	check(t, a.QueueKey(KeyDown, Space, 0, false))
	check(t, a.Step(.016))
	dispatchEdits(t, a, 0)
	check(t, a.QueueKey(KeyUp, Space, 0, false))
	check(t, a.Step(.016))
	polled, ok, err := a.PollInteractionNotificationV1()
	check(t, err)
	change := polled.DisclosureChange
	if !ok || change == nil || change.OwnerNode != card || change.Node != card ||
		change.OwnerHandle == (Handle{}) || change.OwnerHandle != change.Handle ||
		change.Previous || !change.Expanded || change.Source != ActivationSourceKeyboardV1 ||
		change.EventIndex == nil || *change.EventIndex != 0 {
		t.Fatalf("manual keyboard expansion: %+v", change)
	}
	disclosureClick(t, a, card)
	legacy, ok, err := a.PollValueNotificationV1()
	check(t, err)
	if !ok || legacy.Kind != ValueNotificationLegacyV1 || legacy.Node != card || legacy.Legacy.CheckedRaw != 0 {
		t.Fatalf("ordinary value poll: %+v", legacy)
	}

	bounds, err := a.Bounds(card)
	check(t, err)
	for _, phase := range []PointerPhase{PointerDown, PointerUp, PointerDown, PointerUp} {
		check(t, a.QueuePointer(phase, bounds.X+20, bounds.Y+12))
	}
	check(t, a.Step(.016))
	polled, ok, err = a.PollInteractionNotificationV1()
	check(t, err)
	pulse := polled.DisclosureChange
	if !ok || pulse == nil || pulse.Previous || pulse.Expanded ||
		pulse.Source != ActivationSourcePointerV1 || pulse.EventIndex == nil || *pulse.EventIndex != 3 {
		t.Fatalf("net-zero Collapsible batch: %+v", pulse)
	}
	dispatchEdits(t, a, 0)
	check(t, a.Close())
	if !change.Expanded || *change.EventIndex != 0 || card.disclosureChangeHandler != nil {
		t.Fatal("shutdown altered an owned snapshot or retained a handler")
	}
}

func TestDisclosureChangeDispatchMutationAndRemoval(t *testing.T) {
	a := app(t)
	requireDisclosureTestBridge(t, a)
	var calls []string
	leaf := Item("editor", "Editor").OnChange(func(Event) { calls = append(calls, "legacy") })
	owner := Accordion("sections").Children(leaf).
		DisclosureOptions(DisclosureConfig{AllowCollapse: true})
	enable := Button("enable").Text("Enable").OnClick(func(Event) {
		check(t, owner.SetDisclosureChangeHandler(func(change DisclosureChangeNotificationV1) {
			calls = append(calls, "typed")
			check(t, owner.SetDisclosureChangeHandler(nil))
		}))
	})
	check(t, a.Mount(Column("root").Children(enable, owner)))
	check(t, a.Step(.016))
	press(t, a, enable)
	disclosureClick(t, a, leaf)
	dispatchEdits(t, a, 2)
	disclosureClick(t, a, leaf)
	disclosureClick(t, a, leaf)
	dispatchEdits(t, a, 2)
	if !slices.Equal(calls, []string{"legacy", "typed", "legacy"}) {
		t.Fatalf("dispatch behavior after handler changes: %v", calls)
	}

	check(t, owner.SetDisclosureChangeHandler(func(change DisclosureChangeNotificationV1) {
		t.Fatalf("removed owner received a queued event: %+v", change)
	}))
	disclosureClick(t, a, leaf)
	check(t, owner.Remove())
	dispatchEdits(t, a, 0)
	if owner.disclosureChangeHandler != nil {
		t.Fatal("removing the owner retained its handler")
	}
}

func TestDisclosureChangeCloseFromHandler(t *testing.T) {
	a := app(t)
	requireDisclosureTestBridge(t, a)
	count := 0
	card := Collapsible("card").Text("Advanced").
		OnDisclosureChange(func(DisclosureChangeNotificationV1) {
			count++
			check(t, a.Close())
		})
	check(t, a.Mount(Column("root").Children(card)))
	check(t, a.Step(.016))
	disclosureClick(t, a, card)
	disclosureClick(t, a, card)
	dispatchEdits(t, a, 1)
	if count != 1 || card.disclosureChangeHandler != nil {
		t.Fatal("closing during dispatch did not release the handler and pending records")
	}
}

func TestDisclosureChangeOlderProvider(t *testing.T) {
	a := app(t)
	if err := Item("invalid", "Item").SetDisclosureChangeHandler(nil); err == nil {
		t.Fatal("registered a disclosure handler on an Item")
	}
	if os.Getenv("CUI_TEST_LEGACY_DISCLOSURE") != "1" {
		return
	}
	supported, err := a.SupportsDisclosureChangeNotifications()
	check(t, err)
	if supported {
		t.Fatal("legacy provider unexpectedly advertises disclosure")
	}
	var calls []Event
	unexpected := func(change DisclosureChangeNotificationV1) { t.Fatalf("unsupported handler called: %+v", change) }
	card := Collapsible("card").Text("Advanced").OnChange(func(change Event) { calls = append(calls, change) }).
		OnDisclosureChange(unexpected)
	root := Column("root").Children(card)
	if err := a.Mount(root); !errors.Is(err, ErrDisclosureChangeUnavailable) {
		t.Fatalf("mount with a missing category: %v", err)
	}
	if card.app != nil || root.app != nil {
		t.Fatal("failed mount partially attached the tree")
	}
	check(t, card.SetDisclosureChangeHandler(nil))
	check(t, a.Mount(root))
	if err := card.SetDisclosureChangeHandler(unexpected); !errors.Is(err, ErrDisclosureChangeUnavailable) {
		t.Fatalf("mounted registration with a missing category: %v", err)
	}
	check(t, a.Step(.016))
	disclosureClick(t, a, card)
	dispatchEdits(t, a, 1)
	if len(calls) != 1 || calls[0].Node != card || !calls[0].Checked {
		t.Fatalf("legacy Change was lost: %+v", calls)
	}
}
