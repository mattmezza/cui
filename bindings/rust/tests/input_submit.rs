use cui_builders::{
    ActivationSourceV1, App, ButtonGroupMode, EditShortcutKey, Error, InputSubmitNotificationV1,
    InteractionNotificationCategoryV1, InteractionNotificationV1, Key, Kind, Node, Phase,
};
use std::{cell::RefCell, rc::Rc};

fn legacy() -> bool {
    std::env::var("CUI_EXPECT_LEGACY_INPUT_SUBMIT").as_deref() == Ok("1")
}

fn focus(app: &mut App, node: Node) {
    let b = app.bounds(node).unwrap();
    for phase in [Phase::Down, Phase::Up] {
        app.pointer(phase, b.x + 10., b.y + b.height / 2.).unwrap();
    }
    app.step(0.).unwrap();
}

#[test]
fn provider_probe_and_legacy_change() {
    let mut app = App::headless(640., 480.).unwrap();
    assert_eq!(app.supports_input_submit(), !legacy());
    if !legacy() {
        assert!(app
            .interaction_notification_categories_v1()
            .unwrap()
            .contains(&InteractionNotificationCategoryV1::InputSubmit));
        return;
    }

    let root = app.root(Kind::Column, "root").unwrap();
    let field = app.child(root, Kind::Input, "query").unwrap();
    assert_eq!(
        app.set_capture_submit(field, true).err(),
        Some(Error::INPUT_SUBMIT_UNAVAILABLE)
    );
    let changes = Rc::new(RefCell::new(Vec::new()));
    let captured = changes.clone();
    app.on_change_event(field, move |event| {
        captured.borrow_mut().push(event.text.clone())
    })
    .unwrap();
    app.step(0.).unwrap();
    focus(&mut app, field);
    app.key(true, Key::Enter, 0, false).unwrap();
    app.queue_text("Legacy").unwrap();
    app.step(0.).unwrap();
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(*changes.borrow(), ["Legacy"]);
}

#[test]
fn ordering_with_legacy_changes_and_group_callbacks() {
    if legacy() {
        return;
    }
    for kind in [Kind::Input, Kind::InputGroup] {
        let mut app = App::headless(640., 480.).unwrap();
        let root = app.root(Kind::Column, "root").unwrap();
        let field = app
            .build_child(root, kind, "query")
            .unwrap()
            .text("A")
            .unwrap()
            .finish();
        let group = app
            .build_button_group(Some(root), "layout")
            .unwrap()
            .finish();
        let button = app
            .build_child(group, Kind::Button, "grid")
            .unwrap()
            .text("Grid")
            .unwrap()
            .finish();
        app.set_button_group_selection(group, ButtonGroupMode::Multiple, &[])
            .unwrap();
        let order = Rc::new(RefCell::new(Vec::new()));
        let submits = Rc::new(RefCell::new(Vec::<InputSubmitNotificationV1>::new()));
        let changes = Rc::new(RefCell::new(Vec::new()));
        let ordering = order.clone();
        let output = changes.clone();
        app.on_change_event(field, move |event| {
            ordering.borrow_mut().push("change");
            output.borrow_mut().push(event.clone());
        })
        .unwrap();
        let ordering = order.clone();
        app.on_click(button, move || ordering.borrow_mut().push("click"))
            .unwrap();
        let ordering = order.clone();
        app.on_button_group_change(group, move |event| {
            assert_eq!(event.selected[0].node, Some(button));
            ordering.borrow_mut().push("selection");
        })
        .unwrap();

        app.step(0.).unwrap();
        focus(&mut app, field);
        app.key(true, Key::Enter, 0, false).unwrap();
        app.step(0.).unwrap();
        assert_eq!(app.dispatch().unwrap(), 0);

        let ordering = order.clone();
        let output = submits.clone();
        app.on_input_submit(field, move |event| {
            ordering.borrow_mut().push("submit");
            output.borrow_mut().push(event.clone());
        })
        .unwrap();
        app.edit_key(true, EditShortcutKey::End, 0, false).unwrap();
        app.key(true, Key::Enter, 1, false).unwrap();
        app.key(true, Key::Enter, 2, true).unwrap();
        app.queue_text("é").unwrap();
        app.key(true, Key::Enter, 2, false).unwrap();
        app.queue_text("!").unwrap();
        app.step(0.).unwrap();
        app.set_capture_submit(field, false).unwrap();
        app.text(field, "Later").unwrap();
        focus(&mut app, button);
        assert!(order.borrow().is_empty());

        assert_eq!(app.dispatch().unwrap(), 5);
        assert_eq!(
            *order.borrow(),
            ["submit", "submit", "change", "click", "selection"]
        );
        let changes = changes.borrow();
        assert_eq!(changes[0].text, "Aé!");
        assert_eq!(changes[0].node, field);
        let submits = submits.borrow();
        for (event, (text, index, modifiers)) in submits.iter().zip([("A", 1, 1), ("Aé", 4, 2)]) {
            assert_eq!(event.metadata.node, Some(field));
            assert_eq!(event.metadata.frame, changes[0].frame);
            assert_eq!(event.source, Some(ActivationSourceV1::Keyboard));
            assert_eq!(event.text(), Some(text));
            assert_eq!(event.event_index, Some(index));
            assert_eq!(event.modifiers, Some(modifiers));
        }
        assert_eq!(app.dispatch().unwrap(), 0);
    }
}

#[test]
fn manual_poll_empty_value_and_subtree_removal() {
    if legacy() {
        return;
    }
    let mut app = App::headless(640., 480.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let row = app.child(root, Kind::Column, "row").unwrap();
    let calls = Rc::new(RefCell::new(0));
    let output = calls.clone();
    let field = app
        .build_child(row, Kind::Input, "query")
        .unwrap()
        .on_submit(move |_| *output.borrow_mut() += 1)
        .unwrap()
        .finish();
    let notes = app.child(root, Kind::Textarea, "notes").unwrap();
    assert!(app.set_capture_submit(notes, true).is_err());
    let settings = app.child(root, Kind::Settings, "prefs").unwrap();
    let panel = app.child(settings, Kind::Item, "general").unwrap();
    let group = app.child(panel, Kind::Item, "group").unwrap();
    let settings_field = app.child(group, Kind::Input, "name").unwrap();
    assert_eq!(
        app.set_capture_submit(settings_field, true).err(),
        Some(Error(8))
    );
    app.remove(settings).unwrap();

    app.step(0.).unwrap();
    focus(&mut app, field);
    app.key(true, Key::Enter, 0, false).unwrap();
    app.step(0.).unwrap();
    let Some(InteractionNotificationV1::InputSubmit(snapshot)) =
        app.poll_interaction_notification_v1().unwrap()
    else {
        panic!("missing Input Submit");
    };
    assert_eq!(snapshot.text(), Some(""));
    assert_eq!(snapshot.event_index, Some(0));
    assert_eq!(app.dispatch().unwrap(), 0);

    app.key(true, Key::Enter, 0, false).unwrap();
    app.step(0.).unwrap();
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(*calls.borrow(), 1);
    app.key(true, Key::Enter, 0, false).unwrap();
    app.step(0.).unwrap();
    app.remove(row).unwrap();
    assert_eq!(Rc::strong_count(&calls), 1);
    assert_eq!(app.dispatch().unwrap(), 0);
    assert_eq!(snapshot.text(), Some(""));
}
