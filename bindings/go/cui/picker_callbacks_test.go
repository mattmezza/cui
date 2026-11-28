package cui

import (
	"errors"
	"os"
	"slices"
	"testing"
)

func pickCalendarDay(t *testing.T, app *App, calendar *Node, day int32) {
	t.Helper()
	bounds, err := app.CalendarDayBounds(calendar, Date{2024, 2, day})
	check(t, err)
	clickRect(t, app, bounds)
}

func queuePickerKey(t *testing.T, app *App, key Key) {
	t.Helper()
	check(t, app.QueueKey(KeyDown, key, 0, false))
	check(t, app.QueueKey(KeyUp, key, 0, false))
}

func TestPickerCallbacksOrderedAppliedValues(t *testing.T) {
	a, err := New(Options{Width: 800, Height: 800})
	check(t, err)
	defer func() {
		if !a.closed {
			check(t, a.Close())
		}
	}()
	var owners []*Node
	var day, chosen DateChangeNotificationV1
	var clock TimeChangeNotificationV1
	var accent ColorChangeNotificationV1
	calendar := Calendar("calendar").Date(Date{2024, 2, 27}).OnDateChange(func(event DateChangeNotificationV1) {
		day = event
		owners = append(owners, event.Node)
	})
	time := TimeField("opens").Time(Time{9, 45, 30}).OnTimeValueChange(func(event TimeChangeNotificationV1) {
		clock = event
		owners = append(owners, event.Node)
	})
	color := ColorPicker("accent").ColorRGBA(0xff0000ff).OnColorChange(func(event ColorChangeNotificationV1) {
		accent = event
		owners = append(owners, event.Node)
	})
	date := DatePicker("launch").Date(Date{2024, 2, 27}).OnDateChange(func(event DateChangeNotificationV1) {
		chosen = event
		owners = append(owners, event.Node)
	})
	save := Button("save").Text("Save").OnClick(func(event Event) { owners = append(owners, event.Node) })
	for _, picker := range []*Node{calendar, time, color, date} {
		picker.OnChange(func(Event) { t.Fatal("ordinary Change duplicated the typed record") })
	}
	check(t, a.Mount(Column("root").Children(calendar, time, color, date, save)))
	check(t, a.Step(.016))
	pickCalendarDay(t, a, calendar, 29)
	press(t, a, save)
	bounds, err := a.Bounds(time)
	check(t, err)
	bounds.Width *= .44
	clickRect(t, a, bounds)
	queuePickerKey(t, a, Up)
	queuePickerKey(t, a, Up)
	check(t, a.Step(.016))
	bounds, err = a.ColorPartBounds(color, 3)
	check(t, err)
	clickRect(t, a, bounds)
	press(t, a, date)
	for _, key := range []Key{Right, Enter} {
		queuePickerKey(t, a, key)
		check(t, a.Step(.016))
	}
	check(t, calendar.SetDate(Date{2024, 1, 1}))
	check(t, time.SetTime(Time{18, 0, 0}))
	check(t, color.SetColorRGBA(0x12345678))
	check(t, date.SetDate(Date{2024, 1, 1}))
	check(t, a.Step(.016))
	if len(owners) != 0 {
		t.Fatal("picker callback ran before dispatch")
	}
	count, err := a.Dispatch()
	check(t, err)
	if count != 5 || !slices.Equal(owners, []*Node{calendar, save, time, color, date}) {
		t.Fatalf("dispatch count %d, owners %v", count, owners)
	}
	check(t, a.Close())
	if day.Date != (Date{2024, 2, 29}) || chosen.Date != (Date{2024, 2, 28}) ||
		clock.Time != (Time{11, 45, 30}) || accent.RGBA != 0xff000080 ||
		!(day.Frame < clock.Frame && clock.Frame < accent.Frame && accent.Frame < chosen.Frame) {
		t.Fatalf("unexpected applied values or frames: %+v %+v %+v %+v", day, chosen, clock, accent)
	}
	if calendar.pickerCallbacks.date != nil || time.pickerCallbacks.time != nil || color.pickerCallbacks.color != nil {
		t.Fatal("close retained picker callbacks")
	}
}

func TestPickerCallbacksFallbackManualPollAndRemove(t *testing.T) {
	a := app(t)
	calendar := Calendar("calendar").Date(Date{2024, 2, 27})
	status := Label("Ready")
	var calls []string
	calendar.OnChange(func(event Event) { calls = append(calls, "ordinary "+event.Text) })
	calendar.OnDateChange(func(event DateChangeNotificationV1) {
		calls = append(calls, "typed "+event.Legacy.Text)
		check(t, status.SetText(event.Legacy.Text))
		check(t, calendar.SetDateChangeHandler(nil))
	})
	check(t, a.Mount(Column("root").Children(calendar, status)))
	check(t, a.Step(.016))
	pickCalendarDay(t, a, calendar, 28)
	pickCalendarDay(t, a, calendar, 29)
	count, err := a.Dispatch()
	check(t, err)
	if count != 2 || !slices.Equal(calls, []string{"typed 2024-02-28", "ordinary 2024-02-29"}) {
		t.Fatalf("dispatch count %d, order %v", count, calls)
	}
	check(t, calendar.SetDateChangeHandler(func(DateChangeNotificationV1) {
		t.Fatal("unexpected typed delivery")
	}))
	pickCalendarDay(t, a, calendar, 27)
	polled, present, err := a.PollInteractionNotificationV1()
	check(t, err)
	if !present || polled.DateChange == nil || polled.DateChange.Date != (Date{2024, 2, 27}) {
		t.Fatalf("unexpected manual notification %+v", polled)
	}
	calendar.Disabled(true)
	check(t, a.Step(.016))
	pickCalendarDay(t, a, calendar, 28)
	count, err = a.Dispatch()
	check(t, err)
	if count != 0 {
		t.Fatal("manual poll replayed or disabled control produced an event")
	}
	calendar.Disabled(false)
	check(t, a.Step(.016))
	pickCalendarDay(t, a, calendar, 28)
	check(t, calendar.Remove())
	count, err = a.Dispatch()
	check(t, err)
	if count != 0 || calendar.pickerCallbacks.date != nil {
		t.Fatal("removal retained a queued event or callback")
	}
}

func TestPickerCallbacksLocalTimeAndCloseDuringDispatch(t *testing.T) {
	a := app(t)
	config := EnglishTimeField()
	config.Precision = TimeSecond
	var values []Time
	appendTime := func(event TimeChangeNotificationV1) { values = append(values, event.Time) }
	clock := TimeField("default").Time(Time{9, 45, 0}).OnTimeValueChange(appendTime)
	localized := TimeField("translated").Time(Time{9, 45, 30}).LocalizedTime(config)
	localized.OnTimeFieldChange(func(event TimeFieldChange) { values = append(values, event.Value) })
	check(t, a.Mount(Column("root").Children(clock, localized)))
	if localized.SetTimeValueChangeHandler(appendTime) == nil || clock.SetLocalizedTime(config) == nil {
		t.Fatal("a localized and default handler could coexist on one owner")
	}
	check(t, a.Step(.016))
	bounds, err := a.Bounds(clock)
	check(t, err)
	bounds.Width *= .44
	clickRect(t, a, bounds)
	queuePickerKey(t, a, Up)
	check(t, a.Step(.016))
	bounds, err = a.Bounds(localized)
	check(t, err)
	bounds.Width *= .44
	clickRect(t, a, bounds)
	check(t, a.QueueText("12:34:56"))
	check(t, a.Step(.016))
	count, err := a.Dispatch()
	check(t, err)
	if count != 2 || !slices.Equal(values, []Time{{10, 45, 0}, {12, 34, 56}}) {
		t.Fatalf("dispatch count %d, default and localized times %v", count, values)
	}

	check(t, clock.SetTimeValueChangeHandler(func(event TimeChangeNotificationV1) {
		values = append(values, event.Time)
		check(t, a.Close())
	}))
	bounds, err = a.Bounds(clock)
	check(t, err)
	bounds.Width *= .44
	clickRect(t, a, bounds)
	for i := 0; i < 2; i++ {
		queuePickerKey(t, a, Up)
		check(t, a.Step(.016))
	}
	count, err = a.Dispatch()
	check(t, err)
	if count != 1 || len(values) != 3 || values[2] != (Time{11, 45, 0}) ||
		clock.pickerCallbacks.time != nil {
		t.Fatalf("close during dispatch count %d, times %v", count, values)
	}
}

func TestPickerCallbacksLegacyProvider(t *testing.T) {
	if os.Getenv("CUI_EXPECT_OLD_PICKER_CALLBACKS") == "" {
		t.Skip("requires a provider without typed picker notifications")
	}
	a := app(t)
	calendar := Calendar("calendar").Date(Date{2024, 2, 27})
	reject := func(DateChangeNotificationV1) { t.Fatal("unexpected typed delivery") }
	var changes []Event
	calendar.OnDateChange(reject).OnChange(func(event Event) { changes = append(changes, event) })
	root := Column("root").Children(calendar)
	if err := a.Mount(root); !errors.Is(err, ErrPickerCallbacksUnavailable) || calendar.app != nil {
		t.Fatalf("preflight error %v, mounted %v", err, calendar.app != nil)
	}
	check(t, calendar.SetDateChangeHandler(nil))
	check(t, a.Mount(root))
	check(t, a.Step(.016))
	if err := calendar.SetDateChangeHandler(reject); !errors.Is(err, ErrPickerCallbacksUnavailable) {
		t.Fatalf("registration error %v", err)
	}
	pickCalendarDay(t, a, calendar, 29)
	count, err := a.Dispatch()
	check(t, err)
	if count != 1 || len(changes) != 1 || changes[0].Text != "2024-02-29" {
		t.Fatalf("ordinary delivery count %d, changes %+v", count, changes)
	}
}
