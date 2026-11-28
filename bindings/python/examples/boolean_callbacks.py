"""Show applied preferences in a native window. Omit the font for a headless run."""
import sys

import cui_bridge as cui


def workspace_preferences(app):
    if not app.supports_boolean_change_callbacks():
        raise RuntimeError("Workspace preferences requires V1 bridge notifications.")

    digest = cui.checkbox("digest", "Weekly digest")
    sync = cui.switch("sync", "Sync preferences")
    compact = cui.toggle("compact", "Compact layout")
    current = {digest: False, sync: False, compact: False}
    status = cui.label("No preferences enabled")

    def update(event: cui.BooleanChangeNotificationV1):
        current[event.node] = event.value
        enabled = sum(current.values())
        status.label(f"Preferences enabled: {enabled} of {len(current)}")

    for control in current:
        control.on_boolean_change(update)
    app.mount(cui.column().gap(10).children(
        cui.label("Workspace preferences"), digest, sync, compact, status,
    ))
    return digest, sync, compact, current


def main():
    font = sys.argv[1] if len(sys.argv) > 1 else None
    with cui.App(title="Workspace preferences", backend="sdl" if font else "none",
                 font_path=font, width=440, height=240) as app:
        digest, sync, compact, current = workspace_preferences(app)
        if font:
            app.run()
            return
        app.step()
        for control in (digest, sync, compact):
            x, y, width, height = app.bounds(control)
            app.queue_pointer("down", x + width / 2, y + height / 2)
            app.queue_pointer("up", x + width / 2, y + height / 2)
            app.step()
        assert app.dispatch() == 3
        assert all(current.values())
        print("All workspace preferences enabled")


if __name__ == "__main__":
    main()
