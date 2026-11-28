//! Run a Reports workspace with a reusable split-button export format.
use cui_builders::*;
use std::{cell::Cell, rc::Rc};

fn main() -> Result<()> {
    let font = std::env::args().nth(1);
    let mut app = match &font {
        Some(font) => App::sdl(640., 420., "Reports", font)?,
        None => App::headless(640., 420.)?,
    };
    let root = app
        .build_root(Kind::Column, "reports")?
        .gap_units(3.)?
        .finish();
    app.build_child(root, Kind::Label, "heading")?
        .text("Reports workspace")?;
    let export = app
        .build_child(root, Kind::DropdownButton, "export")?
        .text("Export CSV")?
        .detail_text("Choose export format")?
        .finish();
    let status = app
        .build_child(root, Kind::Label, "status")?
        .text("Quarterly report is ready")?
        .finish();
    let csv = app
        .build_child(export, Kind::Item, "csv")?
        .text("CSV")?
        .finish();
    let json = app
        .build_child(export, Kind::Item, "json")?
        .text("JSON")?
        .finish();

    let format = Rc::new(Cell::new("CSV"));
    let pending = Rc::new(Cell::new(None));
    let primary_format = format.clone();
    let primary_export = pending.clone();
    app.on_click(export, move || {
        primary_export.set(Some(primary_format.get()))
    })?;
    let menu_export = pending.clone();
    app.on_menu_command(export, move |event| {
        let chosen = match event.command_node {
            Some(node) if node == csv => "CSV",
            Some(node) if node == json => "JSON",
            _ => return,
        };
        format.set(chosen);
        menu_export.set(Some(chosen));
    })?;

    // Apply state captured by callbacks when the App is available again.
    let apply_ui = |app: &mut App| -> Result<()> {
        if let Some(chosen) = pending.take() {
            let message = format!("Exported Quarterly report as {chosen}");
            app.text(export, &format!("Export {chosen}"))?;
            app.text(status, &message)?;
            println!("{message}");
        }
        Ok(())
    };
    if font.is_some() {
        return app.run_with(apply_ui);
    }

    app.step(0.016)?;
    let primary = app.dropdown_part_bounds(export, false)?;
    click(&mut app, primary)?;
    apply_ui(&mut app)?;
    assert_eq!(
        app.editable_text(status)?,
        "Exported Quarterly report as CSV"
    );
    let trigger = app.dropdown_part_bounds(export, true)?;
    click(&mut app, trigger)?;
    let entry = app.bounds(json)?;
    click(&mut app, entry)?;
    apply_ui(&mut app)?;
    assert_eq!(
        app.editable_text(status)?,
        "Exported Quarterly report as JSON"
    );
    Ok(())
}

fn click(app: &mut App, rect: Rect) -> Result<()> {
    for phase in [Phase::Down, Phase::Up] {
        app.pointer(phase, rect.x + rect.width / 2., rect.y + rect.height / 2.)?;
    }
    app.frame(0.016)?;
    Ok(())
}
