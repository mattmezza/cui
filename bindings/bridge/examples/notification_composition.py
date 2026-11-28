"""Run a Reports workspace with notification actions and optional review details."""
import argparse

from cui_bridge import (App, CornerRadii, NotificationCardStyle, NotificationCloseStyle, ShadowPart,
                        ShadowPreset, alert, button, checkbox, collapsible, column, group_box, label,
                        notification, notification_slot, rating)


def tap(app, widget):
    tap_bounds(app, app.bounds(widget))


def tap_bounds(app, bounds):
    x, y, width, height = bounds
    assert width > 0 and height > 0
    for phase in ("down", "up"):
        app.queue_pointer(phase, x + width / 2, y + height / 2)
    app.step()
    app.dispatch()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--font", help="TTF or OTF font for the interactive SDL window")
    args = parser.parse_args()
    status = label("No report selected")
    updates = []
    card = notification("draft-ready", "Weekly report ready").detail(
        "Your team's draft is ready for feedback."
    )

    def show_status(message):
        if not args.font:
            updates.append(message)
        status.label(message)

    def archive_report(_event):
        show_status("Archived the weekly report")
        card.open(False)

    pin = checkbox("pin-draft", "Pin this draft").on_change(
        lambda event: show_status("Draft pinned" if event.checked else "Draft unpinned")
    )
    review = button("review").primary().label("Review").on_click(
        lambda _event: show_status("Reviewing the weekly report")
    )
    archive = button("archive").outline().label("Archive").on_click(archive_report)
    body = notification_slot("draft-content", "body").gap(6).children(
        label("Visibility · Private"), pin
    )
    draft_rating = rating("draft-rating", "Rate this draft").total(3).on_scalar_change(
        lambda event: show_status(f"Draft rated {event.value:g} of 3")
    )
    summary = alert("checks-summary", "Checks passed").detail("Ready to publish.")
    checks = group_box("checks", "Checks").children(summary, draft_rating)
    details = collapsible("review-details", "Review details").children(checks)
    card.children(
        body,
        notification_slot("draft-actions", "actions").gap(6).children(review, archive),
    ).open()
    reports = column("reports").gap(12).children(
        label("Reports workspace"),
        status,
        button("show-draft").label("Show draft").on_click(lambda _event: card.open()),
        card,
    )

    options = {"width": 360, "height": 480, "title": "Reports workspace"}
    if args.font:
        options.update(backend="sdl", font_path=args.font)
    with App(**options) as app:
        if not app.supports_notification_slots():
            parser.error("this example requires a bridge with Notification slots")
        expanded = all(app.supports_notification_slot_kind(widget.kind)
                       for widget in (details, checks, summary, draft_rating))
        if expanded:
            body.children(details)
        if app.supports_notification_card_style():
            card.set_card_style(NotificationCardStyle(
                border_rgba=0x8a9cb4ff, border_width=2, corners=CornerRadii(10, 10, 10, 10)
            ))
        if app.supports_notification_close_style():
            card.set_close_style(NotificationCloseStyle(
                hover_rgba=0x8a9cb433, pressed_rgba=0x8a9cb455,
                cursor="pointer", focus_mode="outer-ring", corners=CornerRadii(5, 5, 5, 5),
            ))
        app.mount(reports)
        if card.shadow_target(ShadowPart.MAIN).supported:
            card.part_shadow_preset(ShadowPart.CARD, ShadowPreset.MD, CornerRadii(10, 10, 10, 10))
        if args.font:
            app.run()
            return
        app.step(.4)
        app.step()
        tap(app, pin)
        tap(app, review)
        if expanded:
            tap(app, details)
            # Rating star part indices start at 10.
            tap_bounds(app, app.numeric_part_bounds(draft_rating, 11))
        assert card.is_open()
        tap(app, archive)
        app.step(.4)
        assert not card.is_open()
    expected = ["Draft pinned", "Reviewing the weekly report"]
    if expanded:
        expected.append("Draft rated 2 of 3")
    assert updates == [*expected, "Archived the weekly report"]
    print(updates[-1])


if __name__ == "__main__":
    main()
