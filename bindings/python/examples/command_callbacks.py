"""Build a Reports palette with typed query, selection and confirmation handlers."""
import argparse

from cui_bridge import App, column, command, item, label


def build_workspace(app):
    if not app.supports_command_notifications():
        raise RuntimeError("This example requires typed Command notifications")

    open_recent = item("open", "Open quarterly report")
    export = item("export", "Export report as CSV")
    status = label("Choose a report action")
    query_status = label("Type to filter actions")
    confirmed = []

    def change(event):
        if event.reason == "query":
            query_status.label(f"Searching for {event.query}" if event.query else "Type to filter actions")
        elif event.related_node is export:
            status.label("Export report as CSV selected")
        elif event.related_node is open_recent:
            status.label("Open quarterly report selected")

    def activate(event):
        if event.node is export:
            message = "Quarterly report exported as CSV"
        elif event.node is open_recent:
            message = "Quarterly report opened"
        else:
            return
        status.label(message)
        confirmed[:] = [event.node]
        print(message)

    palette = (command("Report actions").children(open_recent, export)
               .on_command_change(change).on_command_activate(activate))
    app.mount(column().gap(12).children(label("Reports workspace"), palette, query_status, status))
    return export, confirmed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--font", help="Pass a font to use an SDL-enabled shared bridge.")
    args = parser.parse_args()
    with App(title="Reports workspace", width=640, height=420,
             backend="sdl" if args.font else "none", font_path=args.font) as app:
        export, confirmed = build_workspace(app)
        if args.font:
            app.run()
            return
        app.step()
        app.queue_key("down", "tab")
        app.queue_key("up", "tab")
        app.step()
        app.queue_text("export")
        app.step()
        assert app.dispatch() == 2  # Selection, then Query.
        assert confirmed == []
        app.queue_key("down", "enter")
        app.queue_key("up", "enter")
        app.step()
        assert app.dispatch() == 1
        assert confirmed == [export]


if __name__ == "__main__":
    main()
