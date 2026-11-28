"""Show an Attachment with Open, Remove and Retry handlers."""
import argparse

from cui_bridge import App, attachment, column, label


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--font", help="Pass a font to use an SDL-enabled shared bridge.")
    args = parser.parse_args()
    with App(title="Upload workspace", width=480, height=300,
             backend="sdl" if args.font else "none", font_path=args.font) as app:
        card = (attachment("report", "Quarterly report.pdf")
                .detail("Upload failed").attachment_status("failed"))
        last_action = None
        supported = app.supports_attachment_actions()
        status = label("Select a file action" if supported else "File actions require a newer bridge")

        def handle_action(event):
            nonlocal last_action
            last_action = event.action
            status.label(f"Requested {event.action} for Quarterly report.pdf")
            print(event.action, event.part, event.source, event.frame_sequence)

        if supported:
            card.attachment_actions(open=True, remove=True, retry=True).on_attachment_action(handle_action)
        app.mount(column().gap(12).children(label("Upload workspace"), card, status))
        if args.font:
            app.run()
            return
        app.step()
        app.step()
        if not supported:
            print("This bridge supports Attachment presentation only.")
            return

        for expected in ("open", "retry", "remove"):
            app.queue_key("down", "tab")
            app.queue_key("up", "tab")
            app.step()
            app.queue_key("down", "enter")
            app.queue_key("up", "enter")
            app.step()
            assert app.dispatch() == 1
            assert last_action == expected


if __name__ == "__main__":
    main()
