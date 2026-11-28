"""Export a report with a primary action and a menu of typed format commands."""
import argparse

from cui_bridge import App, column, dropdown_button, label, item


def build_workspace(app):
    if not app.supports_menu_command_notifications():
        raise RuntimeError("This example requires typed Menu commands")

    status = label("Quarterly report is ready")
    csv = item("csv", "CSV")
    json = item("json", "JSON")
    export = dropdown_button("export", "Export CSV").children(csv, json)
    current_format = "CSV"
    history = []

    def export_report():
        message = f"Exported Quarterly report as {current_format}"
        status.label(message)
        history[:] = [message]
        print(message)

    def command(event):
        nonlocal current_format
        if event.command_node is csv:
            current_format = "CSV"
        elif event.command_node is json:
            current_format = "JSON"
        else:
            return
        export.label(f"Export {current_format}")
        export_report()

    export.on_click(lambda _event: export_report()).on_menu_command(command)
    app.mount(column().gap(12).children(label("Reports workspace"), export, status))
    return export, json, history


def click(app, bounds):
    x, y, width, height = bounds
    for phase in ("down", "up"):
        app.queue_pointer(phase, x + width / 2, y + height / 2)
    app.step()
    app.dispatch()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--font", help="Pass a font to use an SDL-enabled shared bridge.")
    args = parser.parse_args()
    with App(title="Reports workspace", width=640, height=420,
             backend="sdl" if args.font else "none", font_path=args.font) as app:
        export, json, history = build_workspace(app)
        if args.font:
            app.run()
            return
        app.step()
        click(app, app.dropdown_bounds(export, "action"))
        assert history == ["Exported Quarterly report as CSV"]
        click(app, app.dropdown_bounds(export, "menu"))
        click(app, app.bounds(json))
        assert history == ["Exported Quarterly report as JSON"]


if __name__ == "__main__":
    main()
