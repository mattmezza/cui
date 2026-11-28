package cui

import (
	"errors"
	"math"
	"os"
	"slices"
	"testing"
)

func TestAttachmentPresentation(t *testing.T) {
	a := app(t)
	options, err := a.SupportsAttachmentOptions()
	check(t, err)
	preview, err := a.SupportsAttachmentPreview()
	check(t, err)
	want := os.Getenv("CUI_TEST_LEGACY_ATTACHMENT") != "1"
	if options != want || preview != want {
		t.Fatalf("options=%t preview=%t, want both %t", options, preview, want)
	}

	pixels := []byte{255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 0, 0}
	failed := AttachmentFailed
	color := uint32(0x5c39adff)
	card := Attachment("file", "Quarterly-report-with-a-very-long-name.pdf", "Uploading").
		VisualSize(200, 0).AttachmentStatus(AttachmentUploading).Value(.4).
		AttachmentOptions(AttachmentOptions{
			Vertical: true, MediaAspect: 2, TitleStatus: &failed,
			Title: AttachmentTextStyle{ColorRGBA: &color,
				Typography: &AttachmentTypography{Weight: AttachmentTextSemibold}},
		}).AttachmentPreviewRGBA(pixels, 2, 1, 12)
	check(t, card.Err())
	pixels[0], failed, color = 0, AttachmentState(99), 0
	if card.attachmentPreview.pixels[0] != 255 ||
		card.attachmentOptions.title_status != 3 ||
		card.attachmentOptions.title.color_rgba != 0x5c39adff {
		t.Fatal("pending presentation and pixels must be copies")
	}

	root := Column("root").Children(card)
	if !want {
		if err := a.Mount(root); !errors.Is(err, ErrAttachmentOptionsUnavailable) {
			t.Fatalf("options failure was %v", err)
		}
		check(t, card.SetAttachmentOptions(nil))
		if err := a.Mount(root); !errors.Is(err, ErrAttachmentPreviewUnavailable) {
			t.Fatalf("preview failure was %v", err)
		}
		check(t, card.ClearAttachmentPreview())
		check(t, a.Mount(root))
		check(t, a.Step(.016))
		if v, err := a.Value(card); err != nil || v != .4 {
			t.Fatalf("legacy progress returned %v, %v", v, err)
		}
		return
	}

	card.DesignSize(XL)
	check(t, a.Mount(root))
	if card.attachmentPreview != nil {
		t.Fatal("builder kept pending pixels after a successful mount")
	}
	check(t, a.Step(.016))
	wide, err := a.Bounds(card)
	check(t, err)
	if wide.Width != 200 || wide.Height <= 100 {
		t.Fatalf("expected a vertical preview and metadata, got %+v", wide)
	}
	if card.SetText("line\nbreak") == nil ||
		card.SetAttachmentOptions(&AttachmentOptions{MediaAspect: float32(math.NaN())}) == nil ||
		card.SetAttachmentPreviewRGBA(pixels[:4], 2, 1, 12) == nil {
		t.Fatal("accepted invalid labels, aspect or RGBA data")
	}
	check(t, a.Step(.016))
	unchanged, err := a.Bounds(card)
	check(t, err)
	if unchanged != wide {
		t.Fatalf("rejected updates changed the geometry to %+v", unchanged)
	}
	check(t, card.SetAttachmentOptions(&AttachmentOptions{Vertical: true, MediaAspect: 4}))
	check(t, card.SetAttachmentPreviewRGBA(pixels, 2, 1, 12))
	check(t, a.Step(.016))
	flat, err := a.Bounds(card)
	check(t, err)
	if flat.Height >= wide.Height-20 {
		t.Fatalf("aspect change should flatten the preview, got %+v", flat)
	}
	check(t, card.ClearAttachmentPreview())
	check(t, a.Step(.016))
	textOnly, err := a.Bounds(card)
	check(t, err)
	if textOnly.Height >= flat.Height-20 {
		t.Fatalf("clearing the preview should collapse its slot, got %+v", textOnly)
	}
	check(t, card.SetAttachmentOptions(nil))
	check(t, card.SetText("line\nbreak"))
	check(t, card.Remove())
	if card.ClearAttachmentPreview() == nil {
		t.Fatal("cleared a removed Attachment")
	}
}

func TestAttachmentActions(t *testing.T) {
	a := app(t)
	file := Attachment("report", "Report.pdf", "Ready to review").VisualSize(220, 0).
		AttachmentStatus(AttachmentComplete).AttachmentActions(AttachmentAllActions)
	button := Button("other").Text("Refresh")
	root := Column("root").GapUnits(3).Children(file, button)
	supported, err := a.SupportsAttachmentActions()
	check(t, err)
	if supported == (os.Getenv("CUI_TEST_LEGACY_ATTACHMENT") == "1") {
		t.Fatalf("unexpected capability: %t", supported)
	}
	if !supported {
		if err := a.Mount(root); !errors.Is(err, ErrAttachmentActionsUnavailable) {
			t.Fatalf("old provider mount: %v", err)
		}
		check(t, file.SetAttachmentActions(0))
	}
	check(t, a.Mount(root))
	check(t, a.Step(.016))
	click := func(node *Node) {
		t.Helper()
		bounds, err := a.Bounds(node)
		check(t, err)
		for _, phase := range []PointerPhase{PointerDown, PointerUp} {
			check(t, a.QueuePointer(phase, bounds.X+bounds.Width/2, bounds.Y+bounds.Height/2))
		}
	}
	press := func(key Key) {
		t.Helper()
		check(t, a.QueueKey(KeyDown, key, 0, false))
		check(t, a.QueueKey(KeyUp, key, 0, false))
	}
	click(button)
	check(t, a.Step(.016))
	if !supported {
		if _, ok, err := a.PollComponentNotificationV1(); ok || !errors.Is(err, ErrAttachmentActionsUnavailable) {
			t.Fatalf("old provider typed poll: ok=%t err=%v", ok, err)
		}
		got, ok, err := a.PollValueNotificationV1()
		check(t, err)
		if !ok || got.Kind != ValueNotificationActivationV1 || got.Node != button {
			t.Fatalf("unsupported poll consumed legacy event: %+v", got)
		}
		return
	}
	got, ok, err := a.PollComponentNotificationV1()
	check(t, err)
	if !ok || got.Value == nil || got.Value.Kind != ValueNotificationActivationV1 || got.Value.Node != button || got.AttachmentAction != nil {
		t.Fatalf("ordinary event: %+v", got)
	}
	click(file)
	check(t, a.Step(.016))
	got, ok, err = a.PollComponentNotificationV1()
	check(t, err)
	opened := got.AttachmentAction
	if !ok || got.Value != nil || opened == nil || opened.Action != AttachmentOpen ||
		opened.Part != AttachmentPartCard || opened.Source != AttachmentSourcePointer ||
		opened.EventIndex == nil || *opened.EventIndex != 1 || opened.Frame == 0 || opened.Node != file {
		t.Fatalf("typed Open: %+v", opened)
	}
	if err := file.SetAttachmentActions(AttachmentActions(8)); err == nil {
		t.Fatal("accepted unknown action bit")
	}
	press(Enter)
	check(t, a.Step(.016))
	legacy, ok, err := a.PollValueNotificationV1()
	check(t, err)
	if !ok || legacy.Kind != ValueNotificationLegacyV1 || legacy.Legacy.Value != float64(AttachmentOpen) {
		t.Fatalf("older value API: %+v", legacy)
	}
	press(Tab)
	check(t, a.Step(.016))
	press(Enter)
	check(t, a.Step(.016))
	got, ok, err = a.PollComponentNotificationV1()
	check(t, err)
	discard := got.AttachmentAction
	if !ok || discard == nil || discard.Action != AttachmentRemove || discard.Part != AttachmentPartRemove ||
		discard.Source != AttachmentSourceKeyboard || discard.EventIndex == nil || *discard.EventIndex != 0 {
		t.Fatalf("typed Remove: %+v", discard)
	}
	check(t, file.SetAttachmentActions(0))
	click(file)
	check(t, a.Step(.016))
	if _, ok, err := a.PollComponentNotificationV1(); ok || err != nil {
		t.Fatalf("cleared actions: ok=%t err=%v", ok, err)
	}
	check(t, file.Remove())
	if opened.Action != AttachmentOpen || *opened.EventIndex != 1 || opened.Handle != discard.Handle || opened.Frame >= discard.Frame {
		t.Fatal("polling, clearing or removing changed copied evidence")
	}
}

func TestAttachmentActionCallbacks(t *testing.T) {
	a := app(t)
	var notices []AttachmentActionNotificationV1
	var order []string
	status := Label("Ready")
	file := Attachment("report", "Report.pdf", "Ready to review").VisualSize(220, 0).
		AttachmentStatus(AttachmentComplete).AttachmentActions(AttachmentOpen).
		OnAttachmentAction(func(event AttachmentActionNotificationV1) {
			order = append(order, "attachment")
			notices = append(notices, event)
			check(t, status.SetText("Preview requested"))
		})
	supported, err := a.SupportsAttachmentActions()
	check(t, err)
	if !supported {
		t.Skip("provider predates the Attachment action callback API")
	}
	button := Button("refresh").Text("Refresh").OnClick(func(Event) { order = append(order, "refresh") })
	grid := Button("grid").Text("Grid").OnClick(func(Event) { order = append(order, "grid") })
	group := ButtonGroup("layout").Children(grid).ButtonGroupSelection(ButtonGroupSingle).
		OnButtonGroupChange(func(event ButtonGroupChange) {
			if !slices.Equal(event.SelectedButtons, []*Node{grid}) {
				t.Fatalf("unexpected ButtonGroup selection: %+v", event)
			}
			order = append(order, "layout")
		})
	check(t, a.Mount(Column("root").Children(file, button, group, status)))
	check(t, a.Step(.016))
	press(t, a, file)
	queueAttachmentKey(t, a, Enter)
	press(t, a, button)
	press(t, a, grid)
	if len(order) != 0 {
		t.Fatal("Step invoked an Attachment handler")
	}
	dispatchEdits(t, a, 5)
	if !slices.Equal(order, []string{"attachment", "attachment", "refresh", "grid", "layout"}) {
		t.Fatalf("unexpected dispatch order: %v", order)
	}
	dispatchEdits(t, a, 0)
	first, second := notices[0], notices[1]
	if first.EventIndex == nil || *first.EventIndex != 1 || first.Source != AttachmentSourcePointer ||
		second.EventIndex == nil || *second.EventIndex != 0 || second.Source != AttachmentSourceKeyboard ||
		first.Frame == 0 || first.Frame >= second.Frame || first.Handle == (Handle{}) || first.Handle != second.Handle {
		t.Fatalf("unexpected action evidence: %+v %+v", first, second)
	}
	for _, notice := range notices {
		if notice.Node != file || notice.Action != AttachmentOpen || notice.Part != AttachmentPartCard {
			t.Fatalf("unexpected action: %+v", notice)
		}
	}
	value, err := a.Text(status)
	check(t, err)
	if value != "Preview requested" {
		t.Fatalf("callback failed to update the UI: %q", value)
	}

	press(t, a, file)
	typed, ok, err := a.PollComponentNotificationV1()
	check(t, err)
	if !ok || typed.AttachmentAction == nil || typed.AttachmentAction.Action != AttachmentOpen {
		t.Fatalf("manual typed poll: %+v", typed)
	}
	press(t, a, file)
	legacy, ok, err := a.PollEvent()
	check(t, err)
	if !ok || legacy.Type != 1 || legacy.Node != file || legacy.Value != float64(AttachmentOpen) {
		t.Fatalf("manual legacy poll: %+v", legacy)
	}
	dispatchEdits(t, a, 0)
	if len(notices) != 2 {
		t.Fatal("manual poll invoked an Attachment handler")
	}
	check(t, a.Close())
	if file.attachmentActionHandler != nil || *first.EventIndex != 1 || *second.EventIndex != 0 {
		t.Fatal("shutdown retained a handler or changed copied evidence")
	}
}

func TestAttachmentActionCallbacksLifetime(t *testing.T) {
	a := app(t)
	supported, err := a.SupportsAttachmentActions()
	check(t, err)
	if !supported {
		t.Skip("provider predates the Attachment action callback API")
	}
	calls := 0
	card := Attachment("report", "Report.pdf", "Ready").VisualSize(220, 0)
	clear := func(event AttachmentActionNotificationV1) {
		calls++
		check(t, event.Node.SetAttachmentActionHandler(nil))
	}
	enable := Button("enable").Text("Enable handler").OnClick(func(Event) {
		check(t, card.SetAttachmentActionHandler(clear))
	})
	check(t, a.Mount(Column("root").Children(enable, card)))
	check(t, a.Step(.016))

	check(t, card.SetAttachmentActions(AttachmentOpen))
	press(t, a, enable)
	press(t, a, card)
	dispatchEdits(t, a, 2)
	if calls != 0 {
		t.Fatal("handler registered in the middle of dispatch saw a record from that drain")
	}
	press(t, a, card)
	press(t, a, card)
	check(t, card.SetAttachmentActions(0))
	dispatchEdits(t, a, 2)
	if calls != 1 || card.attachmentActionHandler != nil {
		t.Fatal("queued activation was lost or clearing the handler did not take effect")
	}

	var saved AttachmentActionNotificationV1
	check(t, card.SetAttachmentActionHandler(func(event AttachmentActionNotificationV1) {
		calls++
		saved = event
		check(t, event.Node.Remove())
	}))
	press(t, a, card)
	dispatchEdits(t, a, 0)
	check(t, card.SetAttachmentActions(AttachmentOpen))
	press(t, a, card)
	press(t, a, card)
	dispatchEdits(t, a, 1)
	if calls != 2 || !card.removed || card.attachmentActionHandler != nil ||
		saved.Node != card || saved.Action != AttachmentOpen || saved.EventIndex == nil || *saved.EventIndex != 1 {
		t.Fatalf("removal or copied event lifetime failed: %+v", saved)
	}
}

func TestAttachmentActionCallbacksProvider(t *testing.T) {
	a := app(t)
	supported, err := a.SupportsAttachmentActions()
	check(t, err)
	handler := func(AttachmentActionNotificationV1) { t.Fatal("a passive card activated") }
	card := Attachment("report", "Report.pdf", "Passive").VisualSize(220, 0).OnAttachmentAction(handler)
	root := Column("root").Children(card)
	if err := Label("Wrong kind").SetAttachmentActionHandler(handler); err == nil {
		t.Fatal("accepted action handler on a Label")
	}
	if !supported {
		if err := a.Mount(root); !errors.Is(err, ErrAttachmentActionsUnavailable) || a.root != nil || len(a.nodes) != 0 {
			t.Fatalf("unsupported handler should fail before mount: %v", err)
		}
		check(t, card.SetAttachmentActionHandler(nil))
	}
	check(t, a.Mount(root))
	if !supported {
		if err := card.SetAttachmentActionHandler(handler); !errors.Is(err, ErrAttachmentActionsUnavailable) ||
			card.attachmentActionHandler != nil || a.attachmentActionEvents {
			t.Fatalf("unsupported mounted registration changed the handler: %v", err)
		}
	}
	check(t, a.Step(.016))
	press(t, a, card)
	dispatchEdits(t, a, 0)
}

func queueAttachmentKey(t *testing.T, a *App, key Key) {
	t.Helper()
	check(t, a.QueueKey(KeyDown, key, 0, false))
	check(t, a.QueueKey(KeyUp, key, 0, false))
	check(t, a.Step(.016))
}
