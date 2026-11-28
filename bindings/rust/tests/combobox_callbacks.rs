use cui_builders::*;
use std::{cell::RefCell, rc::Rc};

fn deployment_items(app: &mut App, region: Node) -> (Node, Node) {
    let europe = app.child(region, Kind::Item, "eu").unwrap();
    let americas = app.child(region, Kind::Item, "us").unwrap();
    app.text(europe, "Europe")
        .unwrap()
        .text(americas, "Americas")
        .unwrap()
        .select(region, europe)
        .unwrap();
    (europe, americas)
}

fn click(app: &mut App, bounds: Rect) {
    for phase in [Phase::Down, Phase::Up] {
        app.pointer(
            phase,
            bounds.x + bounds.width / 2.,
            bounds.y + bounds.height / 2.,
        )
        .unwrap();
    }
    app.step(0.016).unwrap();
}

fn choose_americas(app: &mut App, region: Node) {
    let bounds = app.bounds(region).unwrap();
    click(app, bounds);
    app.queue_text("A").unwrap();
    app.queue_text("m").unwrap();
    app.key(true, Key::Enter, 0, false).unwrap();
    app.key(false, Key::Enter, 0, false).unwrap();
    app.step(0.016).unwrap();
}

#[test]
fn ordered_copied_changes_survive_item_removal_and_share_the_command_queue() {
    let mut app = App::headless(640., 480.).unwrap();
    assert!(app.supports_combobox_notifications());
    let root = app.root(Kind::Column, "deployment").unwrap();
    let changes = Rc::new(RefCell::new(Vec::new()));
    let log = Rc::new(RefCell::new(Vec::new()));
    let copied = changes.clone();
    let change_log = log.clone();
    let region = app
        .build_child(root, Kind::ComboBox, "region")
        .unwrap()
        .detail_text("Choose a region")
        .unwrap()
        .on_combobox_change(move |change| {
            copied.borrow_mut().push(change.clone());
            change_log.borrow_mut().push(match change.reason {
                ComboBoxChangeReason::Query => "query",
                ComboBoxChangeReason::Selection => "selection",
            });
        })
        .unwrap()
        .finish();
    let (europe, americas) = deployment_items(&mut app, region);
    app.on_change(region, || panic!("duplicate Change"))
        .unwrap();
    let command = app.child(root, Kind::Command, "actions").unwrap();
    let export = app.child(command, Kind::Item, "export").unwrap();
    app.text(export, "Export report").unwrap();
    let command_log = log.clone();
    app.on_command_activate(command, move |event| {
        assert_eq!(event.metadata.node, Some(export));
        command_log.borrow_mut().push("command");
    })
    .unwrap();

    app.step(0.016).unwrap();
    choose_americas(&mut app, region);
    assert!(log.borrow().is_empty());
    app.remove(americas).unwrap();
    let bounds = app.command_item_bounds(command, export).unwrap();
    click(&mut app, bounds);
    assert_eq!(app.dispatch().unwrap(), 3);
    assert_eq!(*log.borrow(), ["query", "selection", "command"]);
    let query = changes.borrow()[0].clone();
    let selection = changes.borrow()[1].clone();
    assert_eq!(query.metadata.node, Some(region));
    assert_eq!(selection.metadata.node, Some(region));
    assert_eq!(selection.metadata.frame, query.metadata.frame);
    assert_eq!(query.selected_node, Some(europe));
    assert_eq!(selection.selected_node, None);
    assert!(selection.selected_handle.slot > 0);
    assert_eq!(
        selection.selected_handle,
        selection.metadata.legacy.selected_handle
    );
    assert_eq!(app.dispatch().unwrap(), 0);
    drop(app);
    assert_eq!([query.query(), selection.query()], ["Am", "Am"]);
}

#[test]
fn clear_and_remove_release_handlers_and_restore_ordinary_dispatch() {
    let mut app = App::headless(640., 480.).unwrap();
    let root = app.root(Kind::Column, "deployment").unwrap();
    let region = app.child(root, Kind::ComboBox, "region").unwrap();
    let (europe, _) = deployment_items(&mut app, region);
    let keep = Rc::new(());
    let reference = Rc::downgrade(&keep);
    app.on_combobox_change(region, move |_| {
        let _ = &keep;
        panic!("manual polling replayed a change");
    })
    .unwrap();
    app.step(0.016).unwrap();
    choose_americas(&mut app, region);
    for reason in [ComboBoxChangeReason::Query, ComboBoxChangeReason::Selection] {
        let Some(ComboBoxNotificationV1::Change(change)) =
            app.poll_combobox_notification_v1().unwrap()
        else {
            panic!("expected a typed ComboBox change");
        };
        assert_eq!(change.reason, reason);
    }
    assert_eq!(app.dispatch().unwrap(), 0);
    app.clear_combobox_change_handler(region).unwrap();
    assert!(reference.upgrade().is_none());

    let log = Rc::new(RefCell::new(Vec::new()));
    let ordinary = log.clone();
    app.on_change_event(region, move |event| {
        ordinary.borrow_mut().push(event.text.clone());
    })
    .unwrap();
    app.select(region, europe)
        .unwrap()
        .text(region, "")
        .unwrap();
    app.step(0.016).unwrap();
    choose_americas(&mut app, region);
    assert_eq!(app.dispatch().unwrap(), 2);
    assert_eq!(*log.borrow(), ["Am", "Am"]);

    let keep = Rc::new(());
    let reference = Rc::downgrade(&keep);
    app.on_combobox_change(region, move |_| {
        let _ = &keep;
        panic!("stale owner callback");
    })
    .unwrap();
    app.select(region, europe)
        .unwrap()
        .text(region, "")
        .unwrap();
    app.step(0.016).unwrap();
    choose_americas(&mut app, region);
    app.remove(region).unwrap();
    assert!(reference.upgrade().is_none());
    assert_eq!(app.dispatch().unwrap(), 0);
}

#[test]
fn older_provider_preserves_ordinary_combobox_delivery() {
    if std::env::var_os("CUI_EXPECT_OLD_COMBOBOX").is_none() {
        return;
    }
    let mut app = App::headless(640., 480.).unwrap();
    assert!(!app.supports_combobox_notifications());
    let root = app.root(Kind::Column, "deployment").unwrap();
    let region = app.child(root, Kind::ComboBox, "region").unwrap();
    deployment_items(&mut app, region);
    let log = Rc::new(RefCell::new(Vec::new()));
    let ordinary = log.clone();
    app.on_change_event(region, move |event| {
        ordinary.borrow_mut().push(event.text.clone())
    })
    .unwrap();
    assert!(matches!(
        app.on_combobox_change(region, |_| panic!("unsupported callback")),
        Err(Error::COMBOBOX_NOTIFICATIONS_UNAVAILABLE)
    ));
    app.step(0.016).unwrap();
    choose_americas(&mut app, region);
    assert_eq!(app.dispatch().unwrap(), 2);
    assert_eq!(*log.borrow(), ["Am", "Am"]);
}
