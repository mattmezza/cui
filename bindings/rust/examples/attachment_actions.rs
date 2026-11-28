//! An upload workspace with file actions. Pass a font path for a native window.
use cui_builders::{
    App, AttachmentAction, AttachmentActions, AttachmentStatus, Error, Key, Kind, Node, Result,
};
use std::{cell::RefCell, rc::Rc};

fn main() -> Result<()> {
    let font = std::env::args().nth(1);
    let mut app = match &font {
        Some(font) => App::sdl(480., 300., "Upload workspace", font)?,
        None => App::headless(480., 300.)?,
    };
    if !app.supports_attachment_actions() {
        return Err(Error::ATTACHMENT_ACTIONS_UNAVAILABLE);
    }
    let root = app
        .build_root(Kind::Column, "review")?
        .gap_units(3.)?
        .finish();
    app.build_child(root, Kind::Label, "heading")?
        .text("Upload workspace")?;
    let pending = Rc::new(RefCell::new(Vec::new()));
    let file = app
        .build_child(root, Kind::Attachment, "report")?
        .text("Report.pdf")?
        .detail_text("Upload failed")?
        .visual_size(280., 0.)?
        .attachment_status(AttachmentStatus::Failed)?
        .attachment_actions(AttachmentActions::ALL)?
        .on_attachment_action({
            let pending = pending.clone();
            move |event| pending.borrow_mut().push(event.action)
        })?
        .finish();
    let status = app
        .build_child(root, Kind::Label, "status")?
        .text("Select a file action")?
        .finish();
    // Apply callback outcomes when the host has a mutable App again.
    let apply_ui = |app: &mut App| -> Result<()> {
        for action in pending.borrow_mut().drain(..) {
            apply_file_action(app, file, status, action)?;
            println!("{}", app.editable_text(status)?);
            if action == AttachmentAction::Remove {
                break;
            }
        }
        Ok(())
    };
    if font.is_some() {
        return app.run_with(apply_ui);
    }

    app.step(0.016)?;
    app.step(0.016)?;
    // Queue all three actions before dispatch because Retry changes the controls.
    for _ in 0..3 {
        for key in [Key::Tab, Key::Enter] {
            app.key(true, key, 0, false)?;
            app.key(false, key, 0, false)?;
            app.step(0.016)?;
        }
    }
    assert_eq!(app.dispatch()?, 3);
    assert_eq!(
        *pending.borrow(),
        [
            AttachmentAction::Open,
            AttachmentAction::Retry,
            AttachmentAction::Remove
        ]
    );
    apply_ui(&mut app)?;
    assert_eq!(
        app.editable_text(status)?,
        "Removed Report.pdf from the review"
    );
    Ok(())
}

fn apply_file_action(
    app: &mut App,
    file: Node,
    status: Node,
    action: AttachmentAction,
) -> Result<()> {
    let message = match action {
        AttachmentAction::Open => "Preview requested for Report.pdf",
        AttachmentAction::Remove => {
            app.remove(file)?;
            "Removed Report.pdf from the review"
        }
        AttachmentAction::Retry => {
            app.attachment_status(file, AttachmentStatus::Uploading)?
                .value(file, 0.)?
                .detail_text(file, "Retry queued")?;
            "Upload retry requested"
        }
    };
    app.text(status, message)?;
    Ok(())
}
