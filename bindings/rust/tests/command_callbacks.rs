use cui_builders::*;
use std::{cell::RefCell, rc::Rc};

fn palette(app: &mut App, root: Node) -> (Node, Node) {
    let palette = app.child(root, Kind::Command, "reports").unwrap();
    let open = app.child(palette, Kind::Item, "open").unwrap();
    let export = app.child(palette, Kind::Item, "export").unwrap();
    app.text(open, "Open").unwrap();
    app.text(export, "Résumé export").unwrap();
    (palette, export)
}

fn keys(app: &mut App, keys: &[Key]) {
    for &key in keys {
        app.key(true, key, 0, false).unwrap();
        app.key(false, key, 0, false).unwrap();
    }
    app.step(0.016).unwrap();
}

fn click(app: &mut App, rect: Rect) {
    assert!(rect.width > 0. && rect.height > 0.);
    for phase in [Phase::Down, Phase::Up] {
        app.pointer(phase, rect.x + rect.width / 2., rect.y + rect.height / 2.)
            .unwrap();
    }
    app.step(0.016).unwrap();
}

fn click_item(app: &mut App, palette: Node, item: Node) {
    let rect = app.command_item_bounds(palette, item).unwrap();
    click(app, rect);
}

#[test]
fn same_step_confirmations_and_manual_poll_keep_order() {
    let mut app = App::headless(640., 480.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let (palette, export) = palette(&mut app, root);
    assert!(app.supports_command_notifications());
    let events = Rc::new(RefCell::new(Vec::new()));
    let changes = events.clone();
    let activations = events.clone();
    app.on_command_change(palette, move |event| {
        changes.borrow_mut().push(event.clone())
    })
    .unwrap()
    .on_command_activate(palette, move |event| {
        activations.borrow_mut().push(event.clone())
    })
    .unwrap();
    app.on_change_event(palette, |_| panic!("duplicate Change"))
        .unwrap();
    app.on_click(export, || panic!("duplicate Click")).unwrap();
    assert_eq!(
        app.on_command_activate(export, |_| {}).err(),
        Some(Error(8))
    );
    app.step(0.016).unwrap();
    keys(&mut app, &[Key::Tab]);
    keys(&mut app, &[Key::Down, Key::Enter, Key::Enter]);
    assert!(events.borrow().is_empty());
    assert_eq!(app.dispatch().unwrap(), 3);
    let notice = {
        let events = events.borrow();
        assert_eq!(events.len(), 3);
        for (i, (event, reason)) in events
            .iter()
            .zip([
                CommandReasonV1::Selection,
                CommandReasonV1::Activate,
                CommandReasonV1::Activate,
            ])
            .enumerate()
        {
            assert_eq!(event.reason, reason);
            assert_eq!(event.metadata.frame, events[0].metadata.frame);
            assert_eq!(event.source, Some(CommandSourceV1::Keyboard));
            assert_eq!(event.event_index, Some(2 * i as u32));
        }
        assert_eq!(events[0].metadata.node, Some(palette));
        assert_eq!(events[0].related_node, Some(export));
        assert_eq!(events[0].query(), Some(""));
        assert_eq!(events[1].metadata.node, Some(export));
        assert_eq!(events[1].related_node, Some(palette));
        assert_eq!(events[1].query(), None);
        assert_eq!(events[1].metadata.handle, events[2].metadata.handle);
        events[1].clone()
    };
    keys(&mut app, &[Key::Enter]);
    let Some(InteractionNotificationV1::Command(manual)) =
        app.poll_interaction_notification_v1().unwrap()
    else {
        panic!("expected a manual activation snapshot");
    };
    assert_eq!(manual.metadata.handle, notice.metadata.handle);
    assert_eq!(app.dispatch().unwrap(), 0);
    app.component_disabled(palette, true).unwrap();
    app.step(0.016).unwrap();
    keys(&mut app, &[Key::Enter]);
    assert_eq!(app.dispatch().unwrap(), 0);
    assert_eq!(events.borrow().len(), 3);
}

#[test]
fn independent_fallbacks_with_menu_and_submit() {
    let mut app = App::headless(640., 480.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let (palette, export) = palette(&mut app, root);
    let menu = app.child(root, Kind::Menu, "formats").unwrap();
    let csv = app.child(menu, Kind::Item, "csv").unwrap();
    let field = app.child(root, Kind::Input, "note").unwrap();
    app.text(menu, "Formats").unwrap().text(csv, "CSV").unwrap();
    app.text(field, "Notes").unwrap();
    let log = Rc::new(RefCell::new(Vec::new()));
    let change = log.clone();
    let legacy_click = log.clone();
    let legacy_change = log.clone();
    let menu_events = log.clone();
    let submit = log.clone();
    app.on_command_change(palette, move |event| {
        assert_eq!(event.query(), Some("  résumé "));
        assert_eq!(event.source, Some(CommandSourceV1::Programmatic));
        assert_eq!(event.event_index, None);
        assert_eq!(event.related_node, Some(export));
        change.borrow_mut().push(match event.reason {
            CommandReasonV1::Selection => "selection",
            CommandReasonV1::Query => "query",
            _ => panic!("unexpected change reason"),
        });
    })
    .unwrap();
    app.on_click(export, move || legacy_click.borrow_mut().push("click"))
        .unwrap();
    app.on_change(palette, move || legacy_change.borrow_mut().push("change"))
        .unwrap();
    app.on_menu_command(menu, move |event| {
        assert_eq!(event.command_node, Some(csv));
        menu_events.borrow_mut().push("menu");
    })
    .unwrap();
    app.on_input_submit(field, move |event| {
        assert_eq!(event.text(), Some("Notes"));
        submit.borrow_mut().push("submit");
    })
    .unwrap();
    app.step(0.016).unwrap();
    app.text(palette, "  résumé ").unwrap();
    app.step(0.016).unwrap();
    click_item(&mut app, palette, export);
    assert_eq!(app.dispatch().unwrap(), 3);
    assert_eq!(*log.borrow(), ["selection", "query", "click"]);
    log.borrow_mut().clear();
    app.clear_command_change_handler(palette).unwrap();
    let activation = log.clone();
    app.on_command_activate(palette, move |event| {
        assert_eq!(event.metadata.node, Some(export));
        assert_eq!(event.related_node, Some(palette));
        assert_eq!(event.source, Some(CommandSourceV1::Pointer));
        assert_eq!(event.event_index, Some(1));
        activation.borrow_mut().push("activate");
    })
    .unwrap();

    let bounds = app.bounds(menu).unwrap();
    click(&mut app, bounds);
    keys(&mut app, &[Key::Enter]);
    app.text(palette, "résumé").unwrap();
    app.step(0.016).unwrap();
    click_item(&mut app, palette, export);
    let bounds = app.bounds(field).unwrap();
    click(&mut app, bounds);
    keys(&mut app, &[Key::Enter]);
    assert_eq!(app.dispatch().unwrap(), 4);
    assert_eq!(*log.borrow(), ["menu", "change", "activate", "submit"]);
}

#[test]
fn removal_and_close_drop_captures() {
    let mut app = App::headless(640., 480.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let (palette, export) = palette(&mut app, root);
    let events = Rc::new(RefCell::new(Vec::new()));
    let capture = events.clone();
    app.on_command_activate(palette, move |event| {
        capture.borrow_mut().push(event.clone())
    })
    .unwrap();
    app.step(0.016).unwrap();
    click_item(&mut app, palette, export);
    assert_eq!(app.dispatch().unwrap(), 1);
    click_item(&mut app, palette, export);
    app.remove(root).unwrap();
    assert_eq!(app.dispatch().unwrap(), 0);
    assert_eq!(Rc::strong_count(&events), 1);
    assert_eq!(
        app.on_command_activate(palette, |_| {}).err(),
        Some(Error(4))
    );

    let root = app.root(Kind::Column, "replacement").unwrap();
    let another = app.child(root, Kind::Command, "another").unwrap();
    let capture = events.clone();
    app.on_command_change(another, move |event| {
        capture.borrow_mut().push(event.clone())
    })
    .unwrap();
    let capture = events.clone();
    app.on_command_activate(another, move |event| {
        capture.borrow_mut().push(event.clone())
    })
    .unwrap();
    app.close().unwrap();
    assert_eq!(Rc::strong_count(&events), 1);
    drop(app);
    assert_eq!(events.borrow()[0].related_node, Some(palette));
}

#[test]
fn older_provider_preserves_change_and_click() {
    if std::env::var_os("CUI_EXPECT_OLD_COMMAND_CALLBACKS").is_none() {
        return;
    }
    let mut app = App::headless(640., 480.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let (palette, export) = palette(&mut app, root);
    assert!(!app.supports_command_notifications());
    assert_eq!(
        app.on_command_change(palette, |_| panic!("unsupported change"))
            .err(),
        Some(Error::COMMAND_NOTIFICATIONS_UNAVAILABLE)
    );
    assert_eq!(
        app.on_command_activate(palette, |_| panic!("unsupported activation"))
            .err(),
        Some(Error::COMMAND_NOTIFICATIONS_UNAVAILABLE)
    );
    let log = Rc::new(RefCell::new(Vec::new()));
    let change = log.clone();
    let click = log.clone();
    app.on_change_event(palette, move |_| change.borrow_mut().push("change"))
        .unwrap();
    app.on_click(export, move || click.borrow_mut().push("click"))
        .unwrap();
    app.step(0.016).unwrap();
    app.text(palette, "export").unwrap();
    app.step(0.016).unwrap();
    click_item(&mut app, palette, export);
    assert_eq!(app.dispatch().unwrap(), 3);
    assert_eq!(*log.borrow(), ["change", "change", "click"]);
}
