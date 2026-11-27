//! Headless by default. Set CUI_FONT to open the SDL notes app.
use cui_builders::{App, Kind, Result, TextareaLayout};

fn main() -> Result<()> {
    let font = std::env::var("CUI_FONT")
        .ok()
        .filter(|path| !path.is_empty());
    let mut app = match &font {
        Some(path) => App::sdl(640., 420., "Notes", path)?,
        None => App::headless(640., 420.)?,
    };
    let root = app.build_root(Kind::Column, "root")?.gap_px(12.)?.finish();
    app.build_child(root, Kind::Label, "heading")?
        .text("Notes")?;
    let supported = app.supports_textarea_layout();
    let mut notes = app.build_child(root, Kind::Textarea, "notes")?;
    if supported {
        notes = notes
            .detail_text("Write a note")?
            .textarea_layout(Some(TextareaLayout {
                width: -1.,
                min_rows: 3,
                max_rows: 8,
                auto_grow: true,
                no_indent: true,
                ..Default::default()
            }))?;
    }
    notes.on_change_event(|event| {
        println!(
            "Notes now contain {} characters",
            event.text.chars().count()
        );
    })?;
    app.build_child(root, Kind::Label, "topic-label")?
        .text("Topic")?;
    app.child(root, Kind::Input, "topic")?;
    if font.is_some() {
        app.run()?;
    } else {
        app.step(1. / 60.)?;
    }
    Ok(())
}
