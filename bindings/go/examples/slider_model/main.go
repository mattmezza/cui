package main

import (
	"flag"
	"fmt"

	cui "github.com/mattmezza/cui/bindings/go/cui"
)

func must(err error) {
	if err != nil {
		panic(err)
	}
}
func main() {
	reject := flag.Bool("reject", false, "leave proposals unaccepted")
	single := flag.Bool("single", false, "author one thumb")
	vertical := flag.Bool("vertical", false, "vertical orientation")
	font := flag.String("font", "", "TrueType font for a native SDL window")
	flag.Parse()
	owner, err := cui.NewSliderRange(20, 60)
	must(err)
	if *single {
		owner, err = cui.NewSliderSingle(60)
		must(err)
	}
	a, err := cui.New(cui.Options{
		Title: "Controlled Go selection", Width: 480, Height: 400,
		Native: *font != "", FontPath: *font,
	})
	must(err)
	defer a.Close()
	accepting := !*reject
	boundsText := func(value cui.SliderValue) string {
		if *single {
			return fmt.Sprintf("%g", value.End())
		}
		return fmt.Sprintf("%g–%g", value.Start(), value.End())
	}
	policyText := func() string {
		if accepting {
			return "Policy: accept proposals"
		}
		return "Policy: reject proposals"
	}
	status := cui.Label("Confirmed: " + boundsText(owner))
	policy := cui.Label(policyText())
	updates := 0
	config := cui.DefaultSliderConfig()
	config.SourceGeneration = 0xfedcba9876543210
	if *vertical {
		config.Orientation = cui.SliderVertical
	}
	control := cui.SliderModel("selection", config, owner).OnSliderRequest(func(request cui.SliderRequest) error {
		if request.Phase == cui.SliderUpdate {
			updates++
			if accepting {
				if err := a.AcceptSliderRequest(request.Receipt, request.Requested); err != nil {
					return err
				}
				owner = request.Requested
			}
			return status.SetText(fmt.Sprintf("Proposed: %s | confirmed: %s",
				boundsText(request.Requested), boundsText(owner)))
		}
		return nil
	})
	toggle := cui.Button("policy").Text("Toggle acceptance").OnClick(func(cui.Event) {
		accepting = !accepting
		must(policy.SetText(policyText()))
	})
	must(a.Mount(cui.Column("root").GapUnits(3).Children(
		cui.Label("Controlled Go selection"), cui.Row("row").Children(cui.Column("nested").Children(control)),
		toggle, policy, status,
	)))
	if *font != "" {
		must(a.Run(.016))
		return
	}
	must(a.Step(.016))
	bounds, ok, err := control.SliderPartBounds(cui.SliderEndThumb)
	must(err)
	if !ok {
		panic("missing actual thumb")
	}
	must(a.QueuePointer(cui.PointerDown, bounds.X+bounds.Width/2, bounds.Y+bounds.Height/2))
	must(a.QueuePointer(cui.PointerUp, bounds.X+bounds.Width/2, bounds.Y+bounds.Height/2))
	must(a.Step(.016))
	_, err = a.Dispatch()
	must(err)
	before := owner
	previousUpdates := updates
	key := cui.Right
	if *vertical {
		key = cui.Up
	}
	must(a.QueueKey(cui.KeyDown, key, 0, false))
	must(a.Step(.016))
	_, err = a.Dispatch()
	must(err)
	confirmed, err := control.SliderValue()
	must(err)
	if updates != previousUpdates+1 || confirmed != owner {
		panic("expected a key proposal and agreement between the control and owner")
	}
	if accepting && owner == before {
		panic("owner did not accept")
	}
	if !accepting && owner != before {
		panic("rejection changed owner")
	}
	fmt.Printf("PASS Go-authored controlled UI: [%g,%g]\n", owner.Start(), owner.End())
}
