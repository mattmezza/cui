// Preview an order using applied numeric changes.
package main

import (
	"flag"
	"fmt"

	"github.com/mattmezza/cui/bindings/go/cui"
)

func main() {
	font := flag.String("font", "", "path to a font for an SDL window")
	flag.Parse()
	app, err := cui.New(cui.Options{
		Title: "Order preview", Width: 560, Height: 360, Native: *font != "", FontPath: *font,
	})
	must(err)
	defer app.Close()
	if !app.SupportsScalarChangeCallbacks() {
		panic(cui.ErrScalarChangeCallbacksUnavailable)
	}

	quantity := cui.NumberInput("quantity").Range(1, 100, 1).Value(2)
	discount := cui.Slider("discount").Range(0, 50, 5)
	confidence := cui.Rating("confidence").Total(5).Value(1)
	page := cui.Pagination("page").Total(5).Value(1)
	current := map[*cui.Node]float64{quantity: 2, discount: 0, confidence: 1, page: 1}
	summary := cui.Label("")
	updateSummary := func() {
		total := 25 * current[quantity] * (1 - current[discount]/100)
		must(summary.SetText(fmt.Sprintf("$%.2f · Confidence %g/5 · Page %g",
			total, current[confidence], current[page])))
	}
	observe := func(change cui.ScalarChangeNotificationV1) {
		current[change.Node] = change.Value
		updateSummary()
	}
	updateSummary()
	for _, control := range []*cui.Node{quantity, discount, confidence, page} {
		control.OnScalarChange(observe)
	}
	must(app.Mount(cui.Column("order").GapUnits(2).Children(
		cui.Label("Order preview"), cui.Label("Quantity"), quantity, cui.Label("Discount (%)"), discount,
		cui.Label("Order confidence"), confidence, page, summary,
	)))
	if *font != "" {
		must(app.Run(.016))
		return
	}

	must(app.Step(0))
	quantityBounds, err := app.Bounds(quantity)
	must(err)
	click(app, quantityBounds)
	must(app.QueueKey(cui.KeyDown, cui.Up, 0, false))
	must(app.QueueKey(cui.KeyUp, cui.Up, 0, false))
	must(app.Step(.016))
	discountBounds, err := app.Bounds(discount)
	must(err)
	click(app, discountBounds)
	thirdStar, err := app.NumericPartBounds(confidence, 12)
	must(err)
	click(app, thirdStar)
	nextPage, err := app.NumericPartBounds(page, 3)
	must(err)
	click(app, nextPage)
	count, err := app.Dispatch()
	must(err)
	if count != 4 || current[quantity] != 3 || current[discount] <= 0 ||
		current[confidence] != 3 || current[page] != 2 {
		panic("expected four applied order updates")
	}
	fmt.Println("Order preview updated")
}

func click(app *cui.App, bounds cui.Rect) {
	x, y := bounds.X+bounds.Width/2, bounds.Y+bounds.Height/2
	must(app.QueuePointer(cui.PointerDown, x, y))
	must(app.QueuePointer(cui.PointerUp, x, y))
	must(app.Step(.016))
}

func must(err error) {
	if err != nil {
		panic(err)
	}
}
