// Build a launch settings form with typed picker callbacks.
package main

import (
	"flag"
	"fmt"
	"slices"

	"github.com/mattmezza/cui/bindings/go/cui"
)

func main() {
	font := flag.String("font", "", "path to a font for an SDL window")
	flag.Parse()
	app, err := cui.New(cui.Options{
		Title: "Launch settings", Width: 560, Height: 680, Native: *font != "", FontPath: *font,
	})
	must(err)
	defer app.Close()
	categories, err := app.InteractionNotificationCategoriesV1()
	must(err)
	for _, category := range []cui.InteractionNotificationCategoryV1{
		cui.InteractionDateChangeV1, cui.InteractionTimeChangeV1, cui.InteractionColorChangeV1,
	} {
		if !slices.Contains(categories, category) {
			panic(cui.ErrPickerCallbacksUnavailable)
		}
	}

	dateLabel := cui.Label("Date: 2024-02-27")
	timeLabel := cui.Label("Opens at: 09:45:30")
	accentLabel := cui.Label("Accent: #FF0000FF")
	var dateValue cui.Date
	var timeValue cui.Time
	var accentValue uint32
	date := cui.Calendar("launch-date").Date(cui.Date{Year: 2024, Month: 2, Day: 27}).
		OnDateChange(func(event cui.DateChangeNotificationV1) {
			dateValue = event.Date
			must(dateLabel.SetText(fmt.Sprintf("Date: %04d-%02d-%02d", dateValue.Year, dateValue.Month, dateValue.Day)))
		})
	time := cui.TimeField("opens-at").Time(cui.Time{Hour: 9, Minute: 45, Second: 30}).
		OnTimeValueChange(func(event cui.TimeChangeNotificationV1) {
			timeValue = event.Time
			must(timeLabel.SetText(fmt.Sprintf("Opens at: %02d:%02d:%02d", timeValue.Hour, timeValue.Minute, timeValue.Second)))
		})
	accent := cui.ColorPicker("accent").ColorRGBA(0xff0000ff).
		OnColorChange(func(event cui.ColorChangeNotificationV1) {
			accentValue = event.RGBA
			must(accentLabel.SetText(fmt.Sprintf("Accent: #%08X", accentValue)))
		})
	must(app.Mount(cui.Column("form").GapUnits(2).Children(
		cui.Label("Launch settings"), date, dateLabel, time, timeLabel, accent, accentLabel,
	)))
	if *font != "" {
		must(app.Run(.016))
		return
	}

	must(app.Step(.016))
	wantDate := cui.Date{Year: 2024, Month: 2, Day: 29}
	bounds, err := app.CalendarDayBounds(date, wantDate)
	must(err)
	click(app, bounds, .5)
	bounds, err = app.Bounds(time)
	must(err)
	click(app, bounds, .22)
	must(app.QueueKey(cui.KeyDown, cui.Up, 0, false))
	must(app.QueueKey(cui.KeyUp, cui.Up, 0, false))
	must(app.Step(.016))
	bounds, err = app.ColorPartBounds(accent, 3)
	must(err)
	click(app, bounds, .5)
	count, err := app.Dispatch()
	must(err)
	wantTime := cui.Time{Hour: 10, Minute: 45, Second: 30}
	if count != 3 || dateValue != wantDate || timeValue != wantTime || accentValue != 0xff000080 {
		panic("expected the accepted date, opening time and accent")
	}
	fmt.Println("Launch settings updated")
}

func click(app *cui.App, bounds cui.Rect, fraction float32) {
	x, y := bounds.X+bounds.Width*fraction, bounds.Y+bounds.Height/2
	must(app.QueuePointer(cui.PointerDown, x, y))
	must(app.QueuePointer(cui.PointerUp, x, y))
	must(app.Step(.016))
}

func must(err error) {
	if err != nil {
		panic(err)
	}
}
