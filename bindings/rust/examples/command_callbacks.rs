//! Run a Reports workspace with typed Command change and activation handlers.
use cui_builders::*;
use std::{cell::RefCell, rc::Rc};

#[derive(Default)]
struct Updates {
    search: Option<String>,
    status: Option<&'static str>,
    confirmed: Option<Node>,
}

fn main() -> Result<()> {
    let font = std::env::args().nth(1);
    let mut app = match &font {
        Some(font) => App::sdl(640., 420., "Reports workspace", font)?,
        None => App::headless(640., 420.)?,
    };
    if !app.supports_command_notifications() {
        return Err(Error::COMMAND_NOTIFICATIONS_UNAVAILABLE);
    }
    let root = app
        .build_root(Kind::Column, "reports")?
        .gap_units(3.)?
        .finish();
    app.build_child(root, Kind::Label, "title")?
        .text("Reports workspace")?;
    let updates = Rc::new(RefCell::new(Updates::default()));
    let changes = updates.clone();
    let activations = updates.clone();
    const FILTER_HINT: &str = "Type to filter actions";
    const EXPORTED: &str = "Quarterly report exported as CSV";
    let palette = app.child(root, Kind::Command, "actions")?;
    let open = app
        .build_child(palette, Kind::Item, "open")?
        .text("Open quarterly report")?
        .finish();
    let export = app
        .build_child(palette, Kind::Item, "export")?
        .text("Export report as CSV")?
        .finish();
    let search = app
        .build_child(root, Kind::Label, "search")?
        .text(FILTER_HINT)?
        .finish();
    let status = app
        .build_child(root, Kind::Label, "status")?
        .text("Choose a report action")?
        .finish();
    app.on_command_change(palette, move |event| {
        let mut pending = changes.borrow_mut();
        match event.reason {
            CommandReasonV1::Query => {
                let query = event.query().unwrap_or_default();
                pending.search = Some(if query.is_empty() {
                    FILTER_HINT.to_owned()
                } else {
                    format!("Searching for {query}")
                });
            }
            CommandReasonV1::Selection => {
                pending.status = match event.related_node {
                    Some(node) if node == export => Some("Export report as CSV selected"),
                    Some(node) if node == open => Some("Open quarterly report selected"),
                    _ => None,
                };
            }
            _ => {}
        }
    })?;
    app.on_command_activate(palette, move |event| {
        let mut pending = activations.borrow_mut();
        pending.confirmed = event.metadata.node;
        pending.status = Some(if pending.confirmed == Some(export) {
            EXPORTED
        } else {
            "Quarterly report opened"
        });
    })?;
    let apply_ui = |app: &mut App| -> Result<()> {
        let pending = std::mem::take(&mut *updates.borrow_mut());
        if let Some(query) = pending.search {
            app.text(search, &query)?;
        }
        if let Some(message) = pending.status {
            app.text(status, message)?;
            if pending.confirmed.is_some() {
                println!("{message}");
            }
        }
        Ok(())
    };
    if font.is_some() {
        return app.run_with(apply_ui);
    }

    app.step(0.016)?;
    press(&mut app, Key::Tab)?;
    app.step(0.016)?;
    app.queue_text("export")?;
    assert_eq!(app.frame(0.016)?, 2);
    apply_ui(&mut app)?;
    assert_eq!(app.editable_text(status)?, "Export report as CSV selected");
    press(&mut app, Key::Enter)?;
    assert_eq!(app.frame(0.016)?, 1);
    apply_ui(&mut app)?;
    assert_eq!(app.editable_text(status)?, EXPORTED);
    Ok(())
}

fn press(app: &mut App, key: Key) -> Result<()> {
    app.key(true, key, 0, false)?;
    app.key(false, key, 0, false)?;
    Ok(())
}
