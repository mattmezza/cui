// Update a workspace summary when a preference changes.
use cui_builders::*;
use std::{cell::Cell, rc::Rc};

fn main() -> Result<()> {
    let font = std::env::args().nth(1);
    let mut app = match &font {
        Some(font) => App::sdl(440., 240., "Workspace preferences", font)?,
        None => App::headless(440., 240.)?,
    };
    let root = app
        .build_root(Kind::Column, "preferences")?
        .gap_units(2.)?
        .finish();
    app.build_child(root, Kind::Label, "title")?
        .text("Workspace preferences")?;
    let values = Rc::new(Cell::new([false; 3]));
    let mut controls = Vec::new();
    let preferences = [
        (Kind::Checkbox, "Weekly digest"),
        (Kind::Switch, "Sync preferences"),
        (Kind::Toggle, "Compact layout"),
    ];
    for (index, (kind, label)) in preferences.into_iter().enumerate() {
        let values = values.clone();
        controls.push(
            app.build_child(root, kind, label)?
                .text(label)?
                .on_boolean_change(move |event| {
                    let mut current = values.get();
                    current[index] = event.value;
                    values.set(current);
                })?
                .finish(),
        );
    }
    let status = app
        .build_child(root, Kind::Label, "summary")?
        .text("0 of 3 enabled")?
        .finish();
    let mut last = 0;
    let mut update = |app: &mut App| -> Result<()> {
        let enabled = values.get().into_iter().filter(|value| *value).count();
        if enabled != last {
            app.text(status, &format!("{enabled} of 3 enabled"))?;
            last = enabled;
        }
        Ok(())
    };
    if font.is_some() {
        return app.run_with(update);
    }
    app.step(0.016)?;
    for control in controls {
        let bounds = app.bounds(control)?;
        let x = bounds.x + bounds.width / 2.;
        let y = bounds.y + bounds.height / 2.;
        app.pointer(Phase::Down, x, y)?;
        app.pointer(Phase::Up, x, y)?;
        app.step(0.016)?;
    }
    assert_eq!(app.dispatch()?, 3);
    update(&mut app)?;
    assert_eq!(app.editable_text(status)?, "3 of 3 enabled");
    println!("Workspace preferences updated");
    Ok(())
}
