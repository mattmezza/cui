use cui_builders::*;
use std::{
    cell::{Cell, RefCell},
    rc::Rc,
};

fn dialog(app: &mut App, root: Node, kind: Kind) -> (Node, Node, Node) {
    let owner = app
        .build_child(root, kind, "review")
        .unwrap()
        .text("Publish the report?")
        .unwrap()
        .dialog_options(Some(DialogOptions {
            centered: true,
            ..Default::default()
        }))
        .unwrap()
        .finish();
    let footer = app
        .create_dialog_slot(owner, DialogSlot::Footer, "actions")
        .unwrap();
    let button = app
        .build_child(footer, Kind::Button, "publish")
        .unwrap()
        .text("Publish")
        .unwrap()
        .finish();
    (owner, footer, button)
}

fn open(app: &mut App, owner: Node) {
    app.open(owner, true).unwrap();
    app.step(0.016).unwrap();
}

fn click(app: &mut App, node: Node) {
    let rect = app.bounds(node).unwrap();
    let (x, y) = (rect.x + rect.width / 2., rect.y + rect.height / 2.);
    for phase in [Phase::Down, Phase::Up] {
        app.pointer(phase, x, y).unwrap();
    }
}

#[test]
fn order_role_fallback_and_manual_polling() {
    let mut app = App::headless(640., 480.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let (owner, footer, button) = dialog(&mut app, root, Kind::Dialog);
    assert_eq!(app.on_dialog_action(button, |_| {}).err(), Some(Error(8)));
    assert_eq!(
        app.on_close_notification(button, |_| {}).err(),
        Some(Error(8))
    );

    let order = Rc::new(RefCell::new(Vec::new()));
    let actions = Rc::new(RefCell::new(Vec::new()));
    let closes = Rc::new(RefCell::new(Vec::new()));
    let log = order.clone();
    app.on_click(button, move || log.borrow_mut().push("click"))
        .unwrap();
    let log = order.clone();
    let saved = actions.clone();
    app.dialog_action(button, DialogAction::Confirm).unwrap();
    app.on_dialog_action(button, move |event| {
        log.borrow_mut().push("action");
        saved.borrow_mut().push(event.clone());
    })
    .unwrap();
    let log = order.clone();
    app.on_close_event(owner, move |_| log.borrow_mut().push("legacy close"))
        .unwrap();
    let log = order.clone();
    let saved = closes.clone();
    app.on_close_notification(owner, move |event| {
        log.borrow_mut().push("close");
        saved.borrow_mut().push(event.clone());
    })
    .unwrap();

    app.component_disabled(footer, true).unwrap();
    open(&mut app, owner);
    click(&mut app, button);
    assert_eq!(app.frame(0.016).unwrap(), 0);
    assert!(app.is_open(owner).unwrap());
    app.component_disabled(footer, false).unwrap();
    app.step(0.016).unwrap();
    for _ in 0..2 {
        click(&mut app, button);
    }
    app.step(0.016).unwrap();
    app.dialog_action(button, DialogAction::None).unwrap();
    assert!(order.borrow().is_empty());
    assert_eq!(app.dispatch().unwrap(), 3);
    assert_eq!(*order.borrow(), ["action", "action", "close"]);
    let saved = closes.borrow()[0].clone();
    assert_eq!(saved.metadata.node, Some(owner));
    assert_eq!(saved.result, SurfaceResultV1::Accepted);
    assert_eq!(
        (saved.cause, saved.source, saved.event_index),
        (None, None, None)
    );
    let first = actions.borrow()[0].clone();
    assert!(first.event_index.unwrap() < actions.borrow()[1].event_index.unwrap());
    for event in actions.borrow().iter() {
        assert_eq!(event.metadata.node, Some(button));
        assert_eq!(event.metadata.frame, saved.metadata.frame);
        assert_eq!(event.dialog_handle, saved.metadata.handle);
        assert_eq!(event.role, DialogAction::Confirm);
        assert_eq!(event.source, Some(ActivationSourceV1::Pointer));
    }

    open(&mut app, owner);
    click(&mut app, button);
    assert_eq!(app.frame(0.016).unwrap(), 1);
    assert_eq!(*order.borrow(), ["action", "action", "close", "click"]);
    app.dialog_action(button, DialogAction::Cancel).unwrap();
    click(&mut app, button);
    app.step(0.016).unwrap();
    assert!(matches!(
        app.poll_notification_v1().unwrap(),
        Some(NotificationV1::Activation(meta)) if meta.node == Some(button)
    ));
    assert!(matches!(
        app.poll_dialog_notification_v1().unwrap(),
        Some(DialogNotificationV1::Value(
            ValueNotificationV1::SurfaceClose(meta, SurfaceResultV1::Cancelled)
        )) if meta.node == Some(owner)
    ));
    assert_eq!(app.dispatch().unwrap(), 0);
    assert_eq!(order.borrow().len(), 4);

    app.clear_dialog_action_handler(button).unwrap();
    app.clear_close_notification_handler(owner).unwrap();
    open(&mut app, owner);
    click(&mut app, button);
    assert_eq!(app.frame(0.016).unwrap(), 2);
    assert_eq!(&order.borrow()[4..], ["click", "legacy close"]);
    drop(app);
    assert_eq!(first.role, DialogAction::Confirm);
    assert_eq!(first.dialog_handle, saved.metadata.handle);
}

#[test]
fn alert_close_evidence_and_app_owned_state() {
    let mut app = App::headless(640., 480.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let status = app.child(root, Kind::Label, "status").unwrap();
    let (owner, _, _) = dialog(&mut app, root, Kind::AlertDialog);
    let snapshots = Rc::new(RefCell::new(Vec::new()));
    let output = snapshots.clone();
    app.on_close_notification(owner, move |event| output.borrow_mut().push(event.clone()))
        .unwrap();
    open(&mut app, owner);
    for down in [true, false] {
        app.key(down, Key::Escape, 0, false).unwrap();
    }
    assert_eq!(app.frame(0.016).unwrap(), 1);
    let escape = snapshots.borrow()[0].clone();
    assert_eq!(escape.cause, Some(DialogCloseCause::Escape));
    assert_eq!(escape.result, SurfaceResultV1::Cancelled);
    assert_eq!(escape.source, Some(ActivationSourceV1::Keyboard));
    assert_eq!(escape.event_index, Some(0));
    assert!(!app.is_open(owner).unwrap());
    // An ordinary Rust handler updates application state. Apply the UI update after dispatch.
    if escape.cause == Some(DialogCloseCause::Escape) {
        app.text(status, "Continue editing").unwrap();
    }
    assert_eq!(app.editable_text(status).unwrap(), "Continue editing");

    open(&mut app, owner);
    app.open(owner, false).unwrap();
    assert_eq!(app.frame(0.016).unwrap(), 1);
    let request = &snapshots.borrow()[1];
    assert_eq!(request.cause, Some(DialogCloseCause::Request));
    assert_eq!(request.result, SurfaceResultV1::Closed);
    assert_eq!((request.source, request.event_index), (None, None));
    assert!(request.metadata.frame > escape.metadata.frame);
}

#[test]
fn submit_group_removal_and_shutdown_use_one_fifo() {
    let mut app = App::headless(640., 480.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let field = app.child(root, Kind::Input, "query").unwrap();
    app.text(field, "Audit").unwrap();
    let group = app
        .build_button_group(Some(root), "layout")
        .unwrap()
        .finish();
    let option = app.child(group, Kind::Button, "grid").unwrap();
    app.text(option, "Grid").unwrap();
    app.set_button_group_selection(group, ButtonGroupMode::Single, &[])
        .unwrap();
    let menu = app.child(root, Kind::Menu, "export").unwrap();
    let entry = app.child(menu, Kind::Item, "csv").unwrap();
    app.text(menu, "Export").unwrap();
    app.text(entry, "CSV").unwrap();
    app.select(menu, entry).unwrap();
    let (owner, footer, button) = dialog(&mut app, root, Kind::Dialog);

    let order = Rc::new(RefCell::new(Vec::new()));
    let log = order.clone();
    app.on_menu_command(menu, move |event| {
        assert_eq!(event.command_node, Some(entry));
        log.borrow_mut().push("command");
    })
    .unwrap();
    let log = order.clone();
    app.on_input_submit(field, move |event| {
        assert_eq!(event.text(), Some("Audit"));
        log.borrow_mut().push("submit");
    })
    .unwrap();
    let log = order.clone();
    app.on_click(option, move || log.borrow_mut().push("click"))
        .unwrap();
    let log = order.clone();
    app.on_button_group_change(group, move |event| {
        assert_eq!(event.selected[0].node, Some(option));
        log.borrow_mut().push("selection");
    })
    .unwrap();
    let close_resource = Rc::new(Cell::new(0));
    let close_captured = close_resource.clone();
    let log = order.clone();
    app.on_close_notification(owner, move |_| {
        close_captured.set(close_captured.get() + 1);
        log.borrow_mut().push("close");
    })
    .unwrap();
    let action_resource = Rc::new(Cell::new(0));
    let action_captured = action_resource.clone();
    app.dialog_action(button, DialogAction::Confirm).unwrap();
    let log = order.clone();
    app.on_dialog_action(button, move |event| {
        action_captured.set(action_captured.get() + 1);
        assert_eq!(event.role, DialogAction::Confirm);
        log.borrow_mut().push("action");
    })
    .unwrap();

    app.step(0.016).unwrap();
    click(&mut app, field);
    app.step(0.016).unwrap();
    app.key(true, Key::Enter, 0, false).unwrap();
    app.step(0.016).unwrap();
    click(&mut app, option);
    app.step(0.016).unwrap();
    click(&mut app, menu);
    app.step(0.016).unwrap();
    click(&mut app, entry);
    app.step(0.016).unwrap();
    open(&mut app, owner);
    click(&mut app, button);
    app.step(0.016).unwrap();
    assert!(order.borrow().is_empty());
    assert_eq!(app.dispatch().unwrap(), 6);
    assert_eq!(
        *order.borrow(),
        ["submit", "click", "selection", "command", "action", "close"]
    );

    open(&mut app, owner);
    click(&mut app, button);
    app.step(0.016).unwrap();
    app.remove(footer).unwrap();
    assert_eq!(Rc::strong_count(&action_resource), 1);
    assert_eq!(app.on_dialog_action(button, |_| {}).err(), Some(Error(4)));
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(order.borrow().last(), Some(&"close"));
    assert_eq!(close_resource.get(), 2);
    assert_eq!(action_resource.get(), 1);

    open(&mut app, owner);
    app.open(owner, false).unwrap();
    app.step(0.016).unwrap();
    assert_eq!(Rc::strong_count(&close_resource), 2);
    app.close().unwrap();
    assert_eq!(Rc::strong_count(&close_resource), 1);
    assert_eq!(app.dispatch().err(), Some(Error(2)));
    assert_eq!(close_resource.get(), 2);
}

#[test]
fn older_providers_preserve_pending_records() {
    let no_action = std::env::var("CUI_EXPECT_LEGACY_DIALOG_ACTIONS").as_deref() == Ok("1");
    let no_close = std::env::var("CUI_EXPECT_LEGACY_DIALOG_CLOSE").as_deref() == Ok("1");
    if !no_action && !no_close {
        return;
    }
    let mut app = App::headless(640., 480.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let (owner, _, button) = dialog(&mut app, root, Kind::Dialog);
    let order = Rc::new(RefCell::new(Vec::new()));
    let log = order.clone();
    app.on_click(button, move || log.borrow_mut().push("click"))
        .unwrap();
    let log = order.clone();
    app.on_close_event(owner, move |_| log.borrow_mut().push("close"))
        .unwrap();
    app.dialog_action(button, DialogAction::Confirm).unwrap();
    open(&mut app, owner);
    click(&mut app, button);
    app.step(0.016).unwrap();

    assert_eq!(
        app.on_close_notification(owner, |_| panic!("unsupported close handler called"))
            .err(),
        Some(Error::DIALOG_CLOSE_NOTIFICATIONS_UNAVAILABLE)
    );
    let log = order.clone();
    let result = app.on_dialog_action(button, move |_| log.borrow_mut().push("action"));
    if no_action {
        assert_eq!(
            result.err(),
            Some(Error::DIALOG_ACTION_NOTIFICATIONS_UNAVAILABLE)
        );
    } else {
        result.unwrap();
    }
    assert_eq!(app.dispatch().unwrap(), 2);
    assert_eq!(
        *order.borrow(),
        [if no_action { "click" } else { "action" }, "close"]
    );
}
