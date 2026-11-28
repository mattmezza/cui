use cui_builders::*;
use std::{cell::RefCell, rc::Rc};

fn queue_click(app: &mut App, node: Node, offset: Option<f32>) {
    let rect = app.bounds(node).unwrap();
    assert!(rect.width > 0. && rect.height > 0.);
    for phase in [Phase::Down, Phase::Up] {
        app.pointer(
            phase,
            rect.x + offset.unwrap_or(rect.width / 2.),
            rect.y + rect.height / 2.,
        )
        .unwrap();
    }
}

fn click(app: &mut App, node: Node) {
    queue_click(app, node, None);
    app.step(0.016).unwrap();
}

fn enter(app: &mut App) {
    app.key(true, Key::Enter, 0, false).unwrap();
    app.key(false, Key::Enter, 0, false).unwrap();
}

#[test]
fn changes_precede_invocations_and_manual_poll_does_not_dispatch() {
    let mut app = App::headless(640., 480.).unwrap();
    assert!(app.supports_tree_change_notifications());
    assert!(app.supports_tree_row_activation());
    let root = app.root(Kind::Column, "root").unwrap();
    let order = Rc::new(RefCell::new(Vec::new()));
    let changes = Rc::new(RefCell::new(Vec::new()));
    let activations = Rc::new(RefCell::new(Vec::new()));
    let change_log = order.clone();
    let change_read = changes.clone();
    let activate_log = order.clone();
    let activate_read = activations.clone();
    let listing = app
        .build_child(root, Kind::Tree, "files")
        .unwrap()
        .on_tree_change(move |event| {
            change_log.borrow_mut().push("change");
            change_read.borrow_mut().push(event.clone());
        })
        .unwrap()
        .on_tree_activate(move |event| {
            activate_log.borrow_mut().push("activate");
            activate_read.borrow_mut().push(event.clone());
        })
        .unwrap()
        .finish();
    let folder = app.child(listing, Kind::Item, "docs").unwrap();
    let notes = app.child(listing, Kind::Item, "notes").unwrap();
    let overview = app.child(listing, Kind::Item, "overview").unwrap();
    app.text(folder, "Documents")
        .unwrap()
        .checked(folder, true)
        .unwrap();
    app.text(notes, "Release notes")
        .unwrap()
        .step_status(notes, 1)
        .unwrap();
    app.text(overview, "Overview")
        .unwrap()
        .select(listing, folder)
        .unwrap();
    app.on_change_event(listing, |_| panic!("duplicate selection"))
        .unwrap();
    app.on_change_event(folder, |_| panic!("duplicate branch change"))
        .unwrap();
    app.on_click(overview, || panic!("duplicate Item Click"))
        .unwrap();
    app.step(0.016).unwrap();
    queue_click(&mut app, folder, Some(12.));
    queue_click(&mut app, overview, None);
    enter(&mut app);
    app.step(0.016).unwrap();
    assert!(order.borrow().is_empty());
    assert_eq!(app.dispatch().unwrap(), 4);
    assert_eq!(
        *order.borrow(),
        ["change", "change", "activate", "activate"]
    );
    let selection = changes.borrow()[0].clone();
    let expansion = changes.borrow()[1].clone();
    assert!(matches!(selection.change, TreeChangeV1::Selection {
        previous_node: Some(previous), selected_node: Some(selected), ..
    } if previous == folder && selected == overview));
    assert!(matches!(expansion.change, TreeChangeV1::Expansion {
        tree_node: Some(owner), expanded: false, ..
    } if owner == listing));
    assert_eq!(selection.metadata.node, Some(listing));
    assert_eq!(expansion.metadata.node, Some(folder));
    assert_eq!(
        (selection.source, selection.event_index),
        (Some(ActivationSourceV1::Pointer), Some(3))
    );
    assert_eq!(
        (expansion.source, expansion.event_index),
        (Some(ActivationSourceV1::Pointer), Some(1))
    );
    for (event, (source, index)) in activations.borrow().iter().zip([
        (ActivationSourceV1::Pointer, 3),
        (ActivationSourceV1::Keyboard, 4),
    ]) {
        assert_eq!(event.metadata.node, Some(overview));
        assert_eq!(event.tree_node, Some(listing));
        assert_eq!(event.tree_handle, selection.metadata.handle);
        assert_eq!(event.metadata.frame, selection.metadata.frame);
        assert_eq!(
            (event.source, event.event_index),
            (Some(source), Some(index))
        );
    }
    queue_click(&mut app, folder, None);
    click(&mut app, overview);
    assert_eq!(app.dispatch().unwrap(), 2);
    assert_eq!(changes.borrow().len(), 2);
    click(&mut app, overview);
    assert!(matches!(app.poll_interaction_notification_v1().unwrap(),
        Some(InteractionNotificationV1::TreeActivation(event)) if event.tree_node == Some(listing)));
    assert_eq!(app.dispatch().unwrap(), 0);
    app.component_disabled(overview, true).unwrap();
    app.step(0.016).unwrap();
    click(&mut app, overview);
    assert_eq!(app.dispatch().unwrap(), 0);
    assert_eq!(activations.borrow().len(), 4);
}

#[test]
fn capture_and_handlers_can_be_paused_and_cleared_independently() {
    let mut app = App::headless(640., 480.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let listing = app.child(root, Kind::Tree, "files").unwrap();
    let first = app.child(listing, Kind::Item, "first").unwrap();
    let second = app.child(listing, Kind::Item, "second").unwrap();
    let field = app.child(root, Kind::Input, "field").unwrap();
    app.text(first, "First")
        .unwrap()
        .text(second, "Second")
        .unwrap();
    app.text(field, "Document")
        .unwrap()
        .select(listing, first)
        .unwrap();
    let order = Rc::new(RefCell::new(Vec::new()));
    let legacy_change = order.clone();
    let legacy_click = order.clone();
    let submit = order.clone();
    let activate = order.clone();
    app.on_change_event(listing, move |_| legacy_change.borrow_mut().push("change"))
        .unwrap();
    app.on_click(second, move || legacy_click.borrow_mut().push("click"))
        .unwrap();
    app.on_input_submit(field, move |_| submit.borrow_mut().push("submit"))
        .unwrap();
    app.on_tree_activate(listing, move |_| activate.borrow_mut().push("activate"))
        .unwrap();
    assert_eq!(app.on_tree_change(second, |_| {}).err(), Some(Error(8)));
    app.step(0.016).unwrap();
    click(&mut app, second);
    app.set_tree_row_activation(listing, false).unwrap();
    click(&mut app, second);
    click(&mut app, field);
    enter(&mut app);
    app.step(0.016).unwrap();
    assert_eq!(app.dispatch().unwrap(), 3);
    assert_eq!(*order.borrow(), ["change", "activate", "submit"]);

    app.set_tree_row_activation(listing, true).unwrap();
    click(&mut app, second);
    app.clear_tree_activate_handler(listing).unwrap();
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(*order.borrow(), ["change", "activate", "submit", "click"]);
    let capture = order.clone();
    app.on_tree_activate(listing, move |_| capture.borrow_mut().push("stale"))
        .unwrap();
    click(&mut app, second);
    app.remove(root).unwrap();
    assert_eq!(app.dispatch().unwrap(), 0);
    assert_eq!(Rc::strong_count(&order), 1);
    assert_eq!(
        app.clear_tree_activate_handler(listing).err(),
        Some(Error(4))
    );

    let root = app.root(Kind::Column, "replacement").unwrap();
    let listing = app.child(root, Kind::Tree, "replacement-files").unwrap();
    let activation = order.clone();
    let change = order.clone();
    app.on_tree_activate(listing, move |_| activation.borrow_mut().push("stale"))
        .unwrap();
    app.on_tree_change(listing, move |_| change.borrow_mut().push("stale"))
        .unwrap();
    app.close().unwrap();
    assert_eq!(Rc::strong_count(&order), 1);
}

#[test]
fn older_provider_preserves_ordinary_tree_delivery() {
    if std::env::var_os("CUI_EXPECT_OLD_TREE_CALLBACKS").is_none() {
        return;
    }
    let mut app = App::headless(640., 480.).unwrap();
    assert!(!app.supports_tree_change_notifications());
    assert!(!app.supports_tree_row_activation());
    let root = app.root(Kind::Column, "root").unwrap();
    let listing = app.child(root, Kind::Tree, "files").unwrap();
    let first = app.child(listing, Kind::Item, "first").unwrap();
    let second = app.child(listing, Kind::Item, "second").unwrap();
    app.text(first, "First")
        .unwrap()
        .text(second, "Second")
        .unwrap();
    app.select(listing, first).unwrap();
    assert_eq!(
        app.on_tree_change(listing, |_| panic!("unexpected typed change"))
            .err(),
        Some(Error::TREE_CHANGE_NOTIFICATIONS_UNAVAILABLE)
    );
    assert_eq!(
        app.on_tree_activate(listing, |_| panic!("unexpected typed invocation"))
            .err(),
        Some(Error::TREE_ROW_ACTIVATION_UNAVAILABLE)
    );
    let selected = Rc::new(RefCell::new(None));
    let capture = selected.clone();
    app.on_change_event(listing, move |event| *capture.borrow_mut() = event.selected)
        .unwrap();
    app.on_click(second, || panic!("default capture enabled"))
        .unwrap();
    app.step(0.016).unwrap();
    click(&mut app, second);
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(*selected.borrow(), Some(second));
}
