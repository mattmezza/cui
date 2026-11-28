//! Demonstrate a deployment-region form with typed ComboBox changes.
use cui_builders::*;
use std::{cell::RefCell, rc::Rc};

#[derive(Default)]
struct FormUpdate {
    query: Option<String>,
    destination: Option<&'static str>,
}

fn main() -> Result<()> {
    let font = std::env::args().nth(1);
    let mut app = match &font {
        Some(font) => App::sdl(520., 320., "Deployment region", font)?,
        None => App::headless(520., 320.)?,
    };
    if !app.supports_combobox_notifications() {
        return Err(Error::COMBOBOX_NOTIFICATIONS_UNAVAILABLE);
    }

    let root = app
        .build_root(Kind::Column, "deployment")?
        .gap_units(2.)?
        .finish();
    app.build_child(root, Kind::Label, "heading")?
        .text("Deployment region")?;
    let region = app
        .build_child(root, Kind::ComboBox, "region")?
        .detail_text("Choose a region")?
        .finish();
    let europe = app
        .build_child(region, Kind::Item, "eu")?
        .text("Europe")?
        .finish();
    let americas = app
        .build_child(region, Kind::Item, "us")?
        .text("Americas")?
        .finish();
    app.select(region, europe)?;
    let filter = app
        .build_child(root, Kind::Label, "filter")?
        .text("Type to filter the regions")?
        .finish();
    let destination = app
        .build_child(root, Kind::Label, "destination")?
        .text("Deploying to Europe")?
        .finish();

    let pending = Rc::new(RefCell::new(FormUpdate::default()));
    let update = pending.clone();
    app.on_combobox_change(region, move |event| {
        let mut update = update.borrow_mut();
        match event.reason {
            ComboBoxChangeReason::Query => update.query = Some(event.query().to_owned()),
            ComboBoxChangeReason::Selection if event.selected_node == Some(americas) => {
                update.destination = Some("Americas");
            }
            ComboBoxChangeReason::Selection if event.selected_node == Some(europe) => {
                update.destination = Some("Europe");
            }
            ComboBoxChangeReason::Selection => {}
        }
    })?;
    let apply_ui = |app: &mut App| -> Result<()> {
        let update = std::mem::take(&mut *pending.borrow_mut());
        if let Some(query) = update.query {
            if query.is_empty() {
                app.text(filter, "Showing all regions")?;
            } else {
                app.text(filter, &format!("Filtering regions for {query}"))?;
            }
        }
        if let Some(name) = update.destination {
            app.text(destination, &format!("Deploying to {name}"))?;
        }
        Ok(())
    };

    if font.is_some() {
        return app.run_with(apply_ui);
    }
    app.step(0.016)?;
    let bounds = app.bounds(region)?;
    let x = bounds.x + bounds.width / 2.;
    let y = bounds.y + bounds.height / 2.;
    app.pointer(Phase::Down, x, y)?;
    app.pointer(Phase::Up, x, y)?;
    app.step(0.016)?;
    app.queue_text("Am")?;
    app.key(true, Key::Enter, 0, false)?;
    app.step(0.016)?;
    assert_eq!(app.dispatch()?, 2);
    apply_ui(&mut app)?;
    let message = app.editable_text(destination)?;
    assert_eq!(message, "Deploying to Americas");
    println!("{message}");
    Ok(())
}
