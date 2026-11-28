// Build a deployment review with a summary of applied selections.
use cui_builders::*;
use std::{cell::Cell, rc::Rc};

fn main() -> Result<()> {
    let font = std::env::args().nth(1);
    let mut app = match &font {
        Some(font) => App::sdl(560., 480., "Deployment review", font)?,
        None => App::headless(560., 480.)?,
    };
    if !app.supports_selection_change_callbacks() {
        return Err(Error::SELECTION_CHANGE_CALLBACKS_UNAVAILABLE);
    }
    let root = app
        .build_root(Kind::Column, "deployment")?
        .gap_units(2.)?
        .finish();
    app.build_child(root, Kind::Label, "heading")?
        .text("Deployment review")?;
    let mut applied = Vec::new();
    let mut controls = Vec::new();
    for (kind, key, title, entries) in [
        (
            Kind::RadioGroup,
            "environment",
            "Environment",
            ["Staging", "Production"],
        ),
        (
            Kind::Select,
            "rollout",
            "Rollout",
            ["Canary", "Full rollout"],
        ),
        (Kind::Stepper, "stage", "Stage", ["Prepare", "Review"]),
    ] {
        app.build_child(root, Kind::Label, &format!("{key}-label"))?
            .text(title)?;
        let owner = app.child(root, kind, key)?;
        let first = app
            .build_child(owner, Kind::Item, &format!("{key}-first"))?
            .text(entries[0])?
            .finish();
        let second = app
            .build_child(owner, Kind::Item, &format!("{key}-second"))?
            .text(entries[1])?
            .finish();
        app.select(owner, first)?;
        let selected = Rc::new(Cell::new(entries[0]));
        let update = selected.clone();
        app.on_selection_change(owner, move |event| {
            update.set(match event.selection.node {
                Some(node) if node == first => entries[0],
                Some(node) if node == second => entries[1],
                _ => "No selection",
            });
        })?;
        applied.push(selected);
        controls.push((owner, second));
    }
    let summary = app.child(root, Kind::Label, "summary")?;
    let mut displayed = String::new();
    let mut update = |app: &mut App| -> Result<()> {
        let next = format!(
            "{} · {} · {}",
            applied[0].get(),
            applied[1].get(),
            applied[2].get()
        );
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
    for node in [controls[0].1, controls[1].0, controls[1].1] {
        let bounds = app.bounds(node)?;
        click(&mut app, bounds)?;
    }
    let step = app.numeric_part_bounds(controls[2].0, 2)?;
    click(&mut app, step)?;
    assert_eq!(app.dispatch()?, 3);
    update(&mut app)?;
    app.step(0.)?;
    let text = app.editable_text(summary)?;
    assert_eq!(text, "Production · Full rollout · Review");
    assert!(app.bounds(summary)?.width > 0.);
    println!("{text}");
    Ok(())
}

fn click(app: &mut App, rect: Rect) -> Result<()> {
    let x = rect.x + rect.width / 2.;
    let y = rect.y + rect.height / 2.;
    app.pointer(Phase::Down, x, y)?;
    app.pointer(Phase::Up, x, y)?;
    app.step(0.016)
}
