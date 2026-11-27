//! Open a headless report confirmation and observe a typed action and close.
use cui_builders::*;

fn main() -> Result<()> {
    let mut app = App::headless(560., 360.)?;
    if !app.supports_dialog_action_notifications() {
        return Err(Error::DIALOG_ACTION_NOTIFICATIONS_UNAVAILABLE);
    }
    let root = app
        .build_root(Kind::Column, "reports")?
        .gap_units(3.)?
        .finish();
    app.build_child(root, Kind::Label, "heading")?
        .text("Quarterly report")?;
    let status = app
        .build_child(root, Kind::Label, "status")?
        .text("Draft report")?
        .finish();
    let alert = app
        .build_child(root, Kind::AlertDialog, "publish")?
        .text("Publish this report?")?
        .detail_text("Readers will see the new version.")?
        .dialog_options(Some(DialogOptions {
            centered: true,
            ..Default::default()
        }))?
        .finish();
    let footer = app.create_dialog_slot(alert, DialogSlot::Footer, "actions")?;
    app.build_child(footer, Kind::Button, "keep")?
        .text("Keep editing")?
        .variant(Variant::Outline)?
        .dialog_action(DialogAction::Cancel)?;
    let publish = app
        .build_child(footer, Kind::Button, "confirm")?
        .text("Publish report")?
        .dialog_action(DialogAction::Confirm)?
        .finish();
    app.open(alert, true)?;
    app.step(0.016)?;

    let rect = app.bounds(publish)?;
    for phase in [Phase::Down, Phase::Up] {
        app.pointer(phase, rect.x + rect.width / 2., rect.y + rect.height / 2.)?;
    }
    app.step(0.016)?;
    assert!(matches!(
        app.poll_dialog_action_notification_v1()?,
        Some(DialogNotificationV1::Action(action))
            if action.metadata.node == Some(publish)
                && action.dialog == Some(alert)
                && action.role == DialogAction::Confirm
    ));
    assert!(matches!(
        app.poll_dialog_action_notification_v1()?,
        Some(DialogNotificationV1::Value(
            ValueNotificationV1::SurfaceClose(meta, SurfaceResultV1::Accepted)
        )) if meta.node == Some(alert)
    ));
    app.text(status, "Report published")?;
    app.step(0.016)?;
    assert_eq!(app.editable_text(status)?, "Report published");
    println!("Report published.");
    Ok(())
}
