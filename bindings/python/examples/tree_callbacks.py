"""Open a document preview from a Tree using pointer or keyboard input."""
import argparse

from cui_bridge import App, column, item, label, tree


def build_workspace(app):
    if not app.supports_tree_change_notifications() or not app.supports_tree_row_activation():
        raise RuntimeError("This example requires typed Tree changes and invocations")

    folder = item("documents", "Documents").checked(True)
    notes = item("notes", "Release notes").step_status(1)
    roadmap = item("roadmap", "Roadmap").step_status(1)
    overview = item("overview", "Overview")
    files = {
        notes: ("Release notes", "The latest build adds responsive navigation."),
        roadmap: ("Roadmap", "Next up are keyboard and accessibility checks."),
        overview: ("Overview", "This workspace keeps project documents in one place."),
    }
    selection = label("Selected: Documents")
    title = label("Document preview")
    body = label("Choose a file and press Enter or click to open it.")
    opened = []

    def change(event):
        if event.reason == "expansion":
            selection.label("Documents expanded" if event.expanded else "Documents collapsed")
        elif event.selected_node is folder:
            selection.label("Selected: Documents")
        elif event.selected_node in files:
            selection.label(f"Selected: {files[event.selected_node][0]}")

    def activate(event):
        document = files.get(event.node)
        if document is not None:
            name, description = document
            title.label(name)
            body.label(description)
            opened[:] = [event.node]
            print(f"Opened {name}")

    listing = (tree("project-files").children(folder, notes, roadmap, overview).select(folder)
               .on_tree_change(change).on_tree_activate(activate))
    app.mount(column().gap(12).children(label("Project documents"), listing, selection, title, body))
    return notes, opened


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--font", help="Pass a font to use an SDL-enabled shared bridge.")
    args = parser.parse_args()
    with App(title="Project documents", width=600, height=420,
             backend="sdl" if args.font else "none", font_path=args.font) as app:
        notes, opened = build_workspace(app)
        if args.font:
            app.run()
            return
        app.step()
        app.queue_key("down", "tab")
        app.queue_key("up", "tab")
        app.step()
        app.queue_key("down", "down")
        app.queue_key("up", "down")
        app.step()
        assert app.dispatch() == 1  # Selecting a file leaves the preview alone.
        assert opened == []
        app.queue_key("down", "enter")
        app.queue_key("up", "enter")
        app.step()
        assert app.dispatch() == 1
        assert opened == [notes]


if __name__ == "__main__":
    main()
