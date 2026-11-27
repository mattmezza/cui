use cui_builders::*;
use std::{cell::Cell, rc::Rc};

fn report(kind: Kind) -> (App, Node) {
    let mut app = App::headless(640., 480.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let dialog = app.child(root, kind, "report").unwrap();
    app.text(dialog, "Publish the report?").unwrap();
    app.dialog_options(
        dialog,
        Some(DialogOptions {
            centered: true,
            outside_dismiss: kind == Kind::AlertDialog,
            ..Default::default()
        }),
    )
    .unwrap();
    (app, dialog)
}

fn add_confirm_button(app: &mut App, dialog: Node) -> Node {
    let footer = app
        .create_dialog_slot(dialog, DialogSlot::Footer, "footer")
        .unwrap();
    app.build_child(footer, Kind::Button, "publish")
        .unwrap()
        .text("Publish")
        .unwrap()
        .dialog_action(DialogAction::Confirm)
        .unwrap()
        .finish()
}

fn open(app: &mut App, dialog: Node) {
    app.open(dialog, true).unwrap();
    app.step(0.016).unwrap();
    assert!(app.is_open(dialog).unwrap());
}

fn click(app: &mut App, x: f32, y: f32) {
    for phase in [Phase::Down, Phase::Up] {
        app.pointer(phase, x, y).unwrap();
    }
    app.step(0.016).unwrap();
}

fn escape(app: &mut App) {
    for down in [true, false] {
        app.key(down, Key::Escape, 0, false).unwrap();
    }
    app.step(0.016).unwrap();
}

fn next_close(app: &mut App) -> DialogCloseNotificationV1 {
    match app.poll_dialog_notification_v1().unwrap() {
        Some(DialogNotificationV1::Close(event)) => event,
        event => panic!("expected a typed close, got {event:?}"),
    }
}

#[test]
fn built_in_closes_keep_evidence_result_and_callbacks() {
    let (mut app, dialog) = report(Kind::AlertDialog);
    assert!(app.supports_dialog_close_notifications());
    let callbacks = Rc::new(Cell::new(None));
    let completed = Rc::clone(&callbacks);
    app.on_close_event(dialog, move |event| completed.set(event.surface_result()))
        .unwrap();

    open(&mut app, dialog);
    escape(&mut app);
    let escaped = next_close(&mut app);
    assert_eq!(escaped.cause, DialogCloseCause::Escape);
    assert_eq!(escaped.result, SurfaceResultV1::Cancelled);
    assert_eq!(escaped.source, Some(ActivationSourceV1::Keyboard));
    assert_eq!(escaped.event_index, Some(0));
    assert_eq!(escaped.metadata.node, Some(dialog));
    assert!(escaped.metadata.has_frame);
    assert_eq!(escaped.metadata.legacy.handle, escaped.metadata.handle);
    assert_eq!(escaped.metadata.legacy.frame, escaped.metadata.frame);
    assert_eq!(escaped.metadata.legacy.value, 2.);
    assert!(!app.is_open(dialog).unwrap());

    open(&mut app, dialog);
    click(&mut app, 2., 2.);
    let outside = next_close(&mut app);
    assert_eq!(outside.cause, DialogCloseCause::OutsidePress);
    assert_eq!(outside.result, SurfaceResultV1::Cancelled);
    assert_eq!(outside.source, Some(ActivationSourceV1::Pointer));
    assert_eq!(outside.event_index, Some(0));
    assert!(outside.metadata.frame > escaped.metadata.frame);

    open(&mut app, dialog);
    app.open(dialog, false).unwrap();
    escape(&mut app);
    let requested = next_close(&mut app);
    assert_eq!(requested.cause, DialogCloseCause::Request);
    assert_eq!(requested.result, SurfaceResultV1::Closed);
    assert_eq!((requested.source, requested.event_index), (None, None));
    assert_eq!(app.dispatch().unwrap(), 0);
    assert_eq!(callbacks.get(), None);

    open(&mut app, dialog);
    app.open(dialog, false).unwrap();
    app.step(0.016).unwrap();
    assert!(matches!(
        app.poll_dialog_action_notification_v1().unwrap(),
        Some(DialogNotificationV1::Value(
            ValueNotificationV1::SurfaceClose(_, SurfaceResultV1::Closed)
        ))
    ));

    open(&mut app, dialog);
    app.open(dialog, false).unwrap();
    app.step(0.016).unwrap();
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(callbacks.get(), Some(SurfaceResult::Closed));
    assert!(app.poll_dialog_notification_v1().unwrap().is_none());
    drop(app);
    assert_eq!(escaped.cause, DialogCloseCause::Escape);
    assert!(escaped.metadata.handle.generation > 0);
}

#[test]
fn named_footer_activation_precedes_the_ordinary_close() {
    let (mut app, dialog) = report(Kind::Dialog);
    let button = add_confirm_button(&mut app, dialog);
    open(&mut app, dialog);
    let rect = app.bounds(button).unwrap();
    assert!(rect.width > 0. && rect.height > 0.);
    click(
        &mut app,
        rect.x + rect.width / 2.,
        rect.y + rect.height / 2.,
    );
    let action = match app.poll_dialog_notification_v1().unwrap() {
        Some(DialogNotificationV1::Action(action)) => action,
        event => panic!("expected named Footer action, got {event:?}"),
    };
    assert_eq!(action.role, DialogAction::Confirm);
    assert_eq!(action.dialog, Some(dialog));
    assert_eq!(action.metadata.node, Some(button));
    assert!(matches!(
        app.poll_dialog_notification_v1().unwrap(),
        Some(DialogNotificationV1::Value(ValueNotificationV1::SurfaceClose(
            meta, SurfaceResultV1::Accepted))) if meta.node == Some(dialog)
            && meta.frame == action.metadata.frame
    ));
    assert!(app.poll_dialog_notification_v1().unwrap().is_none());
}

#[test]
fn older_provider_leaves_queued_action_and_on_close_available() {
    if std::env::var_os("CUI_EXPECT_LEGACY_DIALOG_CLOSE").is_none() {
        return;
    }
    let (mut app, dialog) = report(Kind::Dialog);
    assert!(app.supports_dialog_action_notifications());
    assert!(!app.supports_dialog_close_notifications());
    let button = add_confirm_button(&mut app, dialog);
    let callbacks = Rc::new(Cell::new(None));
    let completed = Rc::clone(&callbacks);
    app.on_close_event(dialog, move |event| completed.set(event.surface_result()))
        .unwrap();
    open(&mut app, dialog);
    let rect = app.bounds(button).unwrap();
    click(
        &mut app,
        rect.x + rect.width / 2.,
        rect.y + rect.height / 2.,
    );
    assert_eq!(
        app.poll_dialog_notification_v1().unwrap_err(),
        Error::DIALOG_CLOSE_NOTIFICATIONS_UNAVAILABLE
    );
    assert!(matches!(
        app.poll_dialog_action_notification_v1().unwrap(),
        Some(DialogNotificationV1::Action(action)) if action.metadata.node == Some(button)
    ));
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(callbacks.get(), Some(SurfaceResult::Accepted));
}

#[test]
fn dialog_close_protocol() {
    let Ok(mode) = std::env::var("CUI_DIALOG_CLOSE_FIXTURE") else {
        return;
    };
    let mut app = App::headless(320., 240.).unwrap();
    assert!(app.supports_dialog_close_notifications());
    assert_eq!(
        app.supports_dialog_action_notifications(),
        mode != "close-only"
    );
    if mode == "unrequested" {
        assert_eq!(
            app.poll_dialog_action_notification_v1().unwrap_err(),
            NOTIFICATION_PROTOCOL_ERROR
        );
        return;
    }
    let (cause, source, index) = match mode.as_str() {
        "valid" | "close-only" => (
            DialogCloseCause::CloseIcon,
            Some(ActivationSourceV1::Accessibility),
            Some(0),
        ),
        "source-only" => (
            DialogCloseCause::CloseIcon,
            Some(ActivationSourceV1::Accessibility),
            None,
        ),
        "index-only" => (DialogCloseCause::CloseIcon, None, Some(u32::MAX)),
        "request" => (DialogCloseCause::Request, None, None),
        _ => {
            assert_eq!(
                app.poll_dialog_notification_v1().unwrap_err(),
                NOTIFICATION_PROTOCOL_ERROR
            );
            return;
        }
    };
    let event = next_close(&mut app);
    assert_eq!(
        (event.cause, event.source, event.event_index),
        (cause, source, index)
    );
    assert_eq!(event.result, SurfaceResultV1::Closed);
    assert_eq!(event.metadata.frame, u64::MAX);
    assert_eq!(
        event.metadata.handle,
        RawHandle {
            slot: u32::MAX,
            generation: u32::MAX - 1
        }
    );
    assert_eq!(event.metadata.node, None);
}
