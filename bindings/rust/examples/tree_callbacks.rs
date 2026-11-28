//! Open a document preview from a Tree using pointer or keyboard input.
use cui_builders::*;
use std::{cell::RefCell, rc::Rc};

#[derive(Default)]
struct PreviewUpdate {
    selection: Option<String>,
    document: Option<(&'static str, &'static str)>,
}

fn main() -> Result<()> {
    let font = std::env::args().nth(1);
    let mut app = match &font {
        Some(font) => App::sdl(600., 420., "Project documents", font)?,
        None => App::headless(600., 420.)?,
    };
    if !app.supports_tree_change_notifications() {
        return Err(Error::TREE_CHANGE_NOTIFICATIONS_UNAVAILABLE);
    }
    if !app.supports_tree_row_activation() {
        return Err(Error::TREE_ROW_ACTIVATION_UNAVAILABLE);
    }

    let root = app
        .build_root(Kind::Column, "workspace")?
        .gap_units(3.)?
        .finish();
    app.build_child(root, Kind::Label, "heading")?
        .text("Project documents")?;
    let listing = app.child(root, Kind::Tree, "files")?;
    let folder = app
        .build_child(listing, Kind::Item, "documents")?
        .text("Documents")?
        .checked(true)?
        .finish();
    let notes = app
        .build_child(listing, Kind::Item, "notes")?
        .text("Release notes")?
        .step_status(1)?
        .finish();
    let roadmap = app
        .build_child(listing, Kind::Item, "roadmap")?
        .text("Roadmap")?
        .step_status(1)?
        .finish();
    app.select(listing, folder)?;
    let status = app
        .build_child(root, Kind::Label, "selection")?
        .text("Selected: Documents")?
        .finish();
    let title = app
        .build_child(root, Kind::Label, "title")?
        .text("Document preview")?
        .finish();
    let body = app
        .build_child(root, Kind::Label, "body")?
        .text("Choose a file and press Enter or click to open it.")?
        .finish();

    let files = move |node| match node {
        Some(node) if node == notes => Some((
            "Release notes",
            "The latest build adds responsive navigation.",
        )),
        Some(node) if node == roadmap => {
            Some(("Roadmap", "Next up are keyboard and accessibility checks."))
        }
        _ => None,
    };
    let pending = Rc::new(RefCell::new(PreviewUpdate::default()));
    let changes = pending.clone();
    let activations = pending.clone();
    app.on_tree_change(listing, move |event| {
        let label = match event.change {
            TreeChangeV1::Selection { selected_node, .. } => {
                let name = files(selected_node).map_or("Documents", |(title, _)| title);
                format!("Selected: {name}")
            }
            TreeChangeV1::Expansion { expanded, .. } => if expanded {
                "Documents expanded"
            } else {
                "Documents collapsed"
            }
            .to_owned(),
            _ => return,
        };
        changes.borrow_mut().selection = Some(label);
    })?;
    app.on_tree_activate(listing, move |event| {
        if let Some(document) = files(event.metadata.node) {
            activations.borrow_mut().document = Some(document);
        }
    })?;
    let apply_ui = |app: &mut App| -> Result<()> {
        let update = std::mem::take(&mut *pending.borrow_mut());
        if let Some(selection) = update.selection {
            app.text(status, &selection)?;
        }
        if let Some((name, description)) = update.document {
            app.text(title, name)?.text(body, description)?;
            println!("Opened {name}");
        }
        Ok(())
    };
    if font.is_some() {
        return app.run_with(apply_ui);
    }

    app.step(0.016)?;
    press(&mut app, Key::Tab)?;
    app.step(0.016)?;
    press(&mut app, Key::Down)?;
    assert_eq!(app.frame(0.016)?, 1);
    apply_ui(&mut app)?;
    assert_eq!(app.editable_text(title)?, "Document preview");
    press(&mut app, Key::Enter)?;
    assert_eq!(app.frame(0.016)?, 1);
    apply_ui(&mut app)?;
    assert_eq!(app.editable_text(title)?, "Release notes");
    Ok(())
}

fn press(app: &mut App, key: Key) -> Result<()> {
    app.key(true, key, 0, false)?;
    app.key(false, key, 0, false)?;
    Ok(())
}
