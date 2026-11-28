"""Build a release draft with a live preview. Pass a font for a native window."""
import sys

import cui_bridge as cui


def release_draft(app):
    if not app.supports_text_change_callbacks():
        raise RuntimeError("The release draft needs V1 text notifications.")

    title = cui.input("title").placeholder("Release title")
    audience = cui.input_group("audience").detail("Audience")
    notes = cui.textarea("notes").textarea_layout(width=420, rows=3)
    snippet = cui.editor("snippet").visual_size(420, 112)
    summary = cui.label("Draft is empty")
    preview = {}

    def update_preview(event: cui.TextChangeNotificationV1):
        preview[event.node] = event.text
        heading = preview.get(title, "") or "Untitled release"
        recipient = preview.get(audience, "") or "Everyone"
        words = len(preview.get(notes, "").split())
        has_example = bool(preview.get(snippet))
        summary.label(f"{heading} · {recipient} · {words} note words"
                      + (" · Example included" if has_example else ""))

    fields = (title, audience, notes, snippet)
    for field in fields:
        field.on_text_change(update_preview)

    app.mount(cui.column().gap(8).children(
        cui.label("Release draft"),
        cui.label("Title"), title,
        cui.label("Audience"), audience,
        cui.label("Notes"), notes,
        cui.label("Code example"), snippet,
        summary,
    ))
    return fields, preview, summary


def main():
    font = sys.argv[1] if len(sys.argv) > 1 else None
    with cui.App(title="Release draft", backend="sdl" if font else "none",
                 font_path=font, width=560, height=580) as app:
        fields, preview, summary = release_draft(app)
        if font:
            app.run()
            return

        app.step()
        drafts = ("Café update", "Maintainers", "New release notes", "make build")
        for field, draft in zip(fields, drafts):
            x, y, _, _ = app.bounds(field)
            app.queue_pointer("down", x + 6, y + 6)
            app.queue_pointer("up", x + 6, y + 6)
            app.step()
            app.queue_text(draft)
            app.step()
        assert app.dispatch() == 4
        assert [preview[field] for field in fields] == list(drafts)
        app.step()
        assert app.bounds(summary)[2] > 0
        print("Release draft preview updated")


if __name__ == "__main__":
    main()
