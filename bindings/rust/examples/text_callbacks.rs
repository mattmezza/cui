// Build a release draft with a live summary of four retained text fields.
use cui_builders::*;
use std::{cell::RefCell, rc::Rc};

fn main() -> Result<()> {
    let font = std::env::args().nth(1);
    let mut app = match &font {
        Some(font) => App::sdl(560., 580., "Release draft", font)?,
        None => App::headless(560., 580.)?,
    };
    if !app.supports_text_change_callbacks() {
        return Err(Error::TEXT_CHANGE_CALLBACKS_UNAVAILABLE);
    }
    let root = app
        .build_root(Kind::Column, "release")?
        .gap_units(2.)?
        .finish();
    app.build_child(root, Kind::Label, "heading")?
        .text("Release draft")?;
    app.build_child(root, Kind::Label, "title-label")?
        .text("Title")?;
    let title = app
        .build_child(root, Kind::Input, "title")?
        .placeholder("Release title")?
        .finish();
    app.build_child(root, Kind::Label, "audience-label")?
        .text("Audience")?;
    let audience = app
        .build_child(root, Kind::InputGroup, "audience")?
        .detail_text("Audience")?
        .finish();
    app.build_child(root, Kind::Label, "notes-label")?
        .text("Notes")?;
    let notes = app
        .build_child(root, Kind::Textarea, "notes")?
        .textarea_layout(Some(TextareaLayout {
            width: 420.,
            rows: 3,
            ..Default::default()
        }))?
        .finish();
    app.build_child(root, Kind::Label, "snippet-label")?
        .text("Code example")?;
    let snippet = app
        .build_child(root, Kind::Editor, "snippet")?
        .detail_text("c")?
        .visual_size(420., 112.)?
        .finish();
    let summary = app.child(root, Kind::Label, "summary")?;
    let fields = [title, audience, notes, snippet];
    let draft = Rc::new(RefCell::new(<[String; 4]>::default()));
    for (index, node) in fields.into_iter().enumerate() {
        let draft = draft.clone();
        app.on_text_change(node, move |event| {
            draft.borrow_mut()[index] = event.text().to_owned();
        })?;
    }
    let mut displayed = String::new();
    let mut update = |app: &mut App| -> Result<()> {
        let draft = draft.borrow();
        let title = fallback(&draft[0], "Untitled release");
        let audience = fallback(&draft[1], "Everyone");
        let words = draft[2].split_whitespace().count();
        let snippet = if draft[3].is_empty() {
            ""
        } else {
            " · Example included"
        };
        let next = format!("{title} · {audience} · {words} note words{snippet}");
        if displayed != next {
            app.text(summary, &next)?;
            displayed = next;
        }
        Ok(())
    };
    update(&mut app)?;
    if font.is_some() {
        return app.run_with(update);
    }
    app.step(0.)?;
    for (field, text) in fields.into_iter().zip([
        "Café update",
        "Maintainers",
        "New release notes",
        "make build",
    ]) {
        let bounds = app.bounds(field)?;
        app.pointer(Phase::Down, bounds.x + 6., bounds.y + 6.)?;
        app.pointer(Phase::Up, bounds.x + 6., bounds.y + 6.)?;
        app.step(0.016)?;
        app.queue_text(text)?;
        app.step(0.016)?;
    }
    assert_eq!(app.dispatch()?, 4);
    update(&mut app)?;
    assert_eq!(
        app.editable_text(summary)?,
        "Café update · Maintainers · 3 note words · Example included"
    );
    println!("Release draft preview updated");
    Ok(())
}

fn fallback<'a>(text: &'a str, when_empty: &'a str) -> &'a str {
    if text.is_empty() {
        when_empty
    } else {
        text
    }
}
