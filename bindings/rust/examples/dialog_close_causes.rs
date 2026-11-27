//! Build a headless Reports workspace and update its status after dismissal.
use cui_builders::*;

fn main() -> Result<()> {
    let mut app = App::headless(560., 360.)?;
    if !app.supports_dialog_close_notifications() {
        return Err(Error::DIALOG_CLOSE_NOTIFICATIONS_UNAVAILABLE);
    }

    let root = app
        .build_root(Kind::Column, "reports")?
        .gap_units(3.)?
        .finish();
    app.build_child(root, Kind::Label, "heading")?
        .text("Reports workspace")?;
    let status = app
        .build_child(root, Kind::Label, "status")?
        .text("Editing quarterly report")?
        .finish();
    let settings = app
        .build_child(root, Kind::Dialog, "settings")?
        .text("Report settings")?
        .detail_text("Changes apply to the current draft.")?
        .dialog_options(Some(DialogOptions {
            centered: true,
            ..Default::default()
        }))?
        .finish();
    let body = app.create_dialog_slot(settings, DialogSlot::Body, "body")?;
    app.build_child(body, Kind::Label, "visibility")?
        .text("Visibility: private")?;

    app.open(settings, true)?;
    app.step(0.016)?;
    app.key(true, Key::Escape, 0, false)?;
    app.key(false, Key::Escape, 0, false)?;
    app.step(0.016)?;
    update_status(
        &mut app,
        settings,
        status,
        DialogCloseCause::Escape,
        "Settings dismissed. Continue editing.",
    )?;

    app.open(settings, true)?;
    app.step(0.016)?;
    app.open(settings, false)?;
    app.step(0.016)?;
    update_status(
        &mut app,
        settings,
        status,
        DialogCloseCause::Request,
        "Settings closed by the workspace.",
    )?;
    Ok(())
}

fn update_status(
    app: &mut App,
    settings: Node,
    status: Node,
    cause: DialogCloseCause,
    message: &str,
) -> Result<()> {
    assert!(matches!(
        app.poll_dialog_notification_v1()?,
        Some(DialogNotificationV1::Close(event))
            if event.metadata.node == Some(settings) && event.cause == cause
    ));
    app.text(status, message)?;
    app.step(0.016)?;
    println!("{}", app.editable_text(status)?);
    Ok(())
}
