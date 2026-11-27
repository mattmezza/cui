use cui_builders::*;
use std::{cell::RefCell, rc::Rc};

struct ReportDialog {
    app: App,
    dialog: Node,
    footer: Node,
    button: Node,
    callbacks: Rc<RefCell<Vec<&'static str>>>,
}

impl ReportDialog {
    fn new(kind: Kind, role: DialogAction, result: SurfaceResult) -> Self {
        let mut app = App::headless(640., 480.).unwrap();
        let root = app.root(Kind::Column, "root").unwrap();
        let dialog = app.child(root, kind, "report").unwrap();
        app.text(dialog, "Publish the report?").unwrap();
        app.dialog_options(
            dialog,
            Some(DialogOptions {
                centered: true,
                ..Default::default()
            }),
        )
        .unwrap();
        let footer = app
            .create_dialog_slot(dialog, DialogSlot::Footer, "footer")
            .unwrap();
        let button = app.child(footer, Kind::Button, "continue").unwrap();
        app.text(button, "Continue")
            .unwrap()
            .dialog_action(button, role)
            .unwrap();
        let callbacks = Rc::new(RefCell::new(Vec::new()));
        let click = Rc::clone(&callbacks);
        app.on_click(button, move || click.borrow_mut().push("click"))
            .unwrap();
        let close = Rc::clone(&callbacks);
        app.on_close_event(dialog, move |event| {
            assert_eq!(event.surface_result(), Some(result));
            close.borrow_mut().push("close");
        })
        .unwrap();
        app.open(dialog, true).unwrap();
        app.step(0.016).unwrap();
        Self {
            app,
            dialog,
            footer,
            button,
            callbacks,
        }
    }

    fn click(&mut self) {
        let rect = self.app.bounds(self.button).unwrap();
        assert!(rect.width > 0. && rect.height > 0.);
        for phase in [Phase::Down, Phase::Up] {
            self.app
                .pointer(phase, rect.x + rect.width / 2., rect.y + rect.height / 2.)
                .unwrap();
        }
    }

    fn step(&mut self) {
        self.app.step(0.016).unwrap();
    }

    fn reopen(&mut self) {
        self.app.open(self.dialog, true).unwrap();
        self.step();
    }
}

fn next_action(app: &mut App) -> DialogActionNotificationV1 {
    match app.poll_dialog_action_notification_v1().unwrap() {
        Some(DialogNotificationV1::Action(action)) => action,
        event => panic!("expected named Footer action, got {event:?}"),
    }
}

#[test]
fn repeated_pointer_actions_preserve_captured_role_and_close_order() {
    let mut report =
        ReportDialog::new(Kind::Dialog, DialogAction::Confirm, SurfaceResult::Accepted);
    assert!(report.app.supports_dialog_action_notifications());
    report.click();
    report.click();
    report.step();
    assert!(!report.app.is_open(report.dialog).unwrap());
    report
        .app
        .dialog_action(report.button, DialogAction::Close)
        .unwrap();

    let first = next_action(&mut report.app);
    let second = next_action(&mut report.app);
    for action in [&first, &second] {
        assert_eq!(action.role, DialogAction::Confirm);
        assert_eq!(action.source, Some(ActivationSourceV1::Pointer));
        assert_eq!(action.dialog, Some(report.dialog));
        assert_ne!(action.dialog_handle, action.metadata.handle);
        assert_eq!(action.metadata.node, Some(report.button));
        assert!(action.metadata.has_frame);
        assert_eq!(action.metadata.handle, action.metadata.legacy.handle);
        assert_eq!(action.metadata.frame, action.metadata.legacy.frame);
        assert_eq!(action.metadata.legacy.kind, 1);
        assert_eq!(action.metadata.legacy.value, 0.);
    }
    assert_eq!(first.metadata.frame, second.metadata.frame);
    assert!(first.event_index.unwrap() < second.event_index.unwrap());
    assert!(report.callbacks.borrow().is_empty());
    assert_eq!(report.app.dispatch().unwrap(), 1);
    assert_eq!(*report.callbacks.borrow(), ["close"]);
    assert!(report
        .app
        .poll_dialog_action_notification_v1()
        .unwrap()
        .is_none());
    drop(report);
    assert_eq!(first.role, DialogAction::Confirm);
    assert_ne!(first.dialog_handle.generation, 0);
}

#[test]
fn keyboard_disabled_footer_and_ordinary_projections() {
    let mut report = ReportDialog::new(
        Kind::AlertDialog,
        DialogAction::Cancel,
        SurfaceResult::Cancelled,
    );
    report.app.component_disabled(report.footer, true).unwrap();
    report.step();
    report.click();
    report.step();
    assert!(report.app.is_open(report.dialog).unwrap());
    assert!(report
        .app
        .poll_dialog_action_notification_v1()
        .unwrap()
        .is_none());

    report.app.component_disabled(report.footer, false).unwrap();
    report.step();
    for key in [Key::Tab, Key::Enter] {
        for down in [true, false] {
            report.app.key(down, key, 0, false).unwrap();
        }
        report.step();
    }
    let action = next_action(&mut report.app);
    assert_eq!(action.role, DialogAction::Cancel);
    assert_eq!(action.source, Some(ActivationSourceV1::Keyboard));
    assert_eq!(action.event_index, Some(0));
    assert!(matches!(
        report.app.poll_notification_v1().unwrap(),
        Some(NotificationV1::SurfaceClose(meta, SurfaceResultV1::Cancelled))
            if meta.frame == action.metadata.frame && meta.node == Some(report.dialog)
    ));

    report.reopen();
    report.click();
    report.step();
    assert!(matches!(
        report.app.poll_value_notification_v1().unwrap(),
        Some(ValueNotificationV1::Activation(meta)) if meta.node == Some(report.button)
    ));
    assert!(matches!(
        report.app.poll_dialog_action_notification_v1().unwrap(),
        Some(DialogNotificationV1::Value(
            ValueNotificationV1::SurfaceClose(_, SurfaceResultV1::Cancelled)
        ))
    ));

    report.reopen();
    report.click();
    report.step();
    assert!(matches!(
        report.app.poll_component_notification_v1().unwrap(),
        Some(ComponentNotificationV1::Value(ValueNotificationV1::Activation(meta)))
            if meta.node == Some(report.button)
    ));
    assert!(matches!(
        report.app.poll_dialog_action_notification_v1().unwrap(),
        Some(DialogNotificationV1::Value(
            ValueNotificationV1::SurfaceClose(_, SurfaceResultV1::Cancelled)
        ))
    ));

    report
        .app
        .dialog_action(report.button, DialogAction::None)
        .unwrap();
    report.reopen();
    report.click();
    report.step();
    assert!(matches!(
        report.app.poll_dialog_action_notification_v1().unwrap(),
        Some(DialogNotificationV1::Value(ValueNotificationV1::Activation(meta)))
            if meta.node == Some(report.button)
    ));
    assert!(report.app.is_open(report.dialog).unwrap());
    assert!(report
        .app
        .poll_dialog_action_notification_v1()
        .unwrap()
        .is_none());
    assert!(report.callbacks.borrow().is_empty());
}

#[test]
fn removing_button_leaves_the_owners_pending_close() {
    let mut report = ReportDialog::new(Kind::Dialog, DialogAction::Close, SurfaceResult::Closed);
    report.click();
    report.step();
    report.app.remove(report.button).unwrap();
    assert!(matches!(
        report.app.poll_dialog_action_notification_v1().unwrap(),
        Some(DialogNotificationV1::Value(ValueNotificationV1::SurfaceClose(meta, SurfaceResultV1::Closed)))
            if meta.node == Some(report.dialog)
    ));
    assert!(report
        .app
        .poll_dialog_action_notification_v1()
        .unwrap()
        .is_none());
    assert!(report.callbacks.borrow().is_empty());
}

#[test]
fn older_composed_provider_preserves_callbacks() {
    if std::env::var_os("CUI_EXPECT_LEGACY_DIALOG_ACTIONS").is_none() {
        return;
    }
    let mut report =
        ReportDialog::new(Kind::Dialog, DialogAction::Confirm, SurfaceResult::Accepted);
    assert!(report.app.supports_dialog_composition());
    assert!(!report.app.supports_dialog_action_notifications());
    report.click();
    report.step();
    assert_eq!(
        report.app.poll_dialog_action_notification_v1().unwrap_err(),
        Error::DIALOG_ACTION_NOTIFICATIONS_UNAVAILABLE
    );
    assert!(report.callbacks.borrow().is_empty());
    assert_eq!(report.app.dispatch().unwrap(), 2);
    assert_eq!(*report.callbacks.borrow(), ["click", "close"]);
}

#[test]
fn dialog_action_protocol() {
    let Ok(mode) = std::env::var("CUI_DIALOG_ACTION_FIXTURE") else {
        return;
    };
    let mut app = App::headless(640., 480.).unwrap();
    assert!(app.supports_dialog_action_notifications());
    if mode == "unrequested" {
        assert_eq!(
            app.poll_value_notification_v1().unwrap_err(),
            NOTIFICATION_PROTOCOL_ERROR
        );
        return;
    }
    if !matches!(mode.as_str(), "valid" | "source-only" | "index-only") {
        assert_eq!(
            app.poll_dialog_action_notification_v1().unwrap_err(),
            NOTIFICATION_PROTOCOL_ERROR
        );
        return;
    }
    let action = next_action(&mut app);
    assert_eq!(action.metadata.frame, u64::MAX);
    assert_eq!(
        action.metadata.handle,
        RawHandle {
            slot: u32::MAX,
            generation: u32::MAX - 1,
        }
    );
    assert_eq!(
        action.dialog_handle,
        RawHandle {
            slot: u32::MAX - 2,
            generation: u32::MAX - 3,
        }
    );
    assert_eq!(action.dialog, None);
    assert_eq!(action.metadata.node, None);
    assert_eq!(action.role, DialogAction::Close);
    let (source, index) = match mode.as_str() {
        "source-only" => (Some(ActivationSourceV1::Accessibility), None),
        "index-only" => (None, Some(u32::MAX)),
        _ => (Some(ActivationSourceV1::Accessibility), Some(0)),
    };
    assert_eq!(action.source, source);
    assert_eq!(action.event_index, index);
}
