"""Build a headless workspace and update its status from typed close causes."""
from cui_bridge import App, DialogCloseNotificationV1, column, dialog, label


def main():
    with App(title="Reports", width=560, height=360) as app:
        if not app.supports_dialog_close_notifications():
            raise RuntimeError("This example requires typed Dialog close notifications")

        status = label("Editing quarterly report")
        settings = (dialog("settings", "Report settings")
                    .detail("Changes here apply to the current draft.")
                    .dialog_options(centered=True)
                    .children(label("Visibility: private")))
        app.mount(column().gap(12).children(label("Reports workspace"), status, settings))

        def read_close(message):
            closed, = app.poll_dialog_notifications_v1()
            assert isinstance(closed, DialogCloseNotificationV1)
            assert closed.node is settings and not settings.is_open()
            status.label(message[closed.cause])
            print(f"{closed.cause}: {message[closed.cause]}")

        settings.open()
        app.step()
        app.queue_key("down", "escape")
        app.queue_key("up", "escape")
        app.step()
        read_close({"escape": "Settings dismissed. Continue editing."})

        settings.open()
        app.step()
        settings.open(False)
        app.step()
        read_close({"request": "Settings closed by the workspace."})
        app.step()


if __name__ == "__main__":
    main()
