"""Run headlessly by default. Pass a font path to open the deployment form."""
import sys

import cui_bridge as cui


def deployment_form(app):
    europe = cui.item("eu", "Europe")
    americas = cui.item("us", "Americas")
    query_status = cui.label("Type to filter the regions")
    selected_status = cui.label("Deploying to Europe")
    names = {europe: "Europe", americas: "Americas"}
    messages = []

    def update_region(event: cui.ComboBoxChangeNotificationV1):
        if event.reason == "query":
            query_status.label(f"Filtering regions for {event.query}" if event.query
                               else "Showing all regions")
        elif event.selected_node in names:
            message = f"Deploying to {names[event.selected_node]}"
            selected_status.label(message)
            messages.append(message)

    region = (cui.combobox("region").detail("Choose a region").children(europe, americas)
              .select(europe).on_combobox_change(update_region))
    app.mount(cui.column().children(
        cui.label("Deployment region"), region, query_status, selected_status,
    ))
    return region, messages


def main():
    font = sys.argv[1] if len(sys.argv) > 1 else None
    with cui.App(backend="sdl" if font else "none", font_path=font, width=520, height=320) as app:
        if not app.supports_combobox_notifications():
            raise SystemExit("The native provider must support typed ComboBox changes.")
        region, messages = deployment_form(app)
        if font:
            app.run()
            return

        app.step()
        x, y, width, height = app.bounds(region)
        x, y = x + width / 2, y + height / 2
        app.queue_pointer("down", x, y)
        app.queue_pointer("up", x, y)
        app.step()
        app.queue_text("Am")
        app.queue_key("down", "enter")
        app.step()
        assert app.dispatch() == 2
        assert messages == ["Deploying to Americas"]
        print(messages[0])


if __name__ == "__main__":
    main()
