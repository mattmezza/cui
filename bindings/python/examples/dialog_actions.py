"""Run a headless report UI and inspect its named Footer activation and close."""
from cui_bridge import (
    App, DialogActionNotificationV1, SurfaceCloseNotificationV1,
    alert_dialog, button, column, dialog_slot, label,
)


def main():
    with App(title="Reports", width=560, height=360) as app:
        if not app.supports_dialog_action_notifications():
            raise RuntimeError("This example requires typed Dialog action notifications")

        status = label("Draft report")
        keep = button("Keep editing").outline().dialog_action("cancel")
        publish = button("Publish report").dialog_action("confirm")
        confirmation = (alert_dialog("publish", "Publish this report?")
                        .detail("Readers will see the new version.")
                        .dialog_options(centered=True)
                        .children(dialog_slot("actions", "footer").children(keep, publish)))
        app.mount(column().gap(12).children(label("Quarterly report"), status, confirmation))
        confirmation.open()
        app.step()

        x, y, width, height = app.bounds(publish)
        for phase in ("down", "up"):
            app.queue_pointer(phase, x + width / 2, y + height / 2)
        app.step()

        action, close = app.poll_dialog_action_notifications_v1()
        assert isinstance(action, DialogActionNotificationV1)
        assert action.dialog is confirmation and action.node is publish and action.role == "confirm"
        assert isinstance(close, SurfaceCloseNotificationV1)
        assert close.node is confirmation and close.result == 1
        status.label("Report published")
        app.step()
        print(f"{action.role} via {action.source}. Report published.")


if __name__ == "__main__":
    main()
