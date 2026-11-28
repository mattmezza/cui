use cui_builders::*;
use std::{cell::RefCell, rc::Rc};

fn queue_click(app: &mut App, rect: Rect) {
    assert!(rect.width > 0. && rect.height > 0.);
    for phase in [Phase::Down, Phase::Up] {
        app.pointer(phase, rect.x + rect.width / 2., rect.y + rect.height / 2.)
            .unwrap();
    }
    app.step(0.016).unwrap();
}

fn click(app: &mut App, node: Node) {
    let rect = app.bounds(node).unwrap();
    queue_click(app, rect);
}

fn command(app: &mut App, menu: Node) {
    click(app, menu);
    app.key(true, Key::Enter, 0, false).unwrap();
    app.key(false, Key::Enter, 0, false).unwrap();
    app.step(0.016).unwrap();
}

fn menu(app: &mut App, root: Node) -> (Node, Node) {
    let owner = app.child(root, Kind::Menu, "export").unwrap();
    let entry = app.child(owner, Kind::Item, "csv").unwrap();
    app.text(owner, "Export").unwrap();
    app.text(entry, "CSV").unwrap();
    app.select(owner, entry).unwrap();
    (owner, entry)
}

#[test]
fn repeated_commands_manual_polling_and_fallback() {
    let mut app = App::headless(640., 480.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let (owner, entry) = menu(&mut app, root);
    let events = Rc::new(RefCell::new(Vec::new()));
    let capture = events.clone();
    let legacy = Rc::new(RefCell::new(Vec::new()));
    let change = legacy.clone();
    app.on_menu_command(owner, move |event| capture.borrow_mut().push(event.clone()))
        .unwrap();
    app.on_change_event(owner, move |event| change.borrow_mut().push(event.selected))
        .unwrap();
    assert_eq!(app.on_menu_command(entry, |_| {}).err(), Some(Error(8)));

    app.step(0.016).unwrap();
    app.select(owner, entry).unwrap();
    assert_eq!(app.frame(0.016).unwrap(), 0);
    app.component_disabled(owner, true).unwrap();
    app.step(0.016).unwrap();
    click(&mut app, owner);
    assert_eq!(app.dispatch().unwrap(), 0);
    app.component_disabled(owner, false).unwrap();
    app.step(0.016).unwrap();
    command(&mut app, owner);
    command(&mut app, owner);
    assert!(events.borrow().is_empty());
    assert_eq!(app.dispatch().unwrap(), 2);
    let first = events.borrow()[0].clone();
    assert_eq!(first.metadata.node, Some(owner));
    assert_eq!(first.metadata.legacy.kind, 2);
    assert_eq!(first.command_node, Some(entry));
    assert_eq!(first.source, Some(ActivationSourceV1::Keyboard));
    assert_eq!(first.event_index, Some(0));
    assert!(first.metadata.frame < events.borrow()[1].metadata.frame);
    assert!(legacy.borrow().is_empty());

    command(&mut app, owner);
    let Some(MenuNotificationV1::Command(manual)) =
        app.poll_menu_command_notification_v1().unwrap()
    else {
        panic!("missing typed manual record");
    };
    assert_eq!(manual.command_handle, first.command_handle);
    assert_eq!(app.dispatch().unwrap(), 0);
    assert_eq!(events.borrow().len(), 2);

    command(&mut app, owner);
    app.clear_menu_command_handler(owner).unwrap();
    assert_eq!(Rc::strong_count(&events), 1);
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(*legacy.borrow(), [Some(entry)]);

    let capture = events.clone();
    app.on_menu_command(owner, move |event| {
        capture.borrow_mut().push(event.clone());
    })
    .unwrap();
    command(&mut app, owner);
    app.remove(root).unwrap();
    assert_eq!(Rc::strong_count(&events), 1);
    assert_eq!(app.dispatch().unwrap(), 0);
    assert_eq!(app.on_menu_command(owner, |_| {}).err(), Some(Error(4)));
}

#[test]
fn split_primary_command_removal_and_shutdown() {
    let mut app = App::headless(640., 480.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let events = Rc::new(RefCell::new(Vec::<MenuCommandNotificationV1>::new()));
    let order = Rc::new(RefCell::new(Vec::new()));
    let capture = events.clone();
    let log = order.clone();
    let button = app
        .build_child(root, Kind::DropdownButton, "export")
        .unwrap()
        .text("Export")
        .unwrap()
        .detail_text("More")
        .unwrap()
        .on_menu_command(move |event| {
            log.borrow_mut().push("command");
            capture.borrow_mut().push(event.clone());
        })
        .unwrap()
        .finish();
    let log = order.clone();
    app.on_click(button, move || log.borrow_mut().push("primary"))
        .unwrap();
    app.on_change_event(button, |_| panic!("command also reached Change"))
        .unwrap();
    let entry = app.child(button, Kind::Item, "csv").unwrap();
    app.text(entry, "CSV").unwrap();

    app.step(0.016).unwrap();
    let primary = app.dropdown_part_bounds(button, false).unwrap();
    let trigger = app.dropdown_part_bounds(button, true).unwrap();
    queue_click(&mut app, primary);
    queue_click(&mut app, trigger);
    click(&mut app, entry);
    app.remove(entry).unwrap();
    assert_eq!(app.dispatch().unwrap(), 2);
    assert_eq!(*order.borrow(), ["primary", "command"]);
    let event = events.borrow()[0].clone();
    assert_eq!(event.metadata.node, Some(button));
    assert!(event.command_node.is_none());
    assert_eq!(event.command_handle, event.metadata.legacy.selected_handle);
    assert_eq!(
        (event.source, event.event_index),
        (Some(ActivationSourceV1::Pointer), Some(1))
    );

    let entry = app.child(button, Kind::Item, "json").unwrap();
    app.text(entry, "JSON").unwrap();
    app.step(0.016).unwrap();
    queue_click(&mut app, trigger);
    click(&mut app, entry);
    app.close().unwrap();
    assert_eq!(Rc::strong_count(&events), 1);
    assert_eq!(app.dispatch().err(), Some(Error(2)));
    assert_eq!(events.borrow().len(), 1);
}

#[test]
fn older_provider_preserves_change_delivery() {
    if std::env::var_os("CUI_EXPECT_OLD_MENU_COMMAND").is_none() {
        return;
    }
    let mut app = App::headless(640., 480.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let (owner, entry) = menu(&mut app, root);
    assert!(!app.supports_menu_command_notifications());
    let legacy = Rc::new(RefCell::new(Vec::new()));
    let capture = legacy.clone();
    app.on_change_event(owner, move |event| {
        capture.borrow_mut().push(event.selected)
    })
    .unwrap();
    app.step(0.016).unwrap();
    command(&mut app, owner);
    assert_eq!(
        app.on_menu_command(owner, |_| panic!("unexpected typed handler"))
            .err(),
        Some(Error::MENU_COMMAND_NOTIFICATIONS_UNAVAILABLE)
    );
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(*legacy.borrow(), [Some(entry)]);
}
