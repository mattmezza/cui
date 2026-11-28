"""Edit a report and publish it through a dialog with typed callbacks."""
import argparse

from cui_bridge import (App, DialogCloseNotificationV1, button, column, dialog,
                        dialog_slot, input, label)


def build_workspace(app):
    if not (app.supports_dialog_action_notifications() and app.supports_dialog_close_notifications()):
        raise RuntimeError("This example requires typed Dialog actions and close causes")

    name = input("report-name", "Quarterly report")
    status = label("Draft ready to edit", key="status")
    confirmation = dialog("publish", "Publish this report?").dialog_options(centered=True)

    def activated(event):
        print(f"Footer action {event.role} via {event.source or 'unknown source'}")

    def dismissed(event):
        if event.result == 1:
            message = f"Published {name.current_text()}"
        elif isinstance(event, DialogCloseNotificationV1) and event.cause == "escape":
            message = "Draft kept after Escape"
        else:
            message = "Draft kept"
        status.label(message)
        print(message)

    confirm = button("Confirm").variant("primary").dialog_action("confirm").on_dialog_action(activated)
    cancel = button("Cancel").dialog_action("cancel")
    confirmation.detail("The report title will be published as shown in the workspace.")
    confirmation.children(dialog_slot("actions", "footer").children(cancel, confirm))
    confirmation.on_close_notification(dismissed)
    publish = button("Publish report").on_click(lambda _event: confirmation.open())
    app.mount(column().gap(12).children(label("Reports workspace"), name, publish, status, confirmation))
    return publish, confirm


def click(app, widget):
    x, y, width, height = app.bounds(widget)
    for phase in ("down", "up"):
        app.queue_pointer(phase, x + width / 2, y + height / 2)
    app.step()
    app.dispatch()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--font", help="Path to a font for an SDL window. Omit to run headless.")
    args = parser.parse_args()
    with App(title="Reports workspace", width=640, height=420,
             backend="sdl" if args.font else "none", font_path=args.font) as app:
        publish, confirm = build_workspace(app)
        if args.font:
            app.run()
            return
        app.step()
        click(app, publish)
        app.step()
        click(app, confirm)
        click(app, publish)
        app.step()
        app.queue_key("down", "escape")
        app.queue_key("up", "escape")
        app.step()
        app.dispatch()


if __name__ == "__main__":
    main()
